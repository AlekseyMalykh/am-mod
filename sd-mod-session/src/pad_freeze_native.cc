#include "pad_freeze_native.h"
#include "arrange_pad_native.h"
#include "arrange_executor.h"
#include <mutex>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <dirent.h>
#include <cstdio>
using namespace am_pattern;
extern "C" void*am_arrange_pad_observer_enter(void*);
extern "C" void am_arrange_pad_observer_leave(void*);
namespace {
template<class T>T get(const void*p,unsigned offset){T v;std::memcpy(&v,(const char*)p+offset,sizeof v);return v;}
template<class T>void put(void*p,unsigned offset,T v){std::memcpy((char*)p+offset,&v,sizeof v);}
std::mutex mutex;
void*armed_services=nullptr;
std::shared_ptr<PadFreezeRequest>armed;
void write_all(int fd,const void*bytes,size_t size){const char*p=(const char*)bytes;while(size){ssize_t n=write(fd,p,size);if(n<0&&errno==EINTR)continue;if(n<=0)throw std::runtime_error("Pad Freeze WAV write failed");p+=n;size-=size_t(n);}}
void number(unsigned char*p,uint32_t v){for(unsigned n=0;n<4;++n)p[n]=(unsigned char)(v>>(8*n));}
void header(int fd,uint64_t frames){unsigned char h[44]={};std::memcpy(h,"RIFF",4);number(h+4,(uint32_t)(frames*6+36));std::memcpy(h+8,"WAVEfmt ",8);number(h+16,16);h[20]=1;h[22]=2;number(h+24,44100);number(h+28,264600);h[32]=6;h[34]=24;std::memcpy(h+36,"data",4);number(h+40,(uint32_t)(frames*6));if(lseek(fd,0,SEEK_SET)<0)throw std::runtime_error("Pad Freeze WAV seek failed");write_all(fd,h,sizeof h);}
struct Run {
 std::shared_ptr<PadFreezeRequest>request;
 uintptr_t image;void*context,*engine,*program=nullptr,*writer=nullptr,*previous=nullptr;
 ArrangePadBackend pads;ArrangeExecutor executor;
 std::vector<ArrangeVoice>voices;std::vector<ArrangePendingOn>pending;std::vector<SamplerOwnedVoice>owned;
 unsigned block=0;uint64_t emitted=0,last_signal=0,quiet=0;int fd=-1;bool ready=false;
 Run(uintptr_t b,void*c,void*e,const std::shared_ptr<PadFreezeRequest>&r):request(r),image(b),context(c),engine(e),voices(512),pending(4096),owned(4096){pads.row_mix_enabled(false);previous=am_arrange_pad_observer_enter(&pads);}
 ~Run(){am_arrange_pad_observer_leave(previous);if(fd>=0)close(fd);}
 void fail(const char*message){std::fprintf(stderr,"PAD_FREEZE RENDER_FAILED reason=%s emitted=%llu total=%llu\n",message,(unsigned long long)emitted,(unsigned long long)request->total);request->error=message;request->failed.store(true,std::memory_order_release);__atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);}
 void prepare(){
  if(request->cancel.load())throw std::runtime_error("Pad Freeze cancelled");
  void*things=get<void*>(engine,0x3c0);program=things?get<void*>(things,0xb8):nullptr;
  writer=get<void*>(context,0xa38);void*configuration=get<void*>(context,0x88);
  block=configuration?get<unsigned>(configuration,0xa8):0;
  if(!program||!writer||!block||block>8192||get<unsigned>(context,0x398)!=44100)throw std::runtime_error("Pad Freeze native resample geometry unavailable");
  ArrangePadNativeView native;native.image=image;native.program=program;native.frames=block;ArrangePadView view;
  if(!arrange_pad_native_view(native,view)||view.key!=request->key)throw std::runtime_error("Pad Freeze copied Program does not match the block");
  if(!pads.configure(request->epoch,request->key.c_str(),reinterpret_cast<am_midi_choice_get>(image+0x27e4230))||!pads.supports(request->plan->events()))throw std::runtime_error("Pad Freeze notes unsupported by native Program");
  ArrangeExecutorStorage storage;storage.voices=voices.data();storage.voice_capacity=voices.size();storage.pending=pending.data();storage.pending_capacity=pending.size();storage.sampler=owned.data();storage.sampler_capacity=owned.size();
  if(!arrange_executor_start(executor,request->plan->timeline(),request->plan->events(),storage,pads.backend(),&pads,request->plan->start()))throw std::runtime_error("Pad Freeze scheduler unavailable");
  struct stat st{};fd=open(request->path.c_str(),O_WRONLY|O_TRUNC|O_CLOEXEC|O_NOFOLLOW);
  if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_nlink!=1)throw std::runtime_error("Cannot open owned Pad Freeze WAV");
  header(fd,0);
  put<uint64_t>(context,0x9f0,0);put<uint64_t>(context,0x9f8,request->total);put<uint64_t>(context,0xa00,request->total);
  ready=true;
 }
 void frame(void*clock){
  if(!ready||request->failed.load())return;
  if(request->cancel.load()){fail("Pad Freeze cancelled");return;}
  ArrangePadNativeView native;native.image=image;native.program=program;native.frames=block;ArrangePadView view;
  if(!arrange_pad_native_view(native,view)||!pads.enter(view)){fail("Pad Freeze lost its private Program");return;}
  am_arrange_timeline_span span{};bool ok=arrange_executor_process(executor,request->epoch,44100,block,span);
  pads.leave();
  if(!ok||!pads.healthy()||executor.faulted||span.frame!=emitted){fail("Pad Freeze note scheduling failed");return;}
  unsigned char position[88]={};double bpm=(double)span.bpm,seconds=0,ppq=(double)span.tick/960.;
  long double begin=0;if(!am_arrange_prepared_seconds(&request->plan->timeline().tempo,request->plan->timeline().from,&begin)){fail("Pad Freeze clock unavailable");return;}
  seconds=(double)begin+(double)span.frame/44100.;int four=4;int64_t sample=(int64_t)std::llround(seconds*44100.);double bar=std::floor(ppq/4)*4;
  std::memcpy(position,&bpm,8);std::memcpy(position+8,&four,4);std::memcpy(position+12,&four,4);std::memcpy(position+16,&sample,8);std::memcpy(position+24,&seconds,8);std::memcpy(position+40,&ppq,8);std::memcpy(position+48,&bar,8);position[60]=1;
  std::memcpy(clock,position,sizeof position);
 }
 void mix(const float*l,const float*r,unsigned frames,int clear,int valid){
  if(!ready||request->failed.load())return;
  if(!valid||!l||!r||frames!=block||emitted>request->total){fail("Pad Freeze offline Mixer did not produce the full block");return;}
  unsigned count=(unsigned)std::min<uint64_t>(frames,request->total-emitted);unsigned char bytes[256*6];
  for(unsigned first=0;first<count;){unsigned n=std::min(256u,count-first);float peak=0;
   for(unsigned i=0;i<n;++i)for(unsigned ch=0;ch<2;++ch){float value=clear?0:(ch?r[first+i]:l[first+i]);
    if(!std::isfinite(value)||std::fabs(value)>1.f){fail("Pad Freeze exceeds WAV headroom");return;}
    peak=std::max(peak,std::fabs(value));int32_t q=(int32_t)std::lround(value*8388607.f);unsigned char*p=bytes+(i*2+ch)*3;p[0]=(unsigned char)q;p[1]=(unsigned char)(q>>8);p[2]=(unsigned char)(q>>16);
   }
   write_all(fd,bytes,n*6);if(peak>=1e-7f){last_signal=emitted+first+n;quiet=0;}else quiet+=n;first+=n;
  }
  emitted+=count;request->progress.store((unsigned)(emitted*100/request->total),std::memory_order_release);
 }
 void finish(){
  if(!ready||request->cancel.load()||request->failed.load()||emitted!=request->total||get<uint64_t>(context,0x9f8)||get<unsigned char>(context,0xa18))throw std::runtime_error("Pad Freeze native render incomplete or cancelled");
  if(quiet<4410)throw std::runtime_error("Pad Freeze tail exceeds 30 seconds; original retained");
  uint64_t trimmed=std::min(emitted,std::max(request->body,last_signal+4410));
  if(ftruncate(fd,(off_t)(44+trimmed*6)))throw std::runtime_error("Pad Freeze WAV trim failed");
  header(fd,trimmed);
  if(fsync(fd))throw std::runtime_error("Pad Freeze WAV flush failed");
  if(close(fd)){fd=-1;throw std::runtime_error("Pad Freeze WAV close failed");}fd=-1;
  auto slash=request->path.find_last_of('/');int directory=open(request->path.substr(0,slash).c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);
  if(directory<0)throw std::runtime_error("Pad Freeze directory unavailable");
  int flushed=(int)syscall(SYS_syncfs,directory);close(directory);if(flushed)throw std::runtime_error("Pad Freeze storage flush failed");
  request->frames=trimmed;std::fprintf(stderr,"PAD_FREEZE WAV_READY frames=%llu\n",(unsigned long long)trimmed);
 }
};
thread_local std::unique_ptr<Run>run;
}
bool pad_freeze_native_arm(void*services,const std::shared_ptr<PadFreezeRequest>&request){
 if(!services||!request||!request->plan||!request->total||request->total>(UINT32_MAX-36)/6)return false;
 std::lock_guard<std::mutex>lock(mutex);if(armed)return false;armed_services=services;armed=request;return true;
}
bool pad_freeze_make_plan(PreparedArrangement source,const am_arrange_tempo_point*points,unsigned count,uint64_t receipt,int64_t from,int64_t end,const std::shared_ptr<PadFreezeRequest>&request){try{
 source.length=std::max(source.length,end);std::unique_ptr<ArrangePlaybackPlan>plan;
 if(!request||!prepare_arrange_playback(source,points,count,receipt,from,end,from,44100,0,plan))return false;
 request->plan=std::shared_ptr<const ArrangePlaybackPlan>(plan.release());return true;
 }catch(...){return false;}}
extern "C" int am_pad_freeze_native_active(void){return run?1:0;}
extern "C" int am_pad_freeze_native_engine(void*engine){return run&&run->engine==engine;}
extern "C" int am_pad_freeze_native_prepare(uintptr_t base,void*context,void*engine,int after){try{
 if(!after){std::shared_ptr<PadFreezeRequest>request;
  {std::lock_guard<std::mutex>lock(mutex);if(armed&&armed_services&&get<void*>(armed_services,0x5c0)==engine){request=armed;armed.reset();armed_services=nullptr;}}
  if(!request)return 0;
  run.reset();run.reset(new Run(base,context,engine,request));return 1;
 }
 if(!run||run->context!=context||run->engine!=engine)return 0;
 run->prepare();return 1;
 }catch(const std::exception&e){
  if(run){if(!run->writer)run->writer=get<void*>(context,0xa38);run->fail(e.what());}
  else __atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);
  return 1;
 }catch(...){
  if(run){if(!run->writer)run->writer=get<void*>(context,0xa38);run->fail("Pad Freeze preparation failed");}
  else __atomic_store_n((unsigned char*)context+0xa18,1,__ATOMIC_RELEASE);
  return 1;
 }}
extern "C" int am_pad_freeze_native_frame(void*engine,void*clock){if(!run||run->engine!=engine)return 0;try{run->frame(clock);}catch(...){run->fail("Pad Freeze frame failed");}return 1;}
extern "C" int am_pad_freeze_native_mix(const float*l,const float*r,unsigned frames,int clear,int valid){if(!run)return 0;try{run->mix(l,r,frames,clear,valid);}catch(const std::exception&e){run->fail(e.what());}catch(...){run->fail("Pad Freeze WAV write failed");}return 1;}
extern "C" void am_pad_freeze_native_close(void*writer){if(!run||run->writer!=writer)return;try{run->finish();}catch(const std::exception&e){run->fail(e.what());}catch(...){run->fail("Pad Freeze finalization failed");}run.reset();}
void pad_freeze_native_complete(const std::shared_ptr<PadFreezeRequest>&request,bool invoked){
 {std::lock_guard<std::mutex>lock(mutex);if(armed==request){armed.reset();armed_services=nullptr;}}
 if(!invoked||!request->frames||request->cancel.load()){request->failed.store(true);if(request->error.empty())request->error="Pad Freeze native task did not finish";}
 request->finished.store(true,std::memory_order_release);
}

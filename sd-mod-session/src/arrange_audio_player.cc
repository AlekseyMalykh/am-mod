#include "arrange_audio_player.h"
#include "arrange_audio_asset.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include <pthread.h>
#include <stdexcept>
extern "C" uint64_t pt_epoch(void) __attribute__((weak));
extern "C" int am_arrange_tempo_elapsed(double,double,double*) __attribute__((weak));
namespace {
constexpr unsigned capacity=8192;
constexpr size_t budget=256u*1024u*1024u;
struct Audio {std::string name;uint64_t epoch,frames;unsigned rate;std::vector<float>pcm;};
struct Clip {arrange_audio_window window;std::shared_ptr<const Audio> audio;int64_t fade_in_end,fade_out_start;
 mutable bool natural_valid=false;mutable int64_t natural_frame=0;mutable double natural_source=0,natural_tick=0,natural_step=0;
 Clip(const arrange_audio_window&w,std::shared_ptr<const Audio>a,int64_t in,int64_t out):window(w),audio(std::move(a)),fade_in_end(in),fade_out_start(out){}
}; /* equal-power crossfade of overlapping blocks on a row */
struct Graph {uint64_t epoch,receipt;int64_t length;bool looping;std::string directory;std::vector<Clip>clips;std::vector<std::string>assets;};
struct Job {std::atomic<bool>done{false};std::shared_ptr<Graph>graph;std::shared_ptr<const Graph>previous;char error[128]{};};
/* Never destruct on RT or at static teardown while a detached IO job is running. */
struct Control {Job*job=nullptr;std::shared_ptr<const Graph>owner,ready;std::vector<std::shared_ptr<const Graph>>retired;char error[128]{};};
Control&control(){static Control*c=new Control;return *c;}
std::atomic<const Graph*>active{nullptr};std::atomic<unsigned>readers{0};std::atomic<bool>enabled{false};
static_assert(ATOMIC_POINTER_LOCK_FREE==2,"Audio graph pointer must be lock free");
static long double exact_ticks[capacity],exact_seconds[capacity];
static float left[capacity],right[capacity]; /* single native audio owner */
constexpr unsigned mix_slots=ARRANGE_AUDIO_WINDOWS;
struct MixSlot {std::atomic<uint64_t>track{0};std::atomic<uint32_t>out{255};std::atomic<float>gl{1},gr{1};};
MixSlot mix_table[mix_slots];std::atomic<unsigned>mix_count{0},mix_version{0};
/* Audio owner only: last consistent copy and the gains already applied per row. */
struct MixCopy {uint64_t track;unsigned out;float gl,gr;};MixCopy mix_copy[mix_slots];unsigned mix_copied;
struct MixRamp {uint64_t track;float gl,gr;};MixRamp mix_ramp[mix_slots];unsigned mix_ramps;
void mix_snapshot(){for(unsigned attempt=0;attempt<3;++attempt){unsigned v=mix_version.load(std::memory_order_acquire);if(v&1u){continue;}
  unsigned n=std::min(mix_count.load(std::memory_order_relaxed),mix_slots);MixCopy local[mix_slots];
  for(unsigned i=0;i<n;++i)local[i]={mix_table[i].track.load(std::memory_order_relaxed),mix_table[i].out.load(std::memory_order_relaxed),mix_table[i].gl.load(std::memory_order_relaxed),mix_table[i].gr.load(std::memory_order_relaxed)};
  std::atomic_thread_fence(std::memory_order_acquire);if(mix_version.load(std::memory_order_relaxed)!=v){continue;}
  std::copy(local,local+n,mix_copy);mix_copied=n;return;}}
const MixCopy*mix_find(uint64_t track){for(unsigned i=0;i<mix_copied;++i)if(mix_copy[i].track==track)return mix_copy+i;return nullptr;}
MixRamp*ramp_find(uint64_t track,float gl,float gr){for(unsigned i=0;i<mix_ramps;++i)if(mix_ramp[i].track==track)return mix_ramp+i;
  if(mix_ramps<mix_slots){mix_ramp[mix_ramps]={track,gl,gr};return mix_ramp+mix_ramps++;}mix_ramp[0]={track,gl,gr};return mix_ramp;}
uint32_t le(const unsigned char*p,unsigned n){uint32_t v=0;for(unsigned i=0;i<n;++i)v|=uint32_t(p[i])<<(8*i);return v;}
void read(std::ifstream&f,void*out,size_t size){if(!f.read((char*)out,size))throw std::runtime_error("Truncated Arrange WAV");}
std::shared_ptr<const Audio>load(const std::string&dir,const std::string&name,uint64_t epoch,uint64_t frames,size_t&bytes){
 if(name.empty()||name.size()>127||name[0]=='/'||name.find("..")!=std::string::npos||name.find('\\')!=std::string::npos)throw std::runtime_error("Invalid Arrange WAV name");
 std::ifstream f(dir+"/"+name,std::ios::binary);if(!f){if(arrange_audio_asset_missing(dir.c_str(),name.c_str()))return {};throw std::runtime_error("Cannot open Arrange WAV");}
 unsigned char h[24];read(f,h,12);if(std::memcmp(h,"RIFF",4)||std::memcmp(h+8,"WAVE",4))throw std::runtime_error("Invalid Arrange WAV");
 unsigned format=0,channels=0,bits=0,align=0,rate=0;uint64_t size=0;std::streampos data=0;
 for(unsigned guard=0;guard<128&&f;++guard){read(f,h,8);uint32_t n=le(h+4,4);auto at=f.tellg();
  if(!std::memcmp(h,"fmt ",4)&&n>=16){read(f,h,16);format=le(h,2);channels=le(h+2,2);rate=le(h+4,4);align=le(h+12,2);bits=le(h+14,2);}
  else if(!std::memcmp(h,"data",4)){data=at;size=n;break;}
  f.seekg(at+std::streamoff(n)+std::streamoff(n&1));}
 if(!data||channels<1||channels>2||rate<8000||rate>192000||align!=channels*(bits/8)||!align||size%align||size/align!=frames||
  !((format==1&&(bits==16||bits==24||bits==32))||(format==3&&bits==32)))throw std::runtime_error("Unsupported Arrange WAV format or length");
 if(frames>budget/(2*sizeof(float))||bytes>budget-size_t(frames)*2*sizeof(float))throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");
 bytes+=size_t(frames)*2*sizeof(float);auto a=std::make_shared<Audio>();a->name=name;a->epoch=epoch;a->frames=frames;a->rate=rate;a->pcm.resize(size_t(frames)*2);
 f.seekg(data);unsigned char block[8192];uint64_t at=0;
 while(at<frames){unsigned count=(unsigned)std::min<uint64_t>(frames-at,sizeof block/align);read(f,block,count*align);
  for(unsigned i=0;i<count;++i)for(unsigned ch=0;ch<2;++ch){auto p=block+i*align+(ch<channels?ch:0)*(bits/8);float v=0;
   if(format==3)std::memcpy(&v,p,4);else if(bits==16)v=float(int16_t(le(p,2)))/32768.f;
   else if(bits==24){int32_t x=int32_t(le(p,3));if(x&0x800000)x-=0x1000000;v=float(x)/8388608.f;}
   else v=float(int32_t(le(p,4)))/2147483648.f;
   if(!std::isfinite(v))throw std::runtime_error("Non-finite Arrange WAV audio");
   a->pcm[size_t(at+i)*2+ch]=v;}
  at+=count;}
 return a;
}
void*worker(void*ptr){auto&j=*(Job*)ptr;try{size_t bytes=0;
 for(size_t i=0;i<j.graph->clips.size();++i){auto&c=j.graph->clips[i];const auto&name=j.graph->assets[i];
  if(arrange_audio_asset_missing(j.graph->directory.c_str(),name.c_str()))continue;
  for(size_t k=0;k<i;++k)if(j.graph->assets[k]==name&&j.graph->clips[k].window.frames==c.window.frames){c.audio=j.graph->clips[k].audio;break;}
  if(!c.audio&&j.previous&&j.previous->epoch==j.graph->epoch&&j.previous->directory==j.graph->directory)
   for(const auto&old:j.previous->clips)if(old.audio&&old.audio->name==name&&old.audio->frames==c.window.frames){c.audio=old.audio;bytes+=c.audio->pcm.size()*sizeof(float);break;}
  if(!c.audio)c.audio=load(j.graph->directory,name,j.graph->epoch,c.window.frames,bytes);
  if(bytes>budget)throw std::runtime_error("Arrange audio exceeds 256 MB memory budget");
 }
 /* Silent blocks must not fade an overlapping available block. */
 auto&cs=j.graph->clips;for(size_t x=0;x<cs.size();++x)for(size_t y=0;y<cs.size();++y){
  if(x==y||!cs[x].audio||!cs[y].audio){continue;}const auto&a=cs[x].window;const auto&b=cs[y].window;
  if(!a.track||a.track!=b.track||!(b.start<a.start||(b.start==a.start&&b.clip<a.clip)))continue;
  int64_t lo=a.start,hi=std::min(a.start+a.length,b.start+b.length);if(hi<=lo)continue;
  cs[x].fade_in_end=std::max(cs[x].fade_in_end,hi);cs[y].fade_out_start=std::min(cs[y].fade_out_start,lo);
 }
 }catch(const std::exception&e){std::snprintf(j.error,sizeof j.error,"%s",e.what());}catch(...){std::snprintf(j.error,sizeof j.error,"Arrange audio loading failed");}
 j.done.store(true,std::memory_order_release);return nullptr;}
bool matches(const Graph&g,const arrange_audio_window*w,const char assets[][128],unsigned n,const char*dir,uint64_t epoch,uint64_t receipt,int64_t length,int looping){
 if(g.epoch!=epoch||g.receipt!=receipt||g.length!=length||g.directory!=dir||g.clips.size()!=n||g.looping!=(looping!=0))return false;
 for(unsigned i=0;i<n;++i){const auto&a=g.clips[i].window;const auto&b=w[i];if(!std::memchr(assets[i],0,128)||g.assets[i]!=assets[i]||a.clip!=b.clip||a.mix!=b.mix||a.track!=b.track||a.source!=b.source||a.frames!=b.frames||a.first!=b.first||a.end!=b.end||a.start!=b.start||a.length!=b.length)return false;}return true;
}
bool availability_matches(const Graph&g){for(size_t i=0;i<g.clips.size();++i){
 if(arrange_audio_asset_missing(g.directory.c_str(),g.assets[i].c_str())!=!g.clips[i].audio)return false;}
 return true;
}
void reclaim(Control&c){if(!readers.load(std::memory_order_seq_cst))c.retired.clear();}
}
extern "C" void arrange_audio_player_mix_begin(){mix_version.fetch_add(1,std::memory_order_acq_rel);}
extern "C" void arrange_audio_player_mix(unsigned slot,uint64_t track,unsigned out,float db,float pan){
 if(slot>=mix_slots){return;}
 if(!std::isfinite(db)){db=-1000;}
 if(!std::isfinite(pan)){pan=0;}
pan=std::max(-1.f,std::min(1.f,pan));float g=db<=-100?0.f:std::pow(10.f,std::min(db,12.f)/20.f);
 mix_table[slot].track.store(track,std::memory_order_relaxed);mix_table[slot].out.store(out<=8||out==255?out:255,std::memory_order_relaxed);
 mix_table[slot].gl.store(g*(pan>0?1-pan:1),std::memory_order_relaxed);mix_table[slot].gr.store(g*(pan<0?1+pan:1),std::memory_order_relaxed);}
extern "C" void arrange_audio_player_mix_end(unsigned count){mix_count.store(std::min(count,mix_slots),std::memory_order_relaxed);mix_version.fetch_add(1,std::memory_order_acq_rel);}
extern "C" const char*arrange_audio_player_error(){return control().error;}
extern "C" void arrange_audio_player_enable(int on){enabled.store(on!=0,std::memory_order_release);}
extern "C" void arrange_audio_player_collect(uint64_t epoch,int retain){
 auto&c=control();
 if(c.job&&(!retain||c.job->graph->epoch!=epoch)&&c.job->done.load(std::memory_order_acquire)){delete c.job;c.job=nullptr;}
 if(!retain||(c.owner&&c.owner->epoch!=epoch)){
  active.store(nullptr,std::memory_order_seq_cst);
  if(!readers.load(std::memory_order_seq_cst)){c.owner.reset();c.retired.clear();if(c.ready&&(!retain||c.ready->epoch!=epoch))c.ready.reset();}
 }else reclaim(c);
}
extern "C" int arrange_audio_player_prepare(const arrange_audio_window*w,const char assets[][128],unsigned n,const char*dir,uint64_t epoch,uint64_t receipt,int64_t length,int looping){
 auto&c=control();reclaim(c);
 if(c.retired.size()>=2)return 0; /* defer publication until an audio quiescent point */
 if(!dir||!epoch||!receipt||length<=0||n>ARRANGE_AUDIO_WINDOWS||(n&&(!w||!assets)))return -1;
 if(c.job){auto*j=c.job;if(!j->done.load(std::memory_order_acquire))return 0;
  bool same=matches(*j->graph,w,assets,n,dir,epoch,receipt,length,looping);
  if(same&&j->error[0]){std::snprintf(c.error,sizeof c.error,"%s",j->error);delete j;c.job=nullptr;return -1;}
  if(same){c.ready=j->graph;c.error[0]=0;}
  delete j;c.job=nullptr;if(same)return 1;
 }
 if(c.ready&&matches(*c.ready,w,assets,n,dir,epoch,receipt,length,looping)&&availability_matches(*c.ready))return 1;
 if(c.owner&&matches(*c.owner,w,assets,n,dir,epoch,receipt,length,looping)&&availability_matches(*c.owner)){c.ready.reset();return 1;}
 try{std::unique_ptr<Job>j(new Job);j->graph=std::make_shared<Graph>();j->graph->epoch=epoch;j->graph->receipt=receipt;j->graph->length=length;j->graph->looping=looping!=0;j->graph->directory=dir;j->previous=c.owner;
  for(unsigned i=0;i<n;++i){const auto&v=w[i];if(v.source>=128||!v.frames||v.first>=v.end||v.end>v.frames||v.start<0||v.length<=0||v.start>length-v.length||!std::memchr(assets[i],0,128))throw std::runtime_error("Invalid Arrange audio window");
   j->graph->clips.push_back({v,{},v.start,v.start+v.length});j->graph->assets.emplace_back(assets[i]);}
  pthread_t t;if(pthread_create(&t,nullptr,worker,j.get()))throw std::runtime_error("Cannot start Arrange audio loader");pthread_detach(t);c.job=j.release();return 0;
 }catch(const std::exception&e){std::snprintf(c.error,sizeof c.error,"%s",e.what());return -1;}
}
extern "C" int arrange_audio_player_commit(uint64_t epoch,uint64_t receipt){
 auto&c=control();if(!c.ready||c.ready->epoch!=epoch||c.ready->receipt!=receipt)return c.owner&&c.owner->epoch==epoch&&c.owner->receipt==receipt;
 if(c.retired.size()>=2)return 0;
 try{if(c.owner)c.retired.push_back(c.owner);}catch(...){return 0;}
 c.owner=std::move(c.ready);active.store(c.owner.get(),std::memory_order_seq_cst);reclaim(c);return 1;
}
/* PCM needs one inverse position per output sample. Use binary64 libm here:
 * ARM long-double expm1 is software quad math. The control/timeline origin
 * and loop arithmetic remain long double; no per-clip tempo inversion. */
static bool pcm_tick(const am_arrange_tempo_prepared&m,long double seconds,long double&tick){
 if(!m.segments||!m.count)return false;
 unsigned lo=0,hi=m.count;
 while(hi-lo>1){unsigned mid=lo+(hi-lo)/2;if(m.segments[mid].seconds<=seconds)lo=mid;else hi=mid;}
 const auto&s=m.segments[lo];double delta=double(seconds-s.seconds),bpm=double(s.bpm),slope=double(s.slope);
 double distance=slope==0?delta*bpm*16.:bpm*std::expm1(delta*slope*16.)/slope;
 tick=s.tick+(long double)distance;return std::isfinite(tick)&&tick>=0;
}
static int render(double tick,double step,unsigned frames,unsigned rate,int64_t clock_frame,arrange_audio_emit emit,void*user,const am_arrange_timeline_plan*plan=nullptr,const am_arrange_timeline_span*span=nullptr,uint64_t receipt=0){
 if((!plan&&!enabled.load(std::memory_order_acquire))||!frames||frames>capacity||!emit||!std::isfinite(tick)||tick<0||!std::isfinite(step)||step<=0)return 0;
 readers.fetch_add(1,std::memory_order_seq_cst);const Graph*g=active.load(std::memory_order_seq_cst);int result=0;
 if(g&&pt_epoch&&pt_epoch()!=g->epoch)g=nullptr;
 if(plan){
  if(!span||!g||g->epoch!=plan->epoch||g->receipt!=receipt||span->epoch!=plan->epoch||!plan->rate||span->frames>frames){readers.fetch_sub(1,std::memory_order_seq_cst);return -1;}
  long double from=0,to=0;
  if(!am_arrange_prepared_seconds(&plan->tempo,plan->from,&from)||!am_arrange_prepared_seconds(&plan->tempo,plan->to,&to)||to<=from){readers.fetch_sub(1,std::memory_order_seq_cst);return -1;}
  for(unsigned i=0;i<span->frames;++i){
   long double elapsed=span->elapsed+(long double)i/plan->rate;
   if(plan->looping){long double length=to-from;long double eps=16*LDBL_EPSILON*std::fmax(1.L,std::fabs(elapsed));elapsed-=std::floor((elapsed+eps)/length)*length;if(elapsed<0)elapsed=0;}
   exact_seconds[i]=from+elapsed;
   if(!pcm_tick(plan->tempo,exact_seconds[i],exact_ticks[i])){readers.fetch_sub(1,std::memory_order_seq_cst);return -1;}
   long double rounded=std::round(exact_ticks[i]);if(std::fabs(exact_ticks[i]-rounded)<1e-9L)exact_ticks[i]=rounded;
  }
 }
 if(g){result=1;mix_snapshot();uint64_t touched[mix_slots];float target_l[mix_slots],target_r[mix_slots];unsigned touched_count=0;
  for(const auto&c:g->clips){if(!c.audio)continue;const auto&w=c.window;bool sound=false;
  double begin=g->looping?std::fmod(tick,double(g->length)):tick,end=begin+double(frames)*step;
  if(!plan&&end<=double(g->length)&&(double(w.start)>=end||double(w.start+w.length)<=begin))continue;
  long double clip_seconds=0;if(plan&&!am_arrange_prepared_seconds(&plan->tempo,w.start,&clip_seconds)){result=-1;break;}
  double natural_source=0,natural_step=rate?double(c.audio->rate)/rate:0;bool natural=false;
  if(!plan&&rate&&clock_frame>=0&&am_arrange_tempo_elapsed){double elapsed;
   if(c.natural_valid&&begin>=c.natural_tick&&clock_frame>=c.natural_frame&&fabs(begin-(c.natural_tick+(clock_frame-c.natural_frame)*c.natural_step))<=fmax(8.,step*frames)){
    natural_source=c.natural_source+(clock_frame-c.natural_frame)*natural_step;natural=true;
   }else if(am_arrange_tempo_elapsed(double(w.start),begin,&elapsed)){natural_source=double(w.first)+elapsed*c.audio->rate;natural=true;}
   if(natural){c.natural_valid=true;c.natural_frame=clock_frame;c.natural_source=natural_source;c.natural_tick=begin;c.natural_step=step;}
  }
  for(unsigned i=0;i<frames;++i){left[i]=right[i]=0;if(plan&&i>=span->frames)continue;double t=plan?double(exact_ticks[i]):tick+double(i)*step;if(!plan&&g->looping)t=std::fmod(t,double(g->length));if(t<w.start||t>=w.start+w.length)continue;
   double frame=plan?double((long double)w.first+(exact_seconds[i]-clip_seconds)*c.audio->rate):natural?natural_source+i*natural_step:double(w.first)+(t-double(w.start))*double(w.end-w.first)/double(w.length);
   if(natural&&t<begin){double elapsed;if(!am_arrange_tempo_elapsed(double(w.start),t,&elapsed))continue;frame=double(w.first)+elapsed*c.audio->rate;}
   if(frame<double(w.first)||frame>=double(w.end))continue;
   uint64_t a=(uint64_t)frame,b=std::min(a+1,w.end-1);if(a>=w.end)continue;
   float f=float(frame-double(a));left[i]=c.audio->pcm[a*2]*(1-f)+c.audio->pcm[b*2]*f;right[i]=c.audio->pcm[a*2+1]*(1-f)+c.audio->pcm[b*2+1]*f;sound=true;
   if(t<double(c.fade_in_end)||t>=double(c.fade_out_start)){double x=1;
    if(t<double(c.fade_in_end))x*=std::sin((t-double(w.start))/double(c.fade_in_end-w.start)*1.5707963267948966);
    if(t>=double(c.fade_out_start))x*=std::cos((t-double(c.fade_out_start))/double(w.start+w.length-c.fade_out_start)*1.5707963267948966);
    left[i]*=float(x);right[i]*=float(x);}
  }
  if(!sound)continue;
  /* Row level/pan, ramped over the block from the gain applied last time; Out of the row. */
  uint64_t mix=w.mix?w.mix:w.track;const MixCopy*m=mix?mix_find(mix):nullptr;unsigned out=m?m->out:255u;float gl=m?m->gl:1.f,gr=m?m->gr:1.f;
  MixRamp*ramp=ramp_find(mix,gl,gr);float sl=ramp->gl,sr=ramp->gr;
  if(sl!=gl||sr!=gr||gl!=1.f||gr!=1.f)for(unsigned i=0;i<frames;++i){float k=float(i+1)/float(frames);left[i]*=sl+(gl-sl)*k;right[i]*=sr+(gr-sr)*k;}
  bool seen=false;for(unsigned j=0;j<touched_count;++j)seen|=touched[j]==mix;if(!seen&&touched_count<mix_slots){touched[touched_count]=mix;target_l[touched_count]=gl;target_r[touched_count]=gr;++touched_count;}
  if(!emit(user,w.source,out,left,right,frames)){result=-1;break;}
 }
  for(unsigned j=0;j<touched_count;++j){MixRamp*ramp=ramp_find(touched[j],target_l[j],target_r[j]);ramp->gl=target_l[j];ramp->gr=target_r[j];}
 }
 readers.fetch_sub(1,std::memory_order_seq_cst);return result;
}
extern "C" int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit emit,void*user){return render(tick,step,frames,0,-1,emit,user);}
extern "C" int arrange_audio_player_render_at(double tick,double step,unsigned frames,unsigned rate,int64_t frame,arrange_audio_emit emit,void*user){return render(tick,step,frames,rate,frame,emit,user);}

extern "C" int arrange_audio_player_render_timeline(const am_arrange_timeline_plan*p,const am_arrange_timeline_span*s,uint64_t receipt,unsigned frames,arrange_audio_emit emit,void*user){
 if(!p||!s)return -1;
 return render(0,1,frames,0,-1,emit,user,p,s,receipt);
}

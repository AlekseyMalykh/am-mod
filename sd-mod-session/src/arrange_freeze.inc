/* Included by pattern_tools.cc: control-owner snapshot, private worker DSP,
 * one Store commit. No live slot, native Sequence or Song is edited. */
#include "synth.h"
#include "memory_guard.h"
#include "mixer_model.h"
#include "source_channel.h"
extern "C" int sample_record_mix_snapshot(mixer_project*,int*) __attribute__((weak));
#pragma weak am_synth_instance_param_get
#include "pad_freeze_native.h"
#include <chrono>
#include "synth_tracks.h"
#include "external_plugin_runtime.h"
#include "fx_native.h"
#include "freeze_resources.h"
#pragma weak rear_freeze_resources_begin
#pragma weak rear_freeze_resources_poll
#pragma weak rear_freeze_resources_finish
#pragma weak rear_freeze_resources_keep_files
#pragma weak rear_freeze_resources_error
#include "arrange_probability.h"
#include "arrange_ratchet.h"
#include <thread>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#pragma weak am_synth_offline_create
#pragma weak am_synth_offline_destroy
#pragma weak am_synth_offline_note
#pragma weak am_synth_offline_render
#pragma weak fx_native_application_formats
#pragma weak fx_native_backend
#pragma weak fx_program_prepare
#pragma weak fx_program_process
#pragma weak fx_program_destroy
#pragma weak am_arrange_tick_to_seconds
#pragma weak am_arrange_seconds_to_tick
#pragma weak am_arrange_tempo_at
#pragma weak am_arrange_probability_accept
#pragma weak am_arrange_ratchet_part_get
namespace {
struct FreezeEvent {uint64_t frame,token;unsigned pitch,velocity;bool on;};
struct FreezePart {
 uint64_t id=0,instrument=0,external=0,body=0,last=0;
 int64_t start=0,length=0;unsigned char parameters[AM_SYNTH_PARAMS]{};
 fx_chain_config fx{};fx_native_context native{};
 std::vector<FreezeEvent>events;
 std::shared_ptr<PadFreezeRequest>pad;
};
struct FreezeJob {
 uint64_t epoch=0,receipt=0,pcm_frames=64u*1024u*1024u/8;std::string directory,error;
 std::vector<am_arrange_tempo_point>tempo;
 std::vector<FreezePart>parts;std::vector<uint64_t>ids;
 std::vector<pt_arr_audio_take>takes;std::vector<std::string>files;
 std::atomic<bool>cancel{false},done{false};std::atomic<unsigned>progress{0};
 std::atomic<unsigned>current_part{0};
 std::thread worker;bool keep=false,committed=false;unsigned resources=0;
 ~FreezeJob(){cancel.store(true);if(worker.joinable())worker.join();if(!keep)for(const auto&p:files)unlink(p.c_str());}
};
std::unique_ptr<FreezeJob>freeze_job;std::string freeze_error;
long double freeze_seconds(const FreezeJob&j,long double tick){long double s=0;
 if(!am_arrange_tick_to_seconds(j.tempo.data(),(unsigned)j.tempo.size(),tick,&s))throw std::runtime_error("Freeze tempo conversion failed");
 return s;}
uint64_t freeze_frame(const FreezeJob&j,long double tick,long double origin){
 long double f=(freeze_seconds(j,tick)-origin)*44100;
 if(!std::isfinite(f)||f<0||f>44100.L*3600)return UINT64_MAX;
 return (uint64_t)std::ceil(f-1e-8L);
}
void freeze_write(int fd,const void*bytes,size_t size){const char*p=(const char*)bytes;while(size){ssize_t n=write(fd,p,size);if(n<0&&errno==EINTR)continue;if(n<=0)throw std::runtime_error("Freeze WAV write failed (space/I/O)");p+=n;size-=size_t(n);}}
// Offline writer. Retain the full tail scan but defer exact PCM24 zero
// blocks beyond the body. A late echo materializes the gap in order.
struct FreezePcmWriter {
 int fd;
 unsigned char data[49152];
 size_t used=0;
 uint64_t deferred=0,written=0;
 unsigned batches=0;
 explicit FreezePcmWriter(int file):fd(file){}
 void flush(){
  if(!used)return;
  freeze_write(fd,data,used);written+=used;used=0;++batches;
 }
 void append(const unsigned char*src,uint64_t bytes){
  while(bytes){
   size_t n=(size_t)std::min<uint64_t>(sizeof(data)-used,bytes);
   if(src){std::memcpy(data+used,src,n);src+=n;}
   else std::memset(data+used,0,n);
   used+=n;bytes-=n;
   if(used==sizeof(data))flush();
  }
 }
 void push(const unsigned char*pcm,unsigned bytes,bool tail){
  if(tail){
   unsigned i=0;while(i<bytes&&!pcm[i])++i;
   if(i==bytes){deferred+=bytes;return;}
  }
  append(nullptr,deferred);deferred=0;append(pcm,bytes);
 }
 void finish(uint64_t bytes){
  if(bytes>written+used){
   uint64_t pad=bytes-written-used;
   if(pad>deferred)throw std::runtime_error("Freeze PCM accounting error");
   append(nullptr,pad);
  }else if(bytes>=written)used=(size_t)(bytes-written);
  else used=0; // ftruncate removes sub-threshold dither already flushed.
  flush();
 }
};
void freeze_u32(unsigned char*p,uint32_t v){for(unsigned n=0;n<4;++n)p[n]=(unsigned char)(v>>(8*n));}
void freeze_header(int fd,uint64_t frames){unsigned char h[44]{};std::memcpy(h,"RIFF",4);freeze_u32(h+4,(uint32_t)(36+frames*6));std::memcpy(h+8,"WAVEfmt ",8);freeze_u32(h+16,16);h[20]=1;h[22]=2;freeze_u32(h+24,44100);freeze_u32(h+28,44100*6);h[32]=6;h[34]=24;std::memcpy(h+36,"data",4);freeze_u32(h+40,(uint32_t)(frames*6));if(lseek(fd,0,SEEK_SET)<0)throw std::runtime_error("Freeze WAV seek failed");freeze_write(fd,h,sizeof h);}
struct FreezeClock {FreezeJob*j;FreezePart*p;uint64_t frame;};
int freeze_position(void*user,void*out,uint64_t*block){
 auto*c=(FreezeClock*)user;long double tick=0,bpm=0;
 const auto seconds=freeze_seconds(*c->j,c->p->start)+(long double)c->frame/44100;
 if(!am_arrange_seconds_to_tick(c->j->tempo.data(),(unsigned)c->j->tempo.size(),seconds,&tick)||!am_arrange_tempo_at(c->j->tempo.data(),(unsigned)c->j->tempo.size(),tick,&bpm))return 0;
 std::memset(out,0,88);double b=(double)bpm,sec=(double)seconds,beat=(double)(tick/960),bar=std::floor(beat/4)*4;int four=4;int64_t sample=(int64_t)std::llround(seconds*44100);
 auto*p=(char*)out;std::memcpy(p,&b,8);std::memcpy(p+8,&four,4);std::memcpy(p+12,&four,4);std::memcpy(p+16,&sample,8);std::memcpy(p+24,&sec,8);std::memcpy(p+40,&beat,8);std::memcpy(p+48,&bar,8);p[60]=1;*block=c->frame+1;return 1;
}
void freeze_run(FreezeJob*j){try{
 uint64_t bytes=0;
 for(size_t part=0;part<j->parts.size();++part){
  if(am_mp_background)am_mp_background();
  auto&p=j->parts[part];
  j->current_part.store((unsigned)part+1,std::memory_order_release);
  if(j->cancel.load())throw std::runtime_error("Freeze cancelled");
  if(p.pad){
   std::string folder=j->directory+"/Freeze3";if(mkdir(folder.c_str(),0755)&&errno!=EEXIST)throw std::runtime_error("Cannot create persistent Freeze folder");
   struct stat st{};if(lstat(folder.c_str(),&st)||!S_ISDIR(st.st_mode))throw std::runtime_error("Invalid Freeze folder");
   std::string pattern=folder+"/Freeze-XXXXXX.wav";std::vector<char>name(pattern.begin(),pattern.end());name.push_back(0);
   int fd=mkstemps(name.data(),4);if(fd<0)throw std::runtime_error("Cannot create Pad Freeze WAV");close(fd);
   j->files.emplace_back(name.data());p.pad->path=name.data();p.pad->requested.store(true,std::memory_order_release);
   /* Native task cancellation must acknowledge close before any file/plan
    * can be reclaimed. The UI poll services the existing model queue. */
   while(!p.pad->released.load(std::memory_order_acquire)){
    if(j->cancel.load()||pt_epoch()!=j->epoch)p.pad->cancel.store(true,std::memory_order_release);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
   }
   if(p.pad->failed.load()||j->cancel.load())throw std::runtime_error(p.pad->error.empty()?"Pad Freeze cancelled":p.pad->error);
   uint64_t frame=p.pad->frames;
   if(frame<p.body||bytes/6+frame>j->pcm_frames||bytes+frame*6>256u*1024u*1024u)throw std::runtime_error("Pad Freeze exceeds available Arrange PCM budget");
   bytes+=frame*6;pt_arr_audio_take take{};take.start=p.start;take.frames=frame;take.rate=44100;take.sources=1;take.bpm=j->tempo[0].bpm;
   long double end=0;if(!am_arrange_seconds_to_tick(j->tempo.data(),(unsigned)j->tempo.size(),freeze_seconds(*j,p.start)+(long double)frame/44100,&end))throw std::runtime_error("Pad Freeze timing failed");
   take.length=std::max<int64_t>(p.length,(int64_t)std::ceil(end)-p.start);std::snprintf(take.asset,sizeof take.asset,"Freeze3/%s",strrchr(name.data(),'/')+1);j->takes.push_back(take);
   j->progress.store((unsigned)((part+1)*100/j->parts.size()));continue;
  }
  void*builtin=nullptr,*external=nullptr;fx_program*fx=nullptr;
  struct DSP {void*&b;void*&e;fx_program*&f;~DSP(){if(f)fx_program_destroy(f);if(e)am_external_fx_destroy(e);if(b)am_synth_offline_destroy(b);}}dsp{builtin,external,fx};
  if(p.external){external=am_external_offline_create?am_external_offline_create(p.external):nullptr;if(!external)throw std::runtime_error("Freeze plugin unavailable");}
  else {builtin=am_synth_offline_create?am_synth_offline_create(p.parameters):nullptr;if(!builtin)throw std::runtime_error("Freeze builtin renderer unavailable");}
  FreezeClock clock{j,&p,0};fx_backend backend{};
  p.native.position_user=&clock;p.native.position=freeze_position;
  uint64_t block=0;if(!freeze_position(&clock,p.native.initial_position,&block))throw std::runtime_error("Freeze clock unavailable");
  if(fx_native_backend&&p.native.base)fx_native_backend(&p.native,&backend);
  if(p.fx.count){fx=fx_program_prepare?fx_program_prepare(&p.fx,44100,&backend):nullptr;if(!fx)throw std::runtime_error("Freeze instrument FX unavailable");}
  std::string folder=j->directory+"/Freeze3";if(mkdir(folder.c_str(),0755)&&errno!=EEXIST)throw std::runtime_error("Cannot create persistent Freeze folder");
  struct stat folder_stat{};if(lstat(folder.c_str(),&folder_stat)||!S_ISDIR(folder_stat.st_mode))throw std::runtime_error("Invalid Freeze folder");
  std::string pattern=folder+"/Freeze-XXXXXX.wav";std::vector<char>name(pattern.begin(),pattern.end());name.push_back(0);
  int fd=mkstemps(name.data(),4);if(fd<0)throw std::runtime_error("Cannot create Freeze WAV");
  struct File {int fd;~File(){if(fd>=0)close(fd);}}file{fd};j->files.emplace_back(name.data());freeze_header(fd,0);
  FreezePcmWriter writer(fd);
  uint64_t frame=0,quiet=0,last_signal=0;const bool guard_tail=external||p.fx.count;size_t next=0;const uint64_t minimum=std::max(p.body,p.last),limit=minimum+44100*30;
  if(limit>(UINT32_MAX-36)/6)throw std::runtime_error("Freeze WAV too long");
  float l[256],r[256],stereo[512];unsigned char pcm[1536];
  struct Held {uint64_t token=0;unsigned pitch=0,velocity=0;}held[8];uint64_t sent[128]{};
  while(frame<limit){
   if(j->cancel.load()||pt_epoch()!=j->epoch)throw std::runtime_error("Freeze cancelled/project changed");
   unsigned n=(unsigned)std::min<uint64_t>(256,limit-frame);std::memset(l,0,sizeof l);std::memset(r,0,sizeof r);std::memset(stereo,0,sizeof stereo);
   const size_t first=next;while(next<p.events.size()&&p.events[next].frame<frame+n)++next;
   if(external){am_external_offline_event events[512];unsigned count=0;
    for(size_t k=first;k<next;){const uint64_t at=p.events[k].frame;
     do {const auto&e=p.events[k++];
      if(e.on){unsigned slot=0;for(unsigned i=0;i<8;++i){if(!held[i].token){slot=i;break;}if(held[i].token<held[slot].token)slot=i;}held[slot].token=e.token;held[slot].pitch=e.pitch;held[slot].velocity=e.velocity;}
      else for(auto&h:held)if(h.token==e.token)h.token=0;
     }while(k<next&&p.events[k].frame==at);
     uint64_t desired[128]{};unsigned velocity[128]{};for(const auto&h:held)if(h.token&&h.token>=desired[h.pitch]){desired[h.pitch]=h.token;velocity[h.pitch]=h.velocity;}
     for(unsigned pitch=0;pitch<128;++pitch)if(desired[pitch]!=sent[pitch]){
      auto emit=[&](unsigned kind,unsigned value){if(count==512)throw std::runtime_error("Too many Freeze events per audio block");auto&v=events[count++];v.offset=(unsigned)(at-frame);v.data[0]=(unsigned char)kind;v.data[1]=(unsigned char)pitch;v.data[2]=(unsigned char)value;};
      if(sent[pitch])emit(0x80,0);
      if(desired[pitch])emit(0x90,velocity[pitch]);
      sent[pitch]=desired[pitch];
     }
    }
    long double tick=0,bpm=0;const auto seconds=freeze_seconds(*j,p.start)+(long double)frame/44100;
    if(!am_arrange_seconds_to_tick(j->tempo.data(),(unsigned)j->tempo.size(),seconds,&tick)||!am_arrange_tempo_at(j->tempo.data(),(unsigned)j->tempo.size(),tick,&bpm)||!am_external_offline_process(external,stereo,n,events,count,(double)bpm,(double)(tick/960),(int64_t)std::llround(seconds*44100)))throw std::runtime_error("Freeze plugin DSP failed");
   }else{unsigned at=0;for(size_t k=first;k<next;++k){const auto&e=p.events[k];unsigned offset=(unsigned)(e.frame-frame);if(offset>at)am_synth_offline_render(builtin,l+at,r+at,offset-at);if(!am_synth_offline_note(builtin,e.token,e.pitch,e.velocity,e.on))throw std::runtime_error("Freeze note failed");at=offset;}if(at<n)am_synth_offline_render(builtin,l+at,r+at,n-at);for(unsigned i=0;i<n;++i){stereo[2*i]=l[i];stereo[2*i+1]=r[i];}}
   clock.frame=frame;if(fx)fx_program_process(fx,stereo,n);
   float peak=0;for(unsigned i=0;i<n*2;++i){float v=stereo[i];if(!std::isfinite(v)||std::fabs(v)>1.f)throw std::runtime_error("Freeze audio exceeds WAV headroom");peak=std::max(peak,std::fabs(v));int32_t q=(int32_t)std::lround(v*8388607.f);pcm[3*i]=(unsigned char)q;pcm[3*i+1]=(unsigned char)(q>>8);pcm[3*i+2]=(unsigned char)(q>>16);}
   if(peak>=1e-7f)last_signal=frame+n;
   if(bytes/6+std::max(minimum,last_signal+4410)>j->pcm_frames)throw std::runtime_error("Freeze exceeds available Arrange PCM budget");
   if(bytes+n*6>256u*1024u*1024u)throw std::runtime_error("Freeze exceeds 256 MB file budget");
   writer.push(pcm,n*6,frame>=minimum);frame+=n;
   if(frame>=minimum&&next==p.events.size()){quiet=peak<1e-7f?quiet+n:0;if(quiet>=4410&&(!guard_tail||frame==limit))break;}
   j->progress.store((unsigned)((part*100+std::min<uint64_t>(99,frame*100/std::max<uint64_t>(1,guard_tail?limit:minimum)))/j->parts.size()));
  }
  if(quiet<4410)throw std::runtime_error("Freeze tail exceeds 30 seconds; original retained");
  const uint64_t trimmed=std::min(frame,std::max(minimum,last_signal+4410));
  writer.finish(trimmed*6);
  std::fprintf(stderr,"FREEZE_PCM scanned=%llu kept=%llu written_bytes=%llu batches=%u\n",
   (unsigned long long)frame,(unsigned long long)trimmed,(unsigned long long)writer.written,writer.batches);
  if(ftruncate(fd,(off_t)(44+trimmed*6)))throw std::runtime_error("Freeze WAV trim failed");
  frame=trimmed;bytes+=frame*6;
  freeze_header(fd,frame);if(fsync(fd))throw std::runtime_error("Freeze WAV flush failed");if(close(fd)){file.fd=-1;throw std::runtime_error("Freeze WAV close failed");}file.fd=-1;
  int directory_fd=open(folder.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(directory_fd<0)throw std::runtime_error("Cannot open Freeze storage for flush");int flushed=(int)syscall(SYS_syncfs,directory_fd);close(directory_fd);if(flushed)throw std::runtime_error("Cannot flush persistent Freeze storage");
  pt_arr_audio_take take{};take.start=p.start;take.frames=frame;take.rate=44100;take.sources=1;take.bpm=j->tempo[0].bpm;
  long double end=0;if(!am_arrange_seconds_to_tick(j->tempo.data(),(unsigned)j->tempo.size(),freeze_seconds(*j,p.start)+(long double)frame/44100,&end))throw std::runtime_error("Freeze tail timing failed");
  take.length=std::max<int64_t>(p.length,(int64_t)std::ceil(end)-p.start);std::snprintf(take.asset,sizeof take.asset,"Freeze3/%s",strrchr(name.data(),'/')+1);j->takes.push_back(take);
 }
 j->progress.store(100);
 }catch(const std::exception&e){j->error=e.what();}catch(...){j->error="Freeze render failed";}j->done.store(true,std::memory_order_release);
}
}
extern "C" int pt_freeze_busy(void){return freeze_job?1:0;}
extern "C" int pt_freeze_status(pt_freeze_view*out){
 if(!out||!freeze_job)return 0;
 auto&j=*freeze_job;
 out->total=(unsigned)j.parts.size();out->part=std::min(out->total,std::max(1u,j.current_part.load(std::memory_order_acquire)));
 out->stage=j.resources>=2?3:j.done.load(std::memory_order_acquire)?2:1;
 out->percent=out->stage==1?std::min(90u,j.progress.load()*90/100):out->stage==2?94:98;
 return 1;
}
extern "C" const char*pt_freeze_error(void){return freeze_error.c_str();}
extern "C" void pt_freeze_cancel(void){if(freeze_job){freeze_job->cancel.store(true);for(auto&p:freeze_job->parts)if(p.pad)p.pad->cancel.store(true);}}
extern "C" int pt_freeze_begin(const uint64_t*ids,unsigned count,double bpm,const char*directory){try{
 if(!am_arrange_tick_to_seconds||!am_arrange_seconds_to_tick||!am_arrange_tempo_at)throw std::runtime_error("Freeze tempo backend unavailable");
 if(freeze_job)throw std::runtime_error("Freeze already running");
 if(!ids||!count||count>arrangement_clip_limit||!directory||directory[0]!='/'||!std::isfinite(bpm)||bpm<20||bpm>999)throw std::runtime_error("Invalid Freeze request");
 if(!pt_sequence_mutes_refresh())throw std::runtime_error("Freeze source unavailable");
 auto s=snapshot();if(s->mode==2||s->arr_mode==2)throw std::runtime_error("Project is read only");
 if(count>arrangement_clip_limit-s->song.clips.size())throw std::runtime_error("Freeze needs one free audio block per selection");
 std::unique_ptr<FreezeJob>j(new FreezeJob);j->epoch=pt_epoch();j->receipt=pt_serial();j->directory=directory;j->tempo=s->song.tempo;
 if(j->tempo.empty())j->tempo.push_back(am_arrange_tempo_point{0,bpm,AM_TEMPO_STEP});
 // Ordinary editable audio has a linear source-tick range. Refuse a tempo
 // ramp until its source timing can be represented without a MIDI link.
 for(const auto&t:j->tempo)if(t.bpm!=j->tempo[0].bpm)throw std::runtime_error("Editable Freeze currently requires constant song tempo");
 std::set<Id>rows;for(unsigned n=0;n<count;++n)for(const auto&c:s->song.clips)if(c.id==ids[n])rows.insert(c.track);
 if(rows.size()>arrangement_track_limit-s->song.tracks.size())throw std::runtime_error("Freeze needs a free audio track per source track");
 uint64_t existing=0;std::set<std::string>assets;const uint64_t cache_limit=256u*1024u*1024u/8;
 for(const auto&c:s->song.clips)if(!c.audio_asset.empty()&&assets.insert(c.audio_asset).second){if(c.audio_frames>cache_limit-existing)throw std::runtime_error("Existing Arrange audio fills PCM budget");existing+=c.audio_frames;}
 j->pcm_frames=std::min(j->pcm_frames,cache_limit-existing);
 std::set<uint64_t>seen;
 for(unsigned n=0;n<count;++n){if(!seen.insert(ids[n]).second)throw std::runtime_error("Duplicate Freeze selection");
  auto c=std::find_if(s->song.clips.begin(),s->song.clips.end(),[&](const ArrangementClip&v){return v.id==ids[n];});if(c==s->song.clips.end()||!c->audio_asset.empty())throw std::runtime_error("Select MIDI blocks to Freeze");
  for(const auto&a:s->song.clips)if(a.frozen_from==c->id)throw std::runtime_error("Block is already frozen");
  const auto binding=playback_block_binding(s->routing,c->id);
  FreezePart p;p.id=c->id;p.instrument=binding.synth;p.start=c->start;p.length=c->length;
  if(binding.synth){
  const auto*i=find_synth(*s,binding.synth);if(!i)throw std::runtime_error("Freeze instrument missing");
  // Independent rendering cannot reproduce two simultaneous parts through one nonlinear instrument/FX.
  for(const auto&other:s->song.clips)if(other.id!=c->id&&!other.muted&&other.audio_asset.empty()&&s->routing.blocks.at(other.id).synth==binding.synth&&other.start<c->start+c->length&&c->start<other.start+other.length)throw std::runtime_error("Shared synth overlaps: render together first");
  std::copy(i->sound.parameters.begin(),i->sound.parameters.end(),p.parameters);if(!i->fx_bypass)p.fx=i->fx;
  unsigned slot=0;
  if(!am_synth_track_slot||!am_synth_track_slot(binding.synth,j->epoch,&slot))throw std::runtime_error("Freeze instrument is not prepared");
  uint64_t owner=binding.synth;
  if(i->follow_input){
   if(!am_synth_instance_param_get)throw std::runtime_error("Current Synth unavailable");
   for(unsigned n=0;n<AM_SYNTH_PARAMS;++n)p.parameters[n]=(unsigned char)am_synth_instance_param_get(0,n);
   mixer_project mix;int pending=0;if(!sample_record_mix_snapshot||!sample_record_mix_snapshot(&mix,&pending)||pending)throw std::runtime_error("Wait for Mixer Synth settings");
   p.fx={};if(!mix.source[SOURCE_SYNTH].fx_bypass)p.fx=mix.source[SOURCE_SYNTH].fx;
   slot=0;owner=0;
  }
  if(am_external_offline_capture){int result=am_external_offline_capture(slot,owner,&p.external);if(!result)throw std::runtime_error("Instrument busy: retry Freeze");}
  if(p.fx.count&&fx_native_application_formats){if(!fx_native_application_formats(image,&p.native))throw std::runtime_error("Freeze FX formats unavailable");p.native.bpm=bpm;p.native.numerator=p.native.denominator=4;}
  }else{
   if(!rear_pad_freeze_submit)throw std::runtime_error("Native Sequence Resample Freeze unavailable");
   // Each selection renders in its own copied Program with only this block's notes.
   // Other overlapping Pads blocks are not part of this immutable request.
  }
  auto routing=s->routing;routing.layout.clips={*c};routing.layout.clips[0].muted=false;routing.blocks.clear();routing.blocks.emplace(c->id,binding);for(auto&t:routing.layout.tracks){t.muted=t.solo=false;}
  PreparedArrangement prepared;if(prepare_block_instruments(routing,s->library,j->epoch,prepared)!=Result::ok)throw std::runtime_error("Freeze notes unavailable");filter_sequence_mutes(s->song,s->library,prepared);
  const auto origin=freeze_seconds(*j,p.start);p.body=freeze_frame(*j,p.start+p.length,origin);uint64_t token=0;
  if(!binding.synth){
   if(prepared.notes.empty()||prepared.targets.empty())throw std::runtime_error("Pad MIDI block is empty");
   auto request=std::make_shared<PadFreezeRequest>();request->epoch=j->epoch;request->receipt=j->receipt;request->bpm=j->tempo[0].bpm;request->body=p.body;
   request->key=prepared.targets.front().program_key;
   for(const auto&t:prepared.targets)if(t.synth_track||t.program_key!=request->key)throw std::runtime_error("Pad Freeze needs one Program per block");
   int64_t end=p.start+p.length+(int64_t)std::ceil(30.*request->bpm*16.);prepared.length=std::max(prepared.length,end);
   if(!pad_freeze_make_plan||!pad_freeze_make_plan(prepared,j->tempo.data(),(unsigned)j->tempo.size(),j->receipt,p.start,end,request))throw std::runtime_error("Pad Freeze MIDI plan unavailable");
   request->total=freeze_frame(*j,end,origin);
   if(request->total==UINT64_MAX||request->total>256u*1024u*1024u/6||p.body>j->pcm_frames)throw std::runtime_error("Pad Freeze duration exceeds file/PCM budget");
   p.pad=request;j->parts.push_back(std::move(p));j->ids.push_back(c->id);continue;
  }
  for(const auto&note:prepared.notes){am_midi_event e{};if(!am_midi_event_copy(&note.native,getter(),AM_MIDI_EVENT_NOTE_ON,&e))throw std::runtime_error("Freeze MIDI unsupported");if(e.muted||!e.velocity)continue;
   if(e.slice||60+e.tune<0||60+e.tune>127)throw std::runtime_error("Freeze pitch/slice unsupported");
   const am_arrange_probability_key probability={0,note.track,note.clip,note.pattern,note.event,note.cycle,0};
   if(!am_arrange_probability_accept||!am_arrange_ratchet_part_get)throw std::runtime_error("Freeze scheduler unavailable");
   if(!am_arrange_probability_accept(&probability,e.probability))continue;
   for(unsigned repeat=0;repeat<e.repeats;++repeat){am_arrange_ratchet_part part{};
    if(!am_arrange_ratchet_part_get(note.native.time,std::max<int64_t>(1,e.duration),e.repeats,repeat,&part))throw std::runtime_error("Freeze repeat duration invalid");
    auto on=freeze_frame(*j,part.onset,origin),off=freeze_frame(*j,part.onset+std::max<int64_t>(1,part.duration),origin);if(on==UINT64_MAX||off==UINT64_MAX)throw std::runtime_error("Freeze duration limit");
    FreezeEvent a{on,++token,(unsigned)(60+e.tune),e.velocity,true},b{std::max(on+1,off),token,(unsigned)(60+e.tune),0,false};p.events.push_back(a);p.events.push_back(b);p.last=std::max(p.last,b.frame);
   }
  }
  std::stable_sort(p.events.begin(),p.events.end(),[](const FreezeEvent&a,const FreezeEvent&b){return a.frame!=b.frame?a.frame<b.frame:a.on<b.on;});j->parts.push_back(std::move(p));j->ids.push_back(c->id);
 }
 if(pt_epoch()!=j->epoch||pt_serial()!=j->receipt)throw std::runtime_error("Project changed: retry Freeze");
 am_memory_snapshot("freeze_start");
 auto*raw=j.get();j->worker=std::thread(freeze_run,raw);freeze_job=std::move(j);freeze_error.clear();return 1;
 }catch(const std::exception&e){freeze_error=e.what();return 0;}catch(...){freeze_error="Cannot prepare Freeze";return 0;}}
extern "C" int pt_freeze_poll(unsigned*percent){
 if(!freeze_job)return 0;
 auto&j=*freeze_job;if(percent)*percent=j.progress.load();
 if(j.epoch!=pt_epoch()||j.receipt!=pt_serial()){
  // Our own Store commit changes the receipt exactly once.
  if(!j.committed)j.cancel.store(true);
 }
 for(size_t n=0;n<j.parts.size();++n)if(j.parts[n].pad){auto request=j.parts[n].pad;
  if(j.cancel.load())request->cancel.store(true,std::memory_order_release);
  if(request->requested.load(std::memory_order_acquire)&&!request->released.load(std::memory_order_acquire)){
   int state=rear_pad_freeze_submit?rear_pad_freeze_submit(request):0;
   if(!state){request->error="Could not queue native Sequence Resample Freeze";request->failed.store(true);request->finished.store(true);request->released.store(true,std::memory_order_release);}
   j.progress.store((unsigned)((n*100+request->progress.load())/j.parts.size()));
  }
 }
 if(!j.done.load(std::memory_order_acquire))return 1;
 if(j.worker.joinable())j.worker.join();
 if(j.resources==0){
  if(!j.error.empty()||j.cancel.load()){freeze_error=j.error.empty()?"Freeze cancelled/project changed":j.error;freeze_job.reset();return -1;}
  if(!rear_freeze_resources_begin||!rear_freeze_resources_poll||!rear_freeze_resources_finish){freeze_error="Freeze project resource backend unavailable";freeze_job.reset();return -1;}
  std::vector<const char*>paths;std::vector<uint64_t>frames;
  for(size_t n=0;n<j.files.size();++n){paths.push_back(j.files[n].c_str());frames.push_back(j.takes[n].frames);}
  if(!rear_freeze_resources_begin(paths.data(),frames.data(),(unsigned)paths.size(),j.epoch)){freeze_error="Freeze project sample services busy/unavailable";freeze_job.reset();return -1;}
  j.resources=1;return 1;
 }
 int state=rear_freeze_resources_poll();
 if(state==2&&j.resources==1){
  bool ok=!j.cancel.load()&&j.epoch==pt_epoch()&&j.receipt==pt_serial()&&pt_arr_freeze_commit(j.ids.data(),j.takes.data(),(unsigned)j.ids.size(),j.epoch,j.receipt);
  j.committed=ok;j.keep=ok;j.resources=2;
  if(!ok)j.error=pt_error()[0]?pt_error():"Freeze cancelled/project changed";
  rear_freeze_resources_finish(ok);return 1;
 }
 if(j.cancel.load()&&j.resources==1){rear_freeze_resources_finish(0);j.resources=2;j.error="Freeze cancelled/project changed";return 1;}
 if(state==1)return 1;
 if(rear_freeze_resources_keep_files&&rear_freeze_resources_keep_files())j.keep=true;
 bool ok=j.committed&&state==3;
 if(ok)freeze_error.clear();else freeze_error=!j.error.empty()?j.error:rear_freeze_resources_error?rear_freeze_resources_error():"Freeze resource registration failed";
 freeze_job.reset();am_memory_snapshot(ok?"freeze_done":"freeze_failed");return ok?2:-1;
}

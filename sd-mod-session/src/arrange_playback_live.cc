#include "arrange_playback_live.h"
#include "arrange_playback_session.h"
#include "arrange_synth_backend.h"
#include "arrange_pad_native.h"
#include "arrange_music_owner.h"
#include "synth_tracks.h"
#include "pattern_tools.h"
#include "arrange_tempo_runtime.h"
#include "arrange_audio_asset.h"
#include "arrange_record_preroll.h"
#include "arrange_metronome_native.h"
#include "arrange_flex_position.h"
#include "record_count_in.h"
#include "sample_record.h"
extern "C" {
#include "arrange_tempo_clock.h"
}
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include <cstdio>
#include <pthread.h>
#include "resample_fault.h"
#pragma weak resample_fault_checkpoint
using namespace am_pattern;
extern "C" int am_synth_archive_loading(void) __attribute__((weak));
extern "C" unsigned song_ui_arrange_midi_status(unsigned*) __attribute__((weak));
extern "C" int song_ui_arrange_recording(void) __attribute__((weak));
extern "C" unsigned sample_record_state(void) __attribute__((weak));
extern "C" unsigned sample_record_native_state(void) __attribute__((weak));
extern "C" int sample_record_ui_arranging(void) __attribute__((weak));
extern "C" int sample_record_ui_pads_requested(void) __attribute__((weak));
namespace {
struct Runtime {
 ArrangePlaybackSession session;
 ArrangeSynthBackend synth;
 ArrangePadBackend pads;
 std::unique_ptr<ArrangePlaybackPlan> pending; // control owner only, state 4
 arrange_audio_window windows[ARRANGE_AUDIO_WINDOWS]{};
 char assets[ARRANGE_AUDIO_WINDOWS][128]{};
 unsigned wav_count=0;
 std::uint64_t audible_clips[ARRANGE_AUDIO_WINDOWS]{};
 unsigned audible_count=0;
 std::uint64_t receipt=0,content_receipt=0;
 std::int64_t song_length=0;
 std::atomic<unsigned> preparation_fault{0};
 bool audio_ready=false,audio_consumed=true;
 am_arrange_timeline_span audio_span{};
 bool uses_pads=false,pad_processed=false,program_consumed=false,preview_ready=false;
 char pad_key[128]{};
 std::int64_t start_at=0;
 am_arrange_timeline_transport preview{};
 std::atomic<unsigned> stopping{0};
 am_arrange_record_preroll preroll{};
 std::atomic<std::uint64_t> preroll_frames{0};
 bool wait_capture=false,audition=false;
 long double capture_begin=0,capture_end=0;
 bool preroll_expected=false;
 std::uint64_t preroll_next_frame=0;
 unsigned block_frames=0;
 am_arrange_timeline_span block_span{};
 // UI writes packet only after state==0, music publishes 0 after final use.
 ArrangeSynthBinding bindings[8]{};
 unsigned count=0;
 std::uint64_t epoch=0;
 am_arrange_tempo_segment segments[128]{};
 am_arrange_timeline_plan timeline{},control_timeline{};
 am_arrange_tempo_segment control_segments[128]{};
 std::atomic<unsigned> state{0}; // 0 idle, 1 requested, 2 playing, 3 draining, 4 preparing (UI only)
 bool configured=false,render_ready=false,failed=false;
 bool flex_running=false;
 am_arrange_timeline_span flex_span{};
 pthread_t owner{};
 std::uint64_t expected=0;
 bool has_expected=false;
};
// Process lifetime: never destroyed while callbacks can observe the pointer.
std::atomic<Runtime*> runtime{nullptr};
std::atomic<unsigned> observed_rate{0};
uintptr_t image=0;
std::atomic<unsigned long long> kit_sequence{0},kit_epoch{0};
std::atomic<unsigned char> kit_key[128]{};
bool read_kit(char*out,std::uint64_t epoch){
 for(unsigned n=0;n<4;++n){auto g=kit_sequence.load();if(g&1)continue;if(kit_epoch.load()!=epoch)return false;
  for(unsigned i=0;i<128;++i)out[i]=(char)kit_key[i].load();
  if(g==kit_sequence.load())return out[0]&&out[127]==0;
 }return false;
}
thread_local Runtime* audio_runtime=nullptr;
thread_local uintptr_t flex_click_key=0;
struct CountClick {const am_arrange_music_block*block;unsigned per_bar;};
void count_click(void*user,unsigned offset,unsigned accent){
 const auto&c=*static_cast<CountClick*>(user);if(!image||!c.block->engine)return;
 void*m=nullptr;std::memcpy(&m,(char*)c.block->engine+0x748,sizeof m);if(!m)return;
 am_arrange_metronome_count_click(image,m,offset,accent,c.per_bar);
}
bool resolve_binding(void*,std::uint64_t epoch,std::uint64_t id,ArrangeSynthBinding&b){am_track_synth_route route{};if(!am_synth_track_identity(epoch,id,&route))return false;b.id=id;b.revision=route.serial;b.slot=route.slot;b.transpose=0;return true;}
bool validate(void*,std::uint64_t epoch,const ArrangeSynthBinding&b){
 am_track_synth_route r{};
 return am_synth_track_identity(epoch,b.id,&r)&&r.serial==b.revision&&r.slot==b.slot;
}
void clicks(Runtime&r,const am_arrange_music_block&b,const am_arrange_timeline_span&s){
 if(!image||!b.engine)return;
 void*m=nullptr;std::memcpy(&m,(char*)b.engine+0x748,sizeof m);if(!m)return;
 std::int64_t interval=0;std::memcpy(&interval,(char*)m+0x330,8);
 if(interval<80||interval>3840)return;
 long double from=0,to=0;
 if(!am_arrange_prepared_seconds(&r.timeline.tempo,r.timeline.from,&from)||
    !am_arrange_prepared_seconds(&r.timeline.tempo,r.timeline.to,&to))return;
 const auto length=to-from;
 if(!(length>0))return;
 // At most a few clicks per normal buffer; include a boundary in only one span.
 for(std::uint64_t lap=s.lap;lap<=s.next_lap;++lap){
  const long double first=lap==s.lap?s.tick:r.timeline.from;
  std::int64_t tick=(std::int64_t)std::ceil(first/interval-1e-10L)*interval;
  if(tick<r.timeline.from)tick=((r.timeline.from+interval-1)/interval)*interval;
  for(;tick<r.timeline.to;tick+=interval){
   long double sec=0;if(!am_arrange_prepared_seconds(&r.timeline.tempo,tick,&sec))return;
   const long double elapsed=lap*length+sec-from;
   const auto offset=std::ceil((elapsed-s.elapsed)*b.rate-1e-7L);
   if(offset>=s.frames)break;
   if(offset<0)continue;
   unsigned recording=am_arrange_metronome_record_gate(
       song_ui_arrange_midi_status?song_ui_arrange_midi_status(nullptr):0,
       song_ui_arrange_recording&&song_ui_arrange_recording());
   am_arrange_metronome_click(image,m,(unsigned)offset,tick,4,960,recording);
  }
  if(lap==UINT64_MAX)break;
 }
}
}
extern "C" void am_arrange_playback_bind(uintptr_t base){image=base;}
extern "C" int am_arrange_playback_owns_clock(void){auto*r=runtime.load(std::memory_order_acquire);return r&&r->state.load(std::memory_order_acquire);}
extern "C" void am_arrange_playback_invalid(void){flex_click_key=0;auto*r=audio_runtime;if(r&&r->configured){r->render_ready=false;r->failed=true;}}
struct AudioPreview {pt_arr_clip clip;pt_audio_edit edit;int64_t offset,length;};
static int playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar,bool capture,const AudioPreview*preview=nullptr){
 try{
  if(resample_fault_checkpoint)resample_fault_checkpoint(130);
  if(observed_rate.load(std::memory_order_acquire)!=44100)return 0;
  struct pt_arrangement a;if(!pt_arr_info(&a))return -1;

  std::unique_ptr<ArrangePlaybackPlan> p;
  if(preview){
   if(from<0||preview->offset<0||preview->length<=0||preview->edit.span<=0||preview->offset>=preview->edit.span||preview->length>preview->edit.span-preview->offset||!preview->edit.end||preview->edit.first>=preview->edit.end||preview->edit.end>preview->clip.audio_frames||preview->length>INT64_MAX-from)return -1;
   to=from+preview->length;at=from;a.length=std::max(a.length,to);
   am_arrange_tempo_point tempo[128];unsigned count=0;if(!pt_arr_tempo_points(tempo,128,&count))return -1;if(!count){tempo[0]={0,bpm,AM_TEMPO_STEP};count=1;}
   PreparedArrangement empty;empty.project_epoch=pt_epoch();empty.arrangement_revision=a.revision;empty.library_revision=1;empty.length=a.length;
   if(!prepare_arrange_playback(empty,tempo,count,pt_serial(),from,to,at,44100,loop,p))return -1;
  }else if(!prepare_current_arrange_playback(from,to,at,44100,loop,bpm,p))return -1;
  if(resample_fault_checkpoint)resample_fault_checkpoint(131);
  // An empty Pads loop still needs the Program-owned dispatcher for its first committed lap.
  bool pads=!preview&&loop&&sample_record_ui_pads_requested&&sample_record_ui_pads_requested();for(const auto&t:p->events().targets)pads|=!t.synth_track;
  if(pads&&am_synth_archive_loading&&am_synth_archive_loading())return -1;
  char key[128]={};if(pads&&!read_kit(key,p->timeline().epoch))return 0;
  for(const auto&t:p->events().targets)if(!t.synth_track&&t.program_key!=key)return 0;
  auto*r=runtime.load(std::memory_order_acquire);
  if(!r){r=new Runtime;am_arrange_pad_observer_bind(&r->pads);runtime.store(r,std::memory_order_release);}
  if(r->state.load(std::memory_order_acquire)||!r->session.quiescent())return -1;
  unsigned n=0;
  for(const auto&t:p->events().targets){
   if(!t.synth_track)continue;
   unsigned j=0;while(j<n&&r->bindings[j].id!=t.synth_track)++j;if(j<n)continue;
   am_track_synth_route route{};
   if(n==8||!am_synth_track_identity(p->timeline().epoch,t.synth_track,&route))return -1;
   auto&v=r->bindings[n++];v.id=t.synth_track;v.revision=route.serial;v.slot=route.slot;v.transpose=0;
  }
  ArrangeSynthBackend preflight;
  if(resample_fault_checkpoint)resample_fault_checkpoint(132);
  if(!preflight.configure(p->timeline().epoch,r->bindings,n,validate,nullptr,
       image?reinterpret_cast<am_midi_choice_get>(image+0x27e4230):nullptr)||!preflight.supports(p->events(),true))return -1;
  if(pt_serial()!=p->receipt()||pt_epoch()!=p->timeline().epoch)return -1;
  long double initial_bpm=0;
  if(!am_arrange_prepared_bpm(&p->timeline().tempo,p->start(),&initial_bpm)||
     !am_arrange_record_preroll_begin(&r->preroll,beats,ticks,per_bar,(double)initial_bpm,44100))return -1;
  r->preroll_expected=false;r->preroll_frames.store(0);
  r->uses_pads=pads;std::memcpy(r->pad_key,key,128);r->start_at=p->start();r->stopping.store(0,std::memory_order_release);
  r->count=n;r->epoch=p->timeline().epoch;r->timeline=p->timeline();
  std::copy(p->timeline().tempo.segments,p->timeline().tempo.segments+p->timeline().tempo.count,r->segments);
  r->timeline.tempo.segments=r->segments;
  r->control_timeline=r->timeline;std::copy(r->segments,r->segments+r->timeline.tempo.count,r->control_segments);r->control_timeline.tempo.segments=r->control_segments;
  r->wait_capture=capture;r->audition=preview!=nullptr;
  if(!am_arrange_prepared_seconds(&r->timeline.tempo,r->timeline.from,&r->capture_begin)||!am_arrange_prepared_seconds(&r->timeline.tempo,r->timeline.to,&r->capture_end))return -1;
  am_arrange_tempo_point tempo[128];unsigned count=0;
  if(!pt_arr_tempo_points(tempo,128,&count))return -1;
  if(!count){tempo[0]={0,bpm,AM_TEMPO_STEP};count=1;}
  if(!am_arrange_tempo_publish(tempo,count,0))return -1;
  r->receipt=p->receipt();r->content_receipt=r->receipt;r->song_length=a.length;r->preparation_fault.store(0);
  r->wav_count=0;r->audio_ready=false;r->audio_consumed=true;
  std::uint64_t audio_receipt=0;
  int wavs;
  if(preview){
   int total=pt_arr_audio_windows_all(0,0,r->windows,ARRANGE_AUDIO_WINDOWS,&audio_receipt);if(total<0)return -1;
   arrange_audio_window selected{};bool found=false;for(int i=0;i<total;++i)if(r->windows[i].clip==preview->clip.id){selected=r->windows[i];found=true;break;}if(!found)return -1;
   auto&w=r->windows[0];w=selected;w.first=preview->edit.first;w.end=preview->edit.end;w.start=from;w.length=preview->length;w.edit=preview->edit;w.canonical_start=from-preview->offset;w.view_offset=preview->offset;wavs=1;
  }
  else wavs=pt_arr_audio_windows_all(0,0,r->windows,ARRANGE_AUDIO_WINDOWS,&audio_receipt);
  if(wavs<0||audio_receipt!=r->receipt)return -1;
  r->wav_count=(unsigned)wavs;
  if(preview){r->audible_count=1;r->audible_clips[0]=preview->clip.id;}
  else if(!pt_arr_playback_gates(r->epoch,r->audible_clips,&r->audible_count))return -1;
  for(unsigned i=0;i<r->wav_count;++i)if(!pt_arr_clip_asset(r->windows[i].clip,r->assets[i],128))return -1;
  pt_arr_mix_sync();
  if(r->wav_count){
   int ready=arrange_audio_player_prepare(r->windows,r->assets,r->wav_count,AM_ARRANGE_AUDIO_DIRECTORY,r->epoch,r->receipt,r->song_length,0);
   if(ready<0)return -1;
   if(!ready){r->pending=std::move(p);r->state.store(4,std::memory_order_release);return 1;}
   if(!arrange_audio_player_commit(r->epoch,r->receipt))return -1;
  }
  if(resample_fault_checkpoint)resample_fault_checkpoint(133);
  if(pt_serial()!=r->receipt||pt_epoch()!=r->epoch||!r->session.start(p,512,4096,4096))return -1;
  if(resample_fault_checkpoint)resample_fault_checkpoint(134);
  std::fprintf(stderr,"ARRANGE_PLAY sources pads=%u synth=%u epoch=%llu from=%lld to=%lld at=%lld loop=%u; Program-owned dispatch, no Seq128\n",pads?1u:0u,n,(unsigned long long)r->epoch,(long long)from,(long long)to,(long long)at,loop);
  r->state.store(1,std::memory_order_release);return 1;
 }catch(...){return -1;}
}
extern "C" int am_arrange_playback_refresh(void){
 // UI owner; publish only note content. Routing, tempo, native leases and WAV bindings stay immutable.
 try{
  auto*r=runtime.load(std::memory_order_acquire);if(!r||r->state.load()!=2||r->stopping.load())return -3;
  PlaybackSessionSnapshot snap;if(!r->session.read(snap)||snap.receipt!=r->content_receipt)return -3;
  std::unique_ptr<ArrangePlaybackPlan> next;
  long double bpm=0;if(!am_arrange_prepared_bpm(&r->control_timeline.tempo,r->control_timeline.from,&bpm)||
   !prepare_current_arrange_playback(r->control_timeline.from,r->control_timeline.to,r->start_at,44100,r->control_timeline.looping,(double)bpm,next))return -1;
  if(next->timeline().from!=r->control_timeline.from||next->timeline().to!=r->control_timeline.to)return -1;
  for(const auto&t:next->events().targets)if(!t.synth_track&&(!r->uses_pads||t.program_key!=r->pad_key))return -1;
  ArrangeSynthBinding candidate[8]{};unsigned bindings=0;
  for(const auto&t:next->events().targets)if(t.synth_track){unsigned n=0;for(;n<bindings&&candidate[n].id!=t.synth_track;++n){}if(n==bindings){if(bindings==8||!resolve_binding(nullptr,r->epoch,t.synth_track,candidate[bindings]))return -1;++bindings;}}
  ArrangeSynthBackend preflight;
  if(!preflight.configure(r->epoch,candidate,bindings,validate,nullptr,image?reinterpret_cast<am_midi_choice_get>(image+0x27e4230):nullptr)||!preflight.supports(next->events(),true))return -1;
  arrange_audio_window windows[ARRANGE_AUDIO_WINDOWS]{};uint64_t receipt=0;
  int count=pt_arr_audio_windows_all(0,0,windows,ARRANGE_AUDIO_WINDOWS,&receipt);
  if(count!=(int)r->wav_count||receipt!=next->receipt()||std::memcmp(windows,r->windows,r->wav_count*sizeof windows[0]))return -1;
  auto revision=next->receipt();if(pt_serial()!=revision||pt_epoch()!=r->epoch)return -3;
  am_arrange_tempo_segment segments[128];auto timeline=next->timeline();std::copy(timeline.tempo.segments,timeline.tempo.segments+timeline.tempo.count,segments);
  am_arrange_tempo_point points[128];unsigned points_count=0;if(!pt_arr_tempo_points(points,128,&points_count))return -1;
  if(!r->session.replace(next))return -3;
  r->control_timeline=timeline;std::copy(segments,segments+timeline.tempo.count,r->control_segments);r->control_timeline.tempo.segments=r->control_segments;
  if(points_count&&!am_arrange_tempo_publish(points,points_count,0))return -1;
  r->content_receipt=revision;return 1;
 }catch(...){return -1;}
}
extern "C" int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm){return playback_start(from,to,at,loop,bpm,0,960,4,false);}
extern "C" int am_arrange_playback_audio_preview(uint64_t id,const pt_audio_edit*edit,int64_t offset,int64_t length,unsigned loop,double bpm){
 if(!edit||!std::isfinite(bpm)||bpm<20||bpm>999)return -1;
 AudioPreview preview{};if(!pt_arr_clip_by_id(id,&preview.clip)||!preview.clip.audio)return -1;
 char name[128];if(!pt_arr_clip_asset(id,name,sizeof name)||arrange_audio_asset_missing(AM_ARRANGE_AUDIO_DIRECTORY,name))return -1;
 preview.edit=*edit;preview.offset=offset;preview.length=length;
 return playback_start(preview.clip.start,0,preview.clip.start,loop,bpm,0,960,4,false,&preview);
}
extern "C" int am_arrange_playback_record_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar){return playback_start(from,to,at,loop,bpm,beats,ticks,per_bar,false);}
extern "C" int am_arrange_playback_capture_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar){return playback_start(from,to,at,loop,bpm,beats,ticks,per_bar,true);}
extern "C" uint64_t am_arrange_playback_count_in_frames(void){auto*r=runtime.load(std::memory_order_acquire);return r?r->preroll_frames.load(std::memory_order_acquire):0;}
extern "C" void am_arrange_playback_stop(void){auto*r=runtime.load(std::memory_order_acquire);if(r&&r->state.load(std::memory_order_acquire)==4){r->pending.reset();r->state.store(0,std::memory_order_release);return;}if(r&&r->state.load(std::memory_order_acquire)){r->stopping.store(1,std::memory_order_release);r->session.stop();/* Session stop request is the cross-thread command. */}}
extern "C" void am_arrange_playback_collect(void){
 auto*r=runtime.load(std::memory_order_acquire);if(!r)return;
 r->session.collect();
 if(r->state.load(std::memory_order_acquire)!=4)return;
 int ready=-1;
 if(pt_epoch()==r->epoch&&pt_serial()==r->receipt&&!(am_synth_archive_loading&&am_synth_archive_loading()))
  ready=arrange_audio_player_prepare(r->windows,r->assets,r->wav_count,AM_ARRANGE_AUDIO_DIRECTORY,r->epoch,r->receipt,r->song_length,0);
 if(!ready)return;
 if(ready>0&&arrange_audio_player_commit(r->epoch,r->receipt)&&pt_epoch()==r->epoch&&pt_serial()==r->receipt&&r->session.start(r->pending,512,4096,4096)){
  std::fprintf(stderr,"ARRANGE_PLAY WAV ready count=%u; immutable tempo, no Seq128\n",r->wav_count);
  r->state.store(1,std::memory_order_release);
 }else{r->pending.reset();r->preparation_fault.store(1);r->state.store(0,std::memory_order_release);}
}
extern "C" unsigned am_arrange_playback_fault(void){auto*r=runtime.load(std::memory_order_acquire);PlaybackSessionSnapshot s;return r?(r->preparation_fault.load()||(r->session.read(s)&&s.fault)):0;}
extern "C" unsigned am_arrange_playback_state(void){auto*r=runtime.load(std::memory_order_acquire);return r?r->state.load(std::memory_order_acquire):0;}
extern "C" int64_t am_arrange_playback_clock_lap(uint64_t*serial,unsigned*running,uint64_t*lap){
 if(serial)*serial=0;
 if(running)*running=0;
 if(lap)*lap=0;
 auto*r=runtime.load(std::memory_order_acquire);PlaybackSessionSnapshot s;
 if(!r||r->state.load(std::memory_order_acquire)==1||r->state.load(std::memory_order_acquire)==4||!r->session.read(s)||!s.accepted)return -1;
 if(serial)*serial=s.frame;
 if(running)*running=s.state==1;
 if(lap)*lap=s.lap;
 return (int64_t)s.tick;
}
extern "C" int64_t am_arrange_playback_automation_clock(uint64_t *epoch,uint64_t *lap){
 auto*r=runtime.load(std::memory_order_acquire);
 if(!r||r->state.load(std::memory_order_acquire)!=2||r->audition||
    r->stopping.load(std::memory_order_acquire)||r->epoch!=pt_epoch())return -1;
 unsigned running=0;
 const auto tick=am_arrange_playback_clock_lap(nullptr,&running,lap);
 if(!running)return -1;
 *epoch=r->epoch;
 return tick;
}
extern "C" int64_t am_arrange_playback_clock(uint64_t*serial,unsigned*running){return am_arrange_playback_clock_lap(serial,running,nullptr);}
namespace {
bool combined_on(void*p,const InstrumentTarget&t,const IndependentEvent&e,std::uint64_t id,unsigned offset,SamplerVoiceCollector c,void*user){auto&r=*static_cast<Runtime*>(p);return t.synth_track?r.synth.backend().on(&r.synth,t,e,id,offset,c,user):r.pads.backend().on(&r.pads,t,e,id,offset,c,user);}
SamplerOffResult combined_off(void*p,const SamplerVoiceToken&t,unsigned offset){auto&r=*static_cast<Runtime*>(p);return t.owner==reinterpret_cast<std::uintptr_t>(&r.synth)?r.synth.backend().off(&r.synth,t,offset):r.pads.backend().off(&r.pads,t,offset);}
SamplerOffResult combined_kill(void*p,const SamplerVoiceToken&t,unsigned offset){auto&r=*static_cast<Runtime*>(p);return t.owner==reinterpret_cast<std::uintptr_t>(&r.synth)?r.synth.backend().kill(&r.synth,t,offset):r.pads.backend().kill(&r.pads,t,offset);}
bool combined_reconcile(void*p,ArrangeSamplerAdapter&a){auto&r=*static_cast<Runtime*>(p);return r.synth.backend().reconcile(&r.synth,a)&&r.pads.backend().reconcile(&r.pads,a);}
bool combined_drained(void*p){auto&r=*static_cast<Runtime*>(p);return r.synth.backend().drained(&r.synth)&&r.pads.backend().drained(&r.pads);}
bool combined_audible(void*p,std::uint64_t clip){auto&r=*static_cast<Runtime*>(p);return std::find(r.audible_clips,r.audible_clips+r.audible_count,clip)!=r.audible_clips+r.audible_count;}
SamplerMultiBackend combined(){SamplerMultiBackend b;b.on=combined_on;b.off=combined_off;b.kill=combined_kill;b.reconcile=combined_reconcile;b.drained=combined_drained;b.audible=combined_audible;return b;}
bool process(Runtime&r,unsigned frames,am_arrange_timeline_span&span){
 if(r.failed){r.synth.cancel();r.session.process(r.epoch,44100,0,true,combined(),&r,span);}
 bool active=r.session.process(r.epoch,44100,frames,true,combined(),&r,span);
 r.render_ready=r.configured;
 r.audio_ready=active&&span.frames&&!r.failed&&!r.stopping.load(std::memory_order_acquire);
 if(r.audio_ready)r.audio_span=span;
 if(r.session.quiescent()&&!(r.wav_count&&r.audio_ready)){
  r.render_ready=false;r.configured=false;r.has_expected=false;r.preview_ready=false;
  r.state.store(0,std::memory_order_release);
 }else r.state.store(active&&!span.ended?2:3,std::memory_order_release);
 return active;
}
}
extern "C" void am_arrange_music_owner_before(const am_arrange_music_block*b){
 flex_click_key=0;
 audio_runtime=nullptr;
 observed_rate.store(b->rate,std::memory_order_release);
 auto*r=runtime.load(std::memory_order_acquire);if(!r||!r->state.load(std::memory_order_acquire)||r->state.load(std::memory_order_acquire)==4)return;
 r->flex_running=false;r->flex_span={};r->flex_span.frames=b->frames;r->flex_span.epoch=r->epoch;
 if(r->wait_capture&&!r->configured&&!r->stopping.load(std::memory_order_acquire)){
  unsigned state=sample_record_native_state?sample_record_native_state():sample_record_state?sample_record_state():(unsigned)SAMPLE_RECORD_ERROR;
  if(state==SAMPLE_RECORD_PREPARING){audio_runtime=nullptr;return;}
  if(state!=SAMPLE_RECORD_WAITING&&state!=SAMPLE_RECORD_RUNNING){r->preparation_fault.store(1);r->stopping.store(1);r->session.stop();}
 }
 if(r->preroll.elapsed<r->preroll.end&&!r->configured){
  if(b->rate!=44100||!b->frames||b->frames>8192||pt_epoch()!=r->epoch||pt_serial()!=r->receipt||
     (r->preroll_expected&&r->preroll_next_frame!=b->frame)||r->stopping.load(std::memory_order_acquire)){
   if(!r->stopping.load(std::memory_order_acquire))r->preparation_fault.store(1);
   r->preroll.elapsed=r->preroll.end;r->stopping.store(1);r->session.stop();
  }else{
   r->preroll_expected=true;r->preroll_next_frame=b->frame+b->frames;
   CountClick c{b,r->preroll.per_bar};
   /* Native click positions express beat/accent; duration is driven only by PCM. */
   am_arrange_record_preroll_process(&r->preroll,b->frames,count_click,&c);
   r->preroll_frames.store(r->preroll.elapsed,std::memory_order_release);
   if(record_count_in_audio_progress)record_count_in_audio_progress(RCI_ARRANGE,am_arrange_record_preroll_left(&r->preroll));
   audio_runtime=nullptr;am_arrange_tempo_position(-1);return;
  }
 }
 audio_runtime=r;r->render_ready=false;
 if(image&&!r->audition)flex_click_key=am_flex_click_key(b->engine,b->clock);
 // One coherent gate set for notes, release tails and WAV in this PCM block.
 // A busy publisher retains the previous set for at most another callback.
 if(!r->audition)pt_arr_playback_gates(r->epoch,r->audible_clips,&r->audible_count);
 if(!r->configured&&r->preroll_expected&&r->preroll_next_frame!=b->frame){r->preparation_fault.store(1);r->stopping.store(1);r->session.stop();}
 if(!r->configured){
  r->failed=false;r->has_expected=false;r->owner=pthread_self();r->preview_ready=false;
  auto get=image?reinterpret_cast<am_midi_choice_get>(image+0x27e4230):nullptr;
  r->configured=r->synth.configure(r->epoch,r->bindings,r->count,validate,nullptr,get)&&r->pads.configure(r->epoch,r->pad_key,get);
  if(r->uses_pads)r->preview_ready=am_arrange_timeline_start(&r->preview,&r->timeline,r->start_at);
  r->synth.resolver(resolve_binding,nullptr);
  r->pad_processed=true;
  if(!r->configured||(r->uses_pads&&!r->preview_ready))r->failed=true;
 }
 if(r->configured&&r->session.prepare_tempo(r->epoch,44100,b->frames)){
  const auto*timeline=r->session.audio_timeline();
  if(!timeline||(r->preview_ready&&!am_arrange_timeline_retime(&r->preview,timeline)))r->failed=true;
  else{r->timeline=*timeline;std::copy(timeline->tempo.segments,timeline->tempo.segments+timeline->tempo.count,r->segments);r->timeline.tempo.segments=r->segments;am_arrange_prepared_seconds(&r->timeline.tempo,r->timeline.from,&r->capture_begin);am_arrange_prepared_seconds(&r->timeline.tempo,r->timeline.to,&r->capture_end);}
 }
 if((r->wav_count&&!r->audio_consumed)||((r->uses_pads||r->wav_count)&&am_synth_archive_loading&&am_synth_archive_loading())||(r->has_expected&&r->expected!=b->frame)||b->rate!=44100||pt_epoch()!=r->epoch||!r->synth.healthy()||!r->pads.healthy()||(r->uses_pads&&!r->pad_processed))r->failed=true;
 r->audio_ready=false;r->audio_consumed=false;
 r->expected=b->frame+b->frames;r->has_expected=true;r->block_frames=b->frames;r->pad_processed=false;r->program_consumed=false;
 r->synth.begin(r->epoch,b->frames,44100);
 am_arrange_timeline_span span{};bool active=false;
 if(!r->uses_pads)active=process(*r,b->frames,span);
 else {
  if(r->failed||r->stopping.load(std::memory_order_acquire)||r->state.load(std::memory_order_acquire)==3){
   // No native pointers outside the real Program callback. This service can
   // reconcile retired value tokens while Load removes the old Program.
   process(*r,b->frames,span);r->pad_processed=true;
  }else if(r->preview_ready){active=am_arrange_timeline_advance(&r->preview,r->epoch,44100,b->frames,&span);}
  r->block_span=span;
 }
 am_arrange_tempo_clock_project(pt_epoch());
 r->flex_span=span;r->flex_running=active&&!r->failed&&!r->stopping.load(std::memory_order_acquire);
 if(active){am_arrange_tempo_position((int64_t)span.tick);if(!r->audition)clicks(*r,*b,span);}
 else am_arrange_tempo_position(-1);
 am_arrange_tempo_clock_tick(image,b->clock,active);
}
extern "C" void am_arrange_playback_program(std::uintptr_t base,void*program,unsigned frames){
 ArrangePadNativeView native;native.image=base;native.program=program;native.frames=frames;ArrangePadView view;
 if(!arrange_pad_native_view(native,view))return;
 // A coherent value-only observation for UI preflight; never publish p.
 kit_sequence.fetch_add(1);unsigned end=0;
 for(unsigned i=0;i<128;++i){unsigned char c=end?0:(unsigned char)view.key[i];end|=!c;kit_key[i].store(c);}
 kit_epoch.store(pt_epoch());kit_sequence.fetch_add(1);
 auto*r=audio_runtime;
 if(!r||!r->configured||!r->uses_pads||!r->state.load(std::memory_order_acquire))return;
 if(r->program_consumed)return;
 if(frames!=r->block_frames){r->failed=true;return;}
 if(std::strcmp(view.key,r->pad_key))r->failed=true;
 if(!r->pads.enter(view)){r->failed=true;return;}
 am_arrange_timeline_span span{};
 bool active=process(*r,frames,span);
 r->pad_processed=true;r->program_consumed=true;
 // Detect unexpected callback order rather than shifting a whole party.
 if(active&&(span.frame!=r->block_span.frame||span.tick!=r->block_span.tick))r->failed=true;
 r->pads.leave();
}
extern "C" int am_arrange_synth_render(unsigned slot,float*l,float*right,unsigned frames){
 auto*r=audio_runtime;
 if(!r||!r->configured)return 0;
 if(!r->synth.bound(slot))return 0;
 am_synth_instance_arrange_gate(slot,[](void*p,uint64_t clip)->int{return combined_audible(p,clip);},r);
 if(!r->render_ready||!r->synth.render(slot,l,right,frames)){
  std::memset(l,0,frames*sizeof(float));std::memset(right,0,frames*sizeof(float));r->failed=true;
 }
 return 1;
}
extern "C" uintptr_t am_arrange_take_click_key(unsigned frames){
 const uintptr_t key=flex_click_key;flex_click_key=0;
 return audio_runtime&&audio_runtime->flex_span.frames==frames?key:0;
}
extern "C" int am_arrange_playback_flex_position(unsigned offset,void*out,unsigned*available){
 auto*r=audio_runtime;
 if(!r||r->audition||r->epoch!=pt_epoch()||!out||!available||offset>=r->flex_span.frames)return 0;
 if(r->flex_running)return am_arrange_flex_position(&r->timeline,&r->flex_span,offset,out,available);
 // Count-in and draining voices are owned, but must never advance Flex's
 // musical phase using the unrelated native Seq transport.
 std::memset(out,0,88);double bpm=120.;long double initial=0;
 if(am_arrange_prepared_bpm(&r->timeline.tempo,r->start_at,&initial))bpm=(double)initial;
 std::memcpy(out,&bpm,8);int four=4;std::memcpy((char*)out+8,&four,4);std::memcpy((char*)out+12,&four,4);
 *available=r->flex_span.frames-offset;return 1;
}

extern "C" int am_arrange_playback_clip_audible(uint64_t clip){return !audio_runtime||combined_audible(audio_runtime,clip);}
#pragma weak pt_arr_auto_mix
extern "C" int am_arrange_playback_automation_position(uint64_t *epoch,long double *tick) {
 auto *r=audio_runtime;
 if(!r||!r->audio_ready||r->audition||r->failed||r->stopping.load(std::memory_order_acquire))return 0;
 *epoch=r->epoch;*tick=r->audio_span.tick;return 1;
}
extern "C" int am_arrange_playback_mix_automation(am_auto_mix out[AM_AUTO_TRACKS]) {
 uint64_t epoch;long double tick;
 return pt_arr_auto_mix&&am_arrange_playback_automation_position(&epoch,&tick)&&
        pt_arr_auto_mix(epoch,tick,out);
}
extern "C" int am_arrange_playback_automation_stamp(uint64_t*epoch,int64_t*tick,uint64_t*lap){
 long double at=0;if(!am_arrange_playback_automation_position(epoch,&at))return 0;
 *tick=(int64_t)at;*lap=audio_runtime->audio_span.lap;return 1;
}
extern "C" int am_arrange_playback_audio(unsigned frames,unsigned rate,arrange_audio_emit emit,void*user){
 auto*r=runtime.load(std::memory_order_acquire);
 if(!r)return 0;
 // A final short span may already have retired the note executor. Preserve
 // its WAV tail for this one buffer even if state became idle.
 if(!r->state.load(std::memory_order_acquire)&&!(audio_runtime==r&&r->audio_ready&&!r->audio_consumed))return 0;
 if(r->state.load(std::memory_order_acquire)==4)return 1;
 if(audio_runtime!=r||!pthread_equal(r->owner,pthread_self()))return 1;
 if(r->audio_consumed)return 1;
 r->audio_consumed=true;
 if(!r->wav_count||!r->audio_ready||r->failed||r->stopping.load(std::memory_order_acquire))return 1;
 if(frames!=r->block_frames||rate!=44100||pt_epoch()!=r->epoch){r->failed=true;return -1;}
 int result=arrange_audio_player_render_timeline(&r->timeline,&r->audio_span,r->receipt,frames,emit,user);
 if(result!=1){r->failed=true;return -1;}
 return 1;
}
extern "C" int am_arrange_playback_capture_clock(unsigned frames,unsigned rate,am_arrange_capture_span*out){
 if(!out)return -1;
 *out={};out->rate=rate;
 auto*r=runtime.load(std::memory_order_acquire);
 if(!r||(!r->state.load(std::memory_order_acquire)&&!(audio_runtime==r&&r->audio_ready)))return 0;
 if(audio_runtime!=r||!r->configured||!r->audio_ready)return 1; // waiting for preparation/count-in/drain
 if(!pthread_equal(r->owner,pthread_self())||frames!=r->block_frames||rate!=44100||pt_epoch()!=r->epoch||r->failed){out->fault=1;return -1;}
 if(r->stopping.load(std::memory_order_acquire))return 1;
 const auto&s=r->audio_span;
 out->epoch=s.epoch;out->frame=s.frame;out->frames=s.frames;out->looping=r->timeline.looping;out->ended=s.ended;
 out->from=r->timeline.from;out->to=r->timeline.to;out->origin=s.elapsed-(long double)s.frame/rate;
 out->begin_seconds=r->capture_begin;out->end_seconds=r->capture_end;out->tempo=r->timeline.tempo;return 1;
}

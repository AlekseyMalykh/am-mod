#include "src/arrange_playback_live.h"
#include "src/arrange_music_owner.h"
#include "src/pattern_tools.h"
#include "src/synth_tracks.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <new>
static thread_local bool realtime=false;
void*operator new(std::size_t n){assert(!realtime);if(void*p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{assert(!realtime);std::free(p);}
void operator delete(void*p,std::size_t)noexcept{assert(!realtime);std::free(p);}
extern "C" {
void check_synth_trace_begin(uint64_t);
void check_synth_trace_reset(void);
unsigned check_synth_ons(void),check_synth_offs(void);
uint64_t check_synth_on_frame(unsigned);
}
static double energy;
static int emit(void*,unsigned,const float*l,const float*r,unsigned n){for(unsigned i=0;i<n;++i){assert(std::isfinite(l[i])&&std::isfinite(r[i]));energy+=std::fabs(l[i])+std::fabs(r[i]);}return 1;}
static uint64_t frame;
static void block(unsigned frames=128,unsigned rate=44100){
 am_arrange_music_block b{};b.frames=frames;b.rate=rate;b.frame=frame;
 check_synth_trace_begin(frame);realtime=true;
 am_arrange_music_owner_before(&b);
 assert(am_synth_tracks_render(frames,emit,nullptr));realtime=false;
 frame+=frames;
}
static void drain(){am_arrange_playback_stop();for(unsigned i=0;i<16&&am_arrange_playback_state();++i){block();}
 assert(!am_arrange_playback_state());am_arrange_playback_collect();}
static step_event note(int64_t at){step_event e{};e.type=3;e.time=at;float v=.7f;int64_t gate=240;std::memcpy(e.data,&v,4);std::memcpy(e.data+24,&gate,8);e.data[34]=100;return e;}
static void setup(){
 pt_reset();pt_expect_epoch(0);int map[128];for(int i=0;i<128;++i)map[i]=i;
 uint64_t clip=0;step_event notes[]={note(0),note(960),note(1440)};
 assert(pt_arr_add_sequence_copy_tempo(0,0,0,notes,3,1920,"program",map,120,&clip));
 pt_track_instrument synth{};synth.synth=1;
 for(unsigned p=0;p<36;++p)synth.parameters[p]=am_synth_instance_param_get(0,p);
 assert(pt_arr_set_clip_instrument(clip,&synth,pt_epoch(),pt_serial()));
 pt_track_synth instruments[8];int count=pt_arr_synths(instruments,8);assert(count==1);
 am_track_synth v{};v.id=instruments[0].id;v.carrier=127;std::memcpy(v.parameters,instruments[0].parameters,36);
 assert(am_synth_tracks_publish("program",pt_epoch(),1,&v,1));
 assert(pt_arr_length(1920));
 am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};
 assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));
 block();check_synth_trace_reset();frame=0;energy=0;
}
int main(){
 pt_init(0x100000);setup();
 // Muting must cut even a release envelope already retired by logical Off.
 {pt_arr_track track{};assert(pt_arr_track_at(0,&track));
  assert(am_arrange_playback_start(0,0,0,1,120)==1);
  while(!check_synth_offs()){block();}energy=0;block();assert(energy>0);
  assert(pt_arr_track_state(track.id,1,0));energy=0;block();assert(energy==0&&!am_arrange_playback_fault());drain();
 }
 {setup();pt_arr_clip clip{};assert(pt_arr_clip_at(0,&clip));uint64_t row=0,copy=0;
  assert(pt_arr_add_track("Shared Synth",&row)&&pt_arr_copy(clip.id,row,0,&copy));
  assert(am_arrange_playback_start(0,0,0,1,120)==1);block();
  assert(pt_arr_clips_mute(&clip.id,1,1));energy=0;block();assert(energy>0);
  assert(pt_arr_clips_mute(&copy,1,1));energy=0;block();assert(energy==0);
  pt_track_synth instrument[8]{};assert(pt_arr_synths(instrument,8)==1);am_track_synth_route route{};
  assert(am_synth_track_identity(pt_epoch(),instrument[0].id,&route));am_synth_handle manual{};
  assert(am_synth_instance_owned_on(route.slot,65,100,&manual));energy=0;block();assert(energy>0);
  assert(am_synth_instance_owned_off(route.slot,manual));drain();
 }
 // Live gate changes must not restart the frame clock or replay a held note.
 for(unsigned mode=0;mode<4;++mode){
  setup();pt_arr_track track{};pt_arr_clip clip{};assert(pt_arr_track_at(0,&track)&&pt_arr_clip_at(0,&clip));
  uint64_t other=0;assert(pt_arr_add_track("Solo",&other));
  auto mute=[&](bool on){return mode==0?pt_arr_track_state(track.id,on,0):mode==1?pt_arr_clips_mute(&clip.id,1,on):mode==2?pt_arr_track_state(other,0,on):pt_arr_track_state(track.id,on,on);};
  assert(am_arrange_playback_start(0,0,0,1,120)==1);block();assert(check_synth_ons()==1);
  assert(mute(true));energy=0;block();assert(check_synth_offs()==1&&energy==0&&!am_arrange_playback_fault());
  for(unsigned k=0;k<260;++k)block();
  assert(check_synth_ons()==1&&am_arrange_playback_state()==2);
  uint64_t clock=0;unsigned running=0;am_arrange_playback_clock(&clock,&running);assert(running&&clock==frame);
  assert(mute(false));block();assert(check_synth_ons()==1); // no chase of suppressed notes
  for(unsigned k=0;k<500;++k)block();
  assert(check_synth_ons()>1&&!am_arrange_playback_fault());drain();
  setup();assert(pt_arr_track_at(0,&track)&&pt_arr_clip_at(0,&clip));assert(pt_arr_add_track("Solo",&other));
  assert(mute(true));assert(am_arrange_playback_start(0,0,0,1,120)==1);block();assert(!check_synth_ons());
  assert(pt_history(-1));for(unsigned k=0;k<300;++k)block();assert(check_synth_ons()>0);drain();
 }
 puts("PASS live Synth Mute/clip Mute/Solo/muted Solo, initial mute and Undo unmute: Off without Stop, suppressed onsets, future loop resumes, continuous clock, no RT allocation");
 setup();
 const auto receipt=pt_serial();
 for(unsigned run=0;run<6;++run){
  check_synth_trace_reset();frame=0;
  assert(am_arrange_playback_start(960,1920,1440,1,77)==1);
  for(unsigned k=0;k<600;++k)block(k&1?37:128);
  assert(energy>0&&check_synth_ons()>=3);
  assert(check_synth_on_frame(0)==0&&check_synth_on_frame(1)==14700&&check_synth_on_frame(2)==29400);
  assert(am_arrange_playback_state()==2);unsigned running=0;uint64_t serial=0;
  auto tick=am_arrange_playback_clock(&serial,&running);assert(running&&tick>=960&&tick<1920&&serial);
  drain();assert(pt_serial()==receipt);
 }
 setup();assert(am_arrange_playback_start(0,0,0,0,120)==1);
 for(unsigned k=0;k<900;++k){block();}
 assert(!am_arrange_playback_state());
 assert(check_synth_ons()==3&&check_synth_offs()==3);
 assert(check_synth_on_frame(0)==0);
 const auto linear=(uint64_t)std::ceil(-2*std::log(.75)*44100);assert(check_synth_on_frame(1)==linear);
 am_arrange_playback_collect();
 // Cancellation before the first block creates no On, then a fresh Play works.
 setup();assert(am_arrange_playback_start(0,0,0,0,120)==1);drain();assert(!check_synth_ons());
 assert(am_arrange_playback_start(0,0,0,0,120)==1);block();assert(check_synth_ons()==1);drain();
 // Admission discontinuity and project handoff stop rather than playing late.
 setup();assert(am_arrange_playback_start(0,0,0,1,120)==1);block();frame+=128;block();
 for(unsigned k=0;k<8&&am_arrange_playback_state();++k){block();}
 assert(!am_arrange_playback_state());am_arrange_playback_collect();
 setup();assert(am_arrange_playback_start(0,0,0,1,120)==1);block();pt_reset();
 for(unsigned k=0;k<8&&am_arrange_playback_state();++k){block();}
 assert(!am_arrange_playback_state());am_arrange_playback_collect();
 // Record pre-roll runs on the real music consumer before the first note.
 setup();assert(am_arrange_playback_record_start(960,0,960,0,77,4,960,4)==1);
 const uint64_t count_end=117600; // stored tempo at tick 960 = 90, not caller 77
 while(frame<count_end){block();assert(!check_synth_ons()&&am_arrange_playback_state()==1);}
 const auto admitted_frame=frame;assert(admitted_frame-count_end<128&&am_arrange_playback_count_in_frames()==frame);
 block();assert(check_synth_ons()==1&&check_synth_on_frame(0)==admitted_frame);drain();
 setup();assert(am_arrange_playback_record_start(0,0,0,0,120,4,960,4)==1);block();drain();assert(!check_synth_ons());
 assert(am_arrange_playback_record_start(0,0,0,0,120,0,960,4)==1);block();assert(check_synth_ons()==1);drain();
 setup();assert(am_arrange_playback_record_start(0,0,0,0,120,4,960,4)==1);block();pt_reset();
 for(unsigned k=0;k<8&&am_arrange_playback_state();++k)block();
 assert(!am_arrange_playback_state()&&am_arrange_playback_fault()&&!check_synth_ons());am_arrange_playback_collect();
 puts("PASS record PCM pre-roll: initial map BPM overrides UI BPM, exact count length rounded once to buffer boundary, no notes before downbeat, Stop during count, restart without count, project change cancels; no RT allocation");
 // Whole-song preflight preserves the legacy path; never accept partial Synth.
 pt_expect_epoch(0);uint64_t clip;int map[128];for(int i=0;i<128;++i)map[i]=i;auto n=note(0);
 assert(pt_arr_add_sequence_copy_tempo(0,0,0,&n,1,1920,"program",map,120,&clip));
 assert(am_arrange_playback_start(0,0,0,0,120)==0);
 puts("PASS live independent Synth: real Store -> published Start -> music consumer -> production track renderer -> real PCM; six Stop/Play, analytic Linear timing, Continue full Loop exact frames0/14700/29400, natural end, cancelled Start, epoch/frame discontinuity drain, unsupported source fallback, no Store writes or RT allocation/free; no Song/Sequence dependency");
}

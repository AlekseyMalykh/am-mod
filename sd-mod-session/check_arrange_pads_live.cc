#include "src/arrange_playback_live.h"
#include "src/arrange_music_owner.h"
#include "src/pattern_tools.h"
#include "src/synth_tracks.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cmath>
extern "C" {
void am_arrange_playback_program(std::uintptr_t,void*,unsigned);
void check_pad_native_init(const char*,std::uintptr_t*,void**);
void check_pad_native_tick(void);
unsigned check_pad_native_count(void),check_pad_native_ons(void),check_pad_native_offset(void);
}
static std::uintptr_t image;static void*program;static uint64_t frame;
static double energy;
static unsigned loading,record_pads_requested;
extern "C" int sample_record_ui_pads_requested(void){return record_pads_requested!=0;}
extern "C" int am_synth_archive_loading(void){return loading!=0;}
static int emit(void*,unsigned,const float*l,const float*r,unsigned n){for(unsigned i=0;i<n;++i)energy+=std::fabs(l[i])+std::fabs(r[i]);return 1;}
static void block(unsigned frames=128,bool render=true){am_arrange_music_block b{};b.frames=frames;b.rate=44100;b.frame=frame;am_arrange_music_owner_before(&b);if(render)am_arrange_playback_program(image,program,frames);assert(am_synth_tracks_render(frames,emit,nullptr));check_pad_native_tick();frame+=frames;}
static void drain(){am_arrange_playback_stop();for(unsigned k=0;k<16&&am_arrange_playback_state();++k)block();assert(!am_arrange_playback_state());am_arrange_playback_collect();assert(!check_pad_native_count());}
static step_event note(int64_t at){step_event e{};e.type=3;e.time=at;e.data[32]=60;e.data[34]=100;float velocity=.75f;int64_t duration=240;std::memcpy(e.data,&velocity,4);std::memcpy(e.data+24,&duration,8);return e;}
static void setup(bool mixed){
 pt_reset();pt_expect_epoch(0);int map[128];for(int i=0;i<128;++i)map[i]=i;uint64_t id;step_event n[]={note(0),note(960),note(1440)};
 assert(pt_arr_add_sequence_copy_tempo(0,0,0,n,3,1920,"program",map,120,&id));
 if(mixed){assert(pt_arr_add_sequence_copy_tempo(0,0,1,n,3,1920,"program",map,120,&id));pt_track_instrument synth{};synth.synth=1;for(unsigned p=0;p<36;++p)synth.parameters[p]=am_synth_instance_param_get(0,p);assert(pt_arr_set_clip_instrument(id,&synth,pt_epoch(),pt_serial()));
  pt_track_synth instruments[8];assert(pt_arr_synths(instruments,8)==1);am_track_synth v{};v.id=instruments[0].id;v.carrier=127;std::memcpy(v.parameters,instruments[0].parameters,36);assert(am_synth_tracks_publish("program",pt_epoch(),1,&v,1));
 }else am_synth_tracks_clear();
 assert(pt_arr_length(1920));am_arrange_tempo_point tempo[]={{0,120,AM_TEMPO_LINEAR},{960,90,AM_TEMPO_STEP}};assert(pt_arr_tempo_set(tempo,2,pt_epoch(),pt_serial()));
 block();energy=0;
}
int main(int argc,char**argv){
 assert(argc==2);check_pad_native_init(argv[1],&image,&program);am_arrange_playback_bind(image);pt_init(0x100000);
 for(unsigned mode=0;mode<3;++mode){
  setup(true);pt_arr_track track{};pt_arr_clip clip{};assert(pt_arr_track_at(0,&track)&&pt_arr_clip_at(0,&clip));
  uint64_t other=0;assert(pt_arr_add_track("Solo",&other));
  auto mute=[&](bool on){return mode==0?pt_arr_track_state(track.id,on,0):mode==1?pt_arr_clips_mute(&clip.id,1,on):pt_arr_track_state(other,0,on);};
  unsigned before=check_pad_native_ons();
  assert(am_arrange_playback_start(0,0,0,1,120)==1);block();assert(check_pad_native_count()&&check_pad_native_ons()==before+1);
  assert(mute(true));block();assert(!check_pad_native_count()&&!am_arrange_playback_fault());
  for(unsigned k=0;k<300;++k){block();}assert(check_pad_native_ons()==before+1&&am_arrange_playback_state()==2);
  assert(mute(false));for(unsigned k=0;k<500;++k)block();assert(check_pad_native_ons()>before+1);drain();
  setup(false);assert(pt_arr_track_at(0,&track)&&pt_arr_clip_at(0,&clip));assert(pt_arr_add_track("Solo",&other));before=check_pad_native_ons();
  assert(mute(true));assert(am_arrange_playback_start(0,0,0,1,120)==1);block();assert(check_pad_native_ons()==before);
  assert(pt_history(-1));for(unsigned k=0;k<300;++k)block();assert(check_pad_native_ons()>before);drain();
 }
 puts("PASS live Pads Mute/clip Mute/Solo: exact native voices ended, no new On while muted, initially muted material resumes after Undo, mixed Synth continues, no Stop/Play");
 for(unsigned run=0;run<6;++run){setup(run&1);const auto receipt=pt_serial();unsigned before=check_pad_native_ons();uint64_t origin=frame,entries[3]={};unsigned captured=0;
  assert(am_arrange_playback_start(960,1920,1440,1,120)==1);
  for(unsigned k=0;k<600;++k){auto at=frame;unsigned count=check_pad_native_ons();block(k&1?37:128);if(check_pad_native_ons()>count&&captured<3)entries[captured++]=at-origin+check_pad_native_offset();}
  assert(check_pad_native_ons()>=before+3&&captured==3&&entries[0]==0&&entries[1]==14700&&entries[2]==29400);
  assert(am_arrange_playback_state()==2&&pt_serial()==receipt);if(run&1)assert(energy>0);
  drain();assert(pt_serial()==receipt);
 }
 setup(true);unsigned count_before=check_pad_native_ons();uint64_t count_origin=frame;
 assert(am_arrange_playback_record_start(0,0,0,0,120,4,480,4)==1);
 while(frame-count_origin<44100){block(128);assert(check_pad_native_ons()==count_before);}
 block();assert(check_pad_native_ons()==count_before+1&&am_arrange_playback_state()==2);drain();
 puts("PASS mixed Pads/Synth record pre-roll: no native On before PCM count ends, Program callback starts both sources, drain retained");
 setup(false);assert(am_arrange_playback_start(0,0,0,0,120)==1);for(unsigned n=0;n<900;++n)block();assert(!am_arrange_playback_state());am_arrange_playback_collect();
 setup(false);unsigned before=check_pad_native_ons();assert(am_arrange_playback_start(0,0,0,0,120)==1);drain();assert(check_pad_native_ons()==before);
 setup(true);assert(am_arrange_playback_start(0,0,0,1,120)==1);block();block(128,false);block();drain();
 setup(true);assert(am_arrange_playback_start(0,0,0,1,120)==1);block();loading=1;drain();assert(am_arrange_playback_start(0,0,0,1,120)==-1);loading=0;
 setup(true);assert(am_arrange_playback_start(0,0,0,1,120)==1);block();pt_reset();drain();
 // Both ordinary Overdub and Loop must retain old material after a shared-pattern clone.
 for(unsigned looping=0;looping<2;++looping){
  setup(false);pt_arr_clip target{},copy{};assert(pt_arr_clip_at(0,&target)&&pt_arr_length(3840));uint64_t copied=0;
  assert(pt_arr_copy(target.id,target.track,1920,&copied)&&pt_arr_clip_by_id(copied,&copy)&&copy.pattern==target.pattern);
  unsigned ons=check_pad_native_ons();assert(am_arrange_playback_record_start(0,1920,0,looping,120,0,960,4)==1);
  block();assert(check_pad_native_ons()==ons+1&&check_pad_native_count()==1);
  int routes[128];for(int i=0;i<128;++i)routes[i]=i;step_event added=note(480);
  assert(pt_arr_record_into(target.id,0,1920,&added,1,"program",routes,0,pt_epoch(),pt_serial()));
  pt_arr_clip changed{};pr_note notes[8];assert(pt_arr_clip_by_id(target.id,&changed)&&changed.pattern!=copy.pattern);
  assert(pt_notes((unsigned)pt_pattern_index(changed.pattern),notes,8,nullptr)==4);
  assert(pt_notes((unsigned)pt_pattern_index(copy.pattern),notes,8,nullptr)==3);
  uint64_t before=0,after=0;unsigned playing=0;am_arrange_playback_clock(&before,&playing);assert(playing);
  assert(am_arrange_playback_refresh()==1);block();am_arrange_playback_clock(&after,&playing);
  assert(playing&&after==before+128&&check_pad_native_ons()==ons+1&&check_pad_native_count()==1);
  for(unsigned k=0;k<1000&&check_pad_native_ons()<ons+4;++k)block();
  assert(check_pad_native_ons()==ons+4&&!am_arrange_playback_fault()); // old 0/960/1440 plus new 480
  if(looping){for(unsigned k=0;k<1000&&check_pad_native_ons()<ons+8;++k)block();assert(check_pad_native_ons()==ons+8&&am_arrange_playback_state()==2);}
  else{for(unsigned k=0;k<1000&&am_arrange_playback_state();++k)block();assert(!am_arrange_playback_state()&&check_pad_native_ons()==ons+4);}
  drain();
 }
 puts("PASS ordinary and Loop Pads Overdub: real Store shared-pattern copy isolated, old held gate retained, old/new future native On delivered without Stop/Play, next lap repeats all four notes, ordinary take ends normally");
 // The first pass of an initially empty Pads take must enter the Program path.
 pt_reset();pt_expect_epoch(0);assert(pt_arr_length(1920));am_synth_tracks_clear();block();record_pads_requested=1;
 unsigned empty_before=check_pad_native_ons();
 assert(am_arrange_playback_record_start(0,1920,0,1,120,0,960,4)==1);
 for(unsigned k=0;k<360;++k){block();}assert(check_pad_native_ons()==empty_before&&am_arrange_playback_state()==2);
 int map[128];for(int i=0;i<128;++i)map[i]=i;uint64_t recorded_clip=0;step_event recorded=note(240);
 assert(pt_arr_record_pads(0,0,1920,&recorded,1,"program",map,pt_epoch(),0,&recorded_clip)==0); // stale revision refused
 pt_arrangement song{};assert(pt_arr_info(&song));assert(pt_arr_record_pads(0,0,1920,&recorded,1,"program",map,pt_epoch(),song.revision,&recorded_clip));
 uint64_t before_refresh=0;unsigned running=0;am_arrange_playback_clock(&before_refresh,&running);assert(running&&am_arrange_playback_refresh()==1);
 block();uint64_t after_refresh=0;am_arrange_playback_clock(&after_refresh,&running);assert(running&&after_refresh>before_refresh);
 for(unsigned k=0;k<400;++k){block();}assert(check_pad_native_ons()>empty_before&&!am_arrange_playback_fault());
 assert(pt_history(-1));assert(am_arrange_playback_refresh()==1);block();unsigned after_undo=check_pad_native_ons();
 for(unsigned k=0;k<400;++k){block();}assert(check_pad_native_ons()==after_undo&&!am_arrange_playback_fault());
 drain();record_pads_requested=0;
 puts("PASS initially empty Pads Loop: first committed visible notes sound next lap, immutable plan refresh preserves frame/clock, Undo silences removed notes without Stop/Play");
 puts("PASS live Pads and mixed Synth: real Store -> UI C Start -> music preview -> fresh native Program render -> real stock Program API / exact native Voice release; six Stop/Play, Continue/Loop frames0/14700/29400, natural end, cancelled Start, missing render and Load drain; Synth PCM real, native sample allocator/DSP are fixtures; no Seq128 or retained native Track");
}

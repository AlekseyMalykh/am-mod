/* Actual ready-to-install library, not a separately compiled Song UI.
 * Private UI fields are initialised from this ELF's local symbols, as a stopped
 * screen fixture; exported ownership/press/release and Store are unmodified. */
#define AM_BOOTSTRAP_MAIN ready_bootstrap_main
#include "check_resample_bootstrap.c"
#include "src/pattern_tools.h"
static unsigned fixture_native_state=2,native_reads,native_stop_requests;
void phone_native_transport_stop(void){++native_stop_requests;}
unsigned step_native_transport_state(void){++native_reads;return fixture_native_state;}
static unsigned recorder_visible;
int sample_record_ui_active(void){return recorder_visible!=0;}
static unsigned performance,layout,source_calls;static int last_source=-1;
int sample_record_ui_arranging(void){return performance;}
int sample_record_ui_pads_requested(void){return performance;}
int sample_record_ui_pads_source(void){return performance;}
int sample_record_ui_armed(void){return performance;}
int sample_record_ui_minimized(void){return 0;}
unsigned sample_record_ui_pad_layout_mode(void){return layout;}
void sample_record_ui_performance_show(void){}
void sample_record_ui_performance_refresh(void){}
void phone_native_levels_changed(void){}
int note_native_performance_source(int pad){last_source=pad;++source_calls;return 1;}
int music_lighting_levels_tune_toggle(void){layout=layout==1?0:1;return 1;}
int music_lighting_chop_toggle(void){layout=layout==8?0:8;return 1;}
int main(int argc,char**argv){
 assert(argc==5);assert(!ready_bootstrap_main(4,argv));
 void*library=dlopen(argv[2],RTLD_NOW|RTLD_NOLOAD);assert(library);Dl_info info={0};
 void*button=dlsym(library,"song_ui_button");assert(button&&dladdr(button,&info));uintptr_t libbase=(uintptr_t)info.dli_fbase;
 uint64_t offsets[16];FILE*f=fopen(argv[4],"rb");assert(f&&fread(offsets,sizeof offsets,1,f)==1&&!fclose(f));
 #define SET(i,T,v) (*(T*)(libbase+offsets[i])=(v))
 void(*reset)(void)=dlsym(library,"pt_reset");
 void(*expect)(uint64_t)=dlsym(library,"pt_expect_epoch");uint64_t(*epoch)(void)=dlsym(library,"pt_epoch");
 int(*create)(uint64_t,uint64_t,int64_t,int64_t,uint64_t*)=dlsym(library,"pt_arr_new_pattern");
 int(*clip)(uint64_t,struct pt_arr_clip*)=dlsym(library,"pt_arr_clip_by_id");
 int(*track)(unsigned,struct pt_arr_track*)=dlsym(library,"pt_arr_track_at");
 int(*owns)(unsigned,unsigned,int,int)=dlsym(library,"song_ui_owns");
 int(*press)(void*,int)=button;assert(reset&&expect&&epoch&&create&&clip&&track&&owns);reset();expect(0);
 uint64_t id=0;assert(create(0,0,0,960,&id));
 SET(0,unsigned,1);SET(1,unsigned,1);SET(2,void*,NULL);SET(3,uint64_t,epoch());SET(4,uint64_t,id);SET(5,unsigned,0);SET(6,int,0);SET(7,unsigned,0);
 assert(owns(2,0x2b,1,1));unsigned char e[16]={0};e[8]=0x2b;e[9]=1;assert(press(e,1));e[9]=0;assert(press(e,1));
 struct pt_arr_clip c;struct pt_arr_track t;assert(clip(id,&c)&&track(0,&t));
 if(c.muted||!t.muted){fprintf(stderr,"REPRO installed Shift+Mute still mutes block: block=%u track=%u\n",c.muted,t.muted);return 42;}
 e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));assert(clip(id,&c)&&c.muted&&track(0,&t)&&t.muted);
 e[9]=1;assert(press(e,1));e[9]=0;assert(press(e,1));assert(clip(id,&c)&&c.muted&&track(0,&t)&&!t.muted);
 fixture_native_state=3;SET(1,unsigned,0);SET(4,uint64_t,0);SET(5,unsigned,0);
 unsigned reads_before=native_reads;e[8]=0x0e;e[9]=1;assert(owns(2,0x0e,0,1)&&press(e,0));e[9]=0;assert(press(e,0));
 assert(*(unsigned*)(libbase+offsets[1])&&fixture_native_state==3&&native_reads>reads_before);
 puts("PASS ready library navigation: native Sample/Seq Play enters Arrange without Stop; transport remains native");
 e[8]=0x52;e[9]=1;assert(owns(2,0x52,0,1)&&press(e,0));e[9]=0;assert(press(e,0));
 // The native player's clock and explicit Stop service stay untouched.
 assert(fixture_native_state==3&&!native_stop_requests);
 puts("PASS ready library Play while native Seq runs: no native Stop and no automatic Arrange handoff");

 void(*hit)(unsigned)=dlsym(library,"song_ui_arrange_pad_hit");assert(hit);
 fixture_native_state=2;performance=1;SET(8,unsigned,1);SET(4,uint64_t,0);SET(5,unsigned,0);SET(11,int,0);SET(12,int,0);layout=0;
 hit(83);assert(*(unsigned*)(libbase+offsets[9])==83&&*(uint64_t*)(libbase+offsets[10])==epoch());
 for(unsigned n=0;n<2;++n){
  e[8]=n?0x4b:0x28;e[9]=1;assert(owns(2,e[8],0,1)&&press(e,0));e[9]=0;assert(press(e,0));
  fprintf(stderr,"PAD_SOURCE n=%u source=%d calls=%u layout=%u perf=%u active=%u\n",n,last_source,source_calls,layout,*(unsigned*)(libbase+offsets[8]),*(unsigned*)(libbase+offsets[1]));
  assert(last_source==83&&source_calls==n+1&&layout==(n?8u:1u));
  hit(127);assert(*(unsigned*)(libbase+offsets[9])==83); // Performance keys never retarget source.
  e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));assert(!layout&&source_calls==n+1);
 }
 hit(17);assert(*(unsigned*)(libbase+offsets[9])==17);SET(0,unsigned,0);hit(3);assert(*(unsigned*)(libbase+offsets[9])==17);SET(0,unsigned,1);
 reset();assert(*(uint64_t*)(libbase+offsets[10])!=epoch());performance=0;SET(8,unsigned,0);
 puts("PASS ready library Arrange pad source: last physical pad includes bank; Chop/16 Levels use it, performance keys and mode-off never retarget, hidden input ignored and project epoch invalidates source");
 expect(0);int(*arr_info)(struct pt_arrangement*)=dlsym(library,"pt_arr_info");
 int(*add_audio)(const struct pt_arr_audio_take*,unsigned,uint64_t,uint64_t,uint64_t*,unsigned*)=dlsym(library,"pt_arr_add_audio");
 uint64_t(*serial)(void)=dlsym(library,"pt_serial");int(*set_tempo)(const struct am_arrange_tempo_point*,unsigned,uint64_t,uint64_t)=dlsym(library,"pt_arr_tempo_set");
 int(*parameters)(uint64_t,struct pt_audio_edit*)=dlsym(library,"pt_arr_audio_parameters");int(*history)(int)=dlsym(library,"pt_history");
 int(*control)(void*,int)=dlsym(library,"song_ui_control_at");assert(arr_info&&add_audio&&serial&&set_tempo&&parameters&&history&&control);
 struct pt_arrangement arrangement;assert(arr_info(&arrangement));struct pt_arr_audio_take take={.track=0,.pad=5,.sources=1,.rate=44100,.frames=44100,.length=1920,.bpm=120};snprintf(take.asset,sizeof take.asset,"Ready-audio-fixture-not-created.wav");unsigned resolved[3];uint64_t audio_id;
 assert(add_audio(&take,1,epoch(),arrangement.revision,&audio_id,resolved));struct am_arrange_tempo_point tempo={0,120,0};assert(set_tempo(&tempo,1,epoch(),serial()));
 SET(3,uint64_t,epoch());SET(4,uint64_t,audio_id);SET(11,int,1);SET(13,int,2);SET(14,unsigned,2); // Block group, Open editor.
 e[8]=0x0e;e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));assert(*(int*)(libbase+offsets[11])==19);
 uint64_t before_audio=serial();unsigned char knob[16]={0};knob[8]=0x10;knob[9]=16;assert(control(knob,0));knob[8]=0x11;knob[9]=112;assert(control(knob,0));assert(serial()==before_audio);
 // Back flushes the automatic edit; no Apply action is required.
 e[8]=0x0e;e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));struct pt_audio_edit edit;assert(parameters(audio_id,&edit)&&edit.first>0&&edit.end<44100&&serial()==before_audio+1&&!*(int*)(libbase+offsets[11]));
 SET(11,int,1);SET(13,int,2);SET(14,unsigned,2);e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));assert(*(int*)(libbase+offsets[11])==19);
 assert(owns(2,0x52,0,1)&&owns(2,0x52,0,0)&&owns(2,0x51,0,1)&&owns(2,0x51,0,0));
 // B1 wraps Trim -> Process. DATA click selects Reverse, DATA changes it;
 // Shift-click selects Normalize backwards and DATA toggles that too.
 e[8]=0x0c;e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));
 e[8]=0x6f;e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));knob[8]=0x64;knob[9]=1;assert(control(knob,0));
 e[9]=1;assert(press(e,1));e[9]=0;assert(press(e,1));assert(control(knob,0));
 e[8]=0x0e;e[9]=1;assert(press(e,0));e[9]=0;assert(press(e,0));assert(parameters(audio_id,&edit)&&edit.normalize&&edit.reverse&&serial()==before_audio+2&&!*(int*)(libbase+offsets[11]));
 assert(history(-1)&&parameters(audio_id,&edit)&&!edit.normalize&&!edit.reverse&&history(1));
 assert(clip(audio_id,&c));SET(4,uint64_t,audio_id);
 // Existing lane Chop still runs through the actual library after audio editing.
 int(*cut)(uint64_t,int64_t,uint64_t*)=dlsym(library,"pt_arr_cut");int(*join)(uint64_t,uint64_t)=dlsym(library,"pt_arr_join");uint64_t right_id;
 assert(cut&&join&&cut(audio_id,c.start+c.length/2,&right_id)&&join(audio_id,right_id));
 puts("PASS ready library audio editor: real Open/knobs/automatic Back save, B1 previous tab, DATA next/Shift previous selection and Normalize/Reverse values, audition Play/Stop ownership, coalesced edits and Undo; edited source bounds and canonical Chop/join retained");

 // Exercise the installed physical NR producer with recorder context, rather
 // than merely testing UI ownership. It must publish a real host gate and
 // consume release even if the recorder closes while the button is held.
 void(*physical_buttons)(void*)=(void(*)(void*))(libbase+offsets[15]);
 int(*repeat_held)(void)=dlsym(library,"music_ui_repeat_held");int(*repeat_host)(void)=dlsym(library,"music_ui_repeat_host_owned");
 assert(physical_buttons&&repeat_held&&repeat_host);performance=0;recorder_visible=1;
 e[8]=0x0b;e[9]=1;physical_buttons(e);assert(repeat_held()&&repeat_host());
 recorder_visible=0;e[9]=0;physical_buttons(e);assert(!repeat_held()&&!repeat_host());
 recorder_visible=1;e[9]=1;physical_buttons(e);assert(repeat_held()&&repeat_host());e[9]=0;physical_buttons(e);assert(!repeat_held()&&!repeat_host());recorder_visible=0;
 puts("PASS ready library recorder Note Repeat: physical press enables host toolbar/arp gate, paired release clears it after recorder closure, native modal bypassed");
 uint32_t native_voice_bl=*(uint32_t*)(base+0x286c318);assert((native_voice_bl&0xfc000000u)==0x94000000u&&native_voice_bl!=0x97e6cabeu);
 puts("PASS ready library Pads row gain: constructor installed pinned native per-voice render call hook");
 SET(0,unsigned,0);SET(1,unsigned,0);puts("PASS ready library Shift+Mute ownership and press/release: track toggles, ordinary Mute toggles block, existing block Mute retained");
}

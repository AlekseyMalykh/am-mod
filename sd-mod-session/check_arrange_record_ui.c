#define MPC_PATTERN_TOOLS_TRIAL 1
#define MPC_MULTI_INPUT_STAGE4 1
#define SONG_UI_PROOF_MAIN sequential_main
#include "check_song_ui.c"
#include "src/mixer_model.h"
static uint64_t count_wall=1000;
uint64_t record_count_in_now_ms(void){return count_wall;}
static unsigned tr=2,busy_record,occupied,complete_record;static int64_t tick_record;
static const char*take_directory;static struct sample_record_config captured;static struct sample_record_take_info finished;
static struct mixer_project record_mix;
static uint64_t fixture_external_ref,fixture_bound_id,fixture_bound_ref;
static unsigned fixture_bind_calls,fixture_bind_fail;
int sample_record_instrument_snapshot(unsigned slot,uint64_t*out){(void)slot;*out=fixture_external_ref;return 1;}
int sample_record_instrument_bind(uint64_t id,uint64_t ref){++fixture_bind_calls;fixture_bound_id=id;fixture_bound_ref=ref;return !fixture_bind_fail;}

static unsigned native_starts,synth_mode,native_cancels,defer_play_clock;
static unsigned repeat_surface_test;
int music_ui_repeat_active(void){return (int)repeat_surface_test;}
int music_ui_repeat_held(void){return (int)repeat_surface_test;}
static unsigned test_repeat_ticks=240;
unsigned music_ui_repeat_ticks(void){return test_repeat_ticks;}
int music_ui_repeat_select(unsigned division){static const unsigned ticks[]={480,320,240,160,120,80};if(division>=6)return 0;test_repeat_ticks=ticks[division];return 1;}
static unsigned keys_enabled,pad_keys_enabled,pad_keys_value;
static unsigned perf_settings[2][3];
unsigned music_performance(unsigned bank,unsigned field){assert(bank<2&&field<3);return perf_settings[bank][field];}
int music_set_performance(unsigned bank,unsigned field,unsigned value){assert(bank<2&&field<3);perf_settings[bank][field]=value;return 1;}
static int chosen_source=-1;
int note_native_performance_source(int pad){if(pad==5)return 0;chosen_source=pad;return 1;}
int note_native_pad_index(unsigned*out){*out=chosen_source>=0?(unsigned)chosen_source:0;return 1;}
int note_native_tick(void){return 1;}

static unsigned pad_layout_paints,synth_layout_paints,synth_layout_controls;
void rear_ui_pad_keys_paint(const struct resample_painter*p,unsigned compact){(void)p;(void)compact;++pad_layout_paints;}
void rear_ui_keys_paint(const struct resample_painter*p){(void)p;++synth_layout_paints;}
void rear_ui_keys_paint_compact(const struct resample_painter*p){(void)p;++synth_layout_paints;}
int rear_ui_keys_control(unsigned cc,unsigned value,unsigned shift){(void)value;(void)shift;if(!keys_enabled||cc<0x10||cc>0x12)return 0;++synth_layout_controls;return 1;}
int am_synth_keys_get(void){return keys_enabled!=0;}
void am_synth_keys_set(int enabled){keys_enabled=enabled!=0;}
int rear_ui_pad_keys_active(void){return pad_keys_enabled!=0;}
int rear_ui_pad_keys_control(unsigned cc,unsigned value,unsigned shift){(void)shift;if(!pad_keys_enabled||cc!=0x12)return 0;pad_keys_value=value;return 1;}
static unsigned cursor_editor_active;static int64_t cursor_editor_song;
int step_pattern_active(void){return cursor_editor_active!=0;}
int step_pattern_play_cursor(int64_t*out){if(!cursor_editor_active)return 0;*out=cursor_editor_song;return 1;}
static unsigned editor_input_probe,editor_button_down,editor_button_up,editor_fader,editor_pad;
static unsigned editor_write_down,editor_write_up;
int step_pattern_button(unsigned code,int down,int shifted){(void)shifted;if(code==0x50)return !down; if(code==0x49){assert(editor_input_probe);if(down)++editor_write_down;else ++editor_write_up;return 1;}assert(editor_input_probe&&code==0x0b);if(down)++editor_button_down;else ++editor_button_up;return 1;}
int step_pattern_control(unsigned cc,unsigned value,int shifted){(void)shifted;assert(editor_input_probe&&cc==0x14);editor_fader=value;return 1;}
int step_pattern_pad_velocity(unsigned pad,int shifted,unsigned velocity){(void)shifted;assert(editor_input_probe&&pad==1&&velocity==83);++editor_pad;return 1;}
static uint64_t midi_input_faults;
uint64_t workflow_synth_record_fault_serial(void){return midi_input_faults;}
unsigned am_synth_record_mode_get(void){return synth_mode;}
int am_synth_record_mode_set(unsigned mode){if(mode>1)return 0;synth_mode=mode;return 1;}
int workflow_synth_record_ensure(void){return 1;}
int am_synth_archive_snapshot(struct am_synth_binding*b,uint64_t*r,unsigned*m){memset(b,0,sizeof *b);strcpy(b->program_key,"program");b->carrier=15;*r=1;*m=AM_SYNTH_ARCHIVE_KNOWN;return 1;}
unsigned step_native_transport_state(void){return tr;}
unsigned step_native_transport_playing(void){return tr==3;}
int64_t step_native_arrange_clock_ticks(uint64_t*s,unsigned*r){if(s)*s=1;if(r)*r=tr==3;return tick_record;}
static int64_t requested_render_from,requested_render_to;
static unsigned continue_requests;static int64_t continue_offset,continue_span;
static unsigned start_anchor_calls;static int64_t start_anchor;
void am_arrange_independent_start_at(int64_t at){assert(at>=0);start_anchor=at;++start_anchor_calls;}
int step_native_arrange_continue(int64_t offset,int64_t span){assert(offset>0&&offset<span);++continue_requests;continue_offset=offset;continue_span=span;if(!defer_play_clock)tr=3;return 1;}
void step_native_arrange_continue_cancel(void){}
void step_native_set_render_from(int64_t from){requested_render_from=from;}
void step_native_set_render_range(int64_t from,int64_t to){assert(from>=0&&(to==0||to>from));requested_render_from=from;requested_render_to=to;}
static unsigned play_injections,render_calls,prepare_pending,missing_record_audio;
static int live_render_result;static unsigned live_render_calls;
int step_native_render_arrangement_live(void*q,int slot,char*msg,unsigned size){assert(q==sequencer_obj&&slot==127);++live_render_calls;snprintf(msg,size,"fixture live update");return live_render_result;}

unsigned arrange_audio_cache_missing(void){return missing_record_audio;}
static unsigned tempo_tap_injections;
void phone_native_inject_button(unsigned code,unsigned down){if(down&&code==0x35)++tempo_tap_injections;if(down&&code==0x52){++play_injections;if(!defer_play_clock)tr=3;}if(down&&code==0x51)tr=2;}
extern int am_arrange_render(const char*,const int*,int,struct step_event*,unsigned,unsigned*,int64_t*);
int step_native_render_arrangement_slot(void*q,int slot,int confirm,char*msg,unsigned size){assert(q==sequencer_obj&&slot==127&&confirm);if(prepare_pending){snprintf(msg,size,"Preparing fixture ranges");return -3;}int map[128];for(int i=0;i<128;++i)map[i]=i;struct step_event out[32];unsigned count;int64_t length;assert(am_arrange_render("program",map,0,out,32,&count,&length)==1);++render_calls;snprintf(msg,size,"fixture native write");return (int)count;}
int sample_record_mix_snapshot(struct mixer_project*p,int*wait){*p=record_mix;*wait=0;return 1;}
uint64_t sample_record_mix_generation(void){return pt_epoch();}
int sample_record_mix_set(unsigned i,unsigned f,float v){if(f==3)record_mix.source_split=(unsigned)v;else if(f==0)record_mix.source[i].mix.level_db=v;else if(f==1)record_mix.source[i].mix.pan=v;else record_mix.source_output[i]=(unsigned char)v;return 1;}
int rear_native_source(void){return 1;}int rear_native_source_set(int x){return x>=0;}
int rear_native_busy(void){return busy_record!=0;}unsigned rear_native_status(void){return 0;}const char*rear_native_message(void){return "fixture";}
unsigned rear_native_bank_occupied(unsigned bank){return bank?0:occupied;}
uintptr_t rear_native_current_sequence(void){return 0;}
int step_native_browser_bank(int bank){(void)bank;return 0;}
void rear_native_stop(void){sample_record_stop();}
void sample_record_native_cancel(void){++native_cancels;sample_record_cancel();busy_record=0;}
int sample_record_native_start(const struct sample_record_config*c,unsigned mask){assert(!mask&&c->to_arrange&&c->to_seq&&!c->sequence);++native_starts;captured=*c;busy_record=sample_record_begin(take_directory,c);return busy_record;}
int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*seq,unsigned*to_seq){
 if(captured.loop_count&&busy_record){struct sample_record_segment segment;
  if(sample_record_loop_take(&segment)){finished=(struct sample_record_take_info){0};finished.count=*count=segment.count;finished.frames=segment.frames;finished.rate=captured.rate;finished.tap=captured.tap;finished.end=segment.ticks;finished.loop_pass=segment.pass+1;
   for(unsigned g=0;g<segment.count;++g){pads[g]=finished.pads[g]=segment.pads[g];for(unsigned i=0;i<3;++i)if(captured.row[i].enabled)finished.sources[g]|=1u<<captured.row[i].source;const char*asset=strstr(segment.paths[g],"RecordInputs-");snprintf(finished.assets[g],128,"%s",asset?asset:segment.paths[g]);if(pads[g]<32)occupied|=1u<<pads[g];}
   *tick=0;*seq=0;*to_seq=0;sample_record_loop_ack();return 1;}
  unsigned state=sample_record_state();if(state==SAMPLE_RECORD_READY||state==SAMPLE_RECORD_ERROR||state==SAMPLE_RECORD_IDLE){sample_record_release(1);busy_record=0;}
 }
 if(!complete_record)return 0;
 complete_record=0;*count=sample_record_groups(&captured,pads);finished.count=*count;finished.start=sample_record_start_tick();finished.end=sample_record_end_tick();finished.frames=sample_record_frames();finished.rate=captured.rate;finished.tap=captured.tap;
 for(unsigned g=0;g<*count;++g){finished.pads[g]=pads[g];for(unsigned i=0;i<3;++i)if(captured.row[i].enabled&&captured.row[i].pad==pads[g])finished.sources[g]|=1u<<captured.row[i].source;snprintf(finished.assets[g],128,"RecordInputs-ui/Take-%u.wav",g);occupied|=1u<<pads[g];}
 *tick=finished.start;*seq=0;*to_seq=0;sample_record_release(0);busy_record=0;return 1;
}
int sample_record_native_take_info(struct sample_record_take_info*out){*out=finished;return 1;}
int step_native_insert_pad_note_at(unsigned pad,int64_t tick,uintptr_t seq){(void)pad;(void)tick;(void)seq;assert(0);return 0;}
void source_channel_peaks(unsigned id,float out[2]){assert(id<4);out[0]=.1f;out[1]=.2f;}
uint32_t music_led_correct(uint32_t x){return x;}int music_pad_colour(unsigned x){(void)x;return 0;}
static unsigned preview_repeat_shutters,preview_repeat_labels;
static FILE*preview_trace;static uint32_t preview_ink;static float preview_font;static unsigned preview_meters,preview_clips;static int preview_record_width;
static void preview_colour(void*g,uint32_t ink){(void)g;preview_ink=ink;}
static void preview_rect(void*g,int x,int y,int w,int h){(void)g;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);assert(!(x==3&&w==4&&h==4&&preview_ink==0xff1fd8a0u));if(x==0&&y==4&&w==320&&h==34&&preview_ink==0xffffc247u)++preview_repeat_shutters;if(h==1&&w&&preview_ink==0xff1fd8a0u)++preview_meters;if(preview_ink==0xff542626u){++preview_clips;preview_record_width=w;}if(preview_trace&&w&&h)fprintf(preview_trace,"R %d %d %d %d %08x\n",x,y,w,h,preview_ink);}
static void preview_make_font(uint64_t*f,int face,float size){(void)face;*f=0;preview_font=size;}
static void preview_label(void*g,const uint64_t*s,int x,int y,int w,int h,int align,int lines,float scale){(void)g;(void)s;(void)lines;(void)scale;assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=240);if(y==6&&preview_ink==0xff000000u&&(!strcmp(drawn,"1/8")||!strcmp(drawn,"1/8T")||!strcmp(drawn,"1/16")||!strcmp(drawn,"1/16T")||!strcmp(drawn,"1/32")||!strcmp(drawn,"1/32T")))++preview_repeat_labels;if(preview_trace)fprintf(preview_trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,(unsigned)preview_font,preview_ink,align==0x24,drawn);}
static unsigned independent_status,independent_stops,own_record_test,own_record_starts,own_record_beats,own_record_refreshes;
static int64_t own_record_tick,own_record_start_tick,own_record_to;static uint64_t independent_frame;
int step_native_arrange_synth_prepare(void){return 1;}
int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm){(void)from;(void)to;(void)at;(void)loop;(void)bpm;return 0;}
int am_arrange_playback_record_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar){
 (void)bpm;if(!own_record_test)return 0;assert(from==at&&(!loop||to>from)&&ticks==960&&per_bar==4);own_record_to=loop?to:0;
 ++own_record_starts;own_record_beats=beats;own_record_start_tick=own_record_tick=at;independent_frame=0;independent_status=1;return 1;
}

int am_arrange_playback_capture_start(int64_t f,int64_t t,int64_t a,unsigned l,double b,unsigned n,unsigned u,unsigned p){return am_arrange_playback_record_start(f,t,a,l,b,n,u,p);}
int am_arrange_playback_refresh(void){if(!own_record_test||independent_status!=2)return -3;++own_record_refreshes;return 1;}
void am_arrange_playback_stop(void){++independent_stops;independent_status=0;}
unsigned am_arrange_playback_state(void){return independent_status;}
void am_arrange_playback_collect(void){}
int64_t am_arrange_playback_clock(uint64_t*serial,unsigned*running){if(serial)*serial=independent_frame;if(running)*running=independent_status==2;return own_record_test?own_record_tick:9600;}
int64_t am_arrange_playback_clock_lap(uint64_t*serial,unsigned*running,uint64_t*lap){
 int64_t tick=am_arrange_playback_clock(serial,running);if(lap)*lap=0;
 if(own_record_test&&own_record_to>own_record_start_tick){int64_t length=own_record_to-own_record_start_tick,raw=tick-own_record_start_tick;if(lap)*lap=(uint64_t)(raw/length);tick=own_record_start_tick+raw%length;}
 return tick;
}
uint64_t am_arrange_playback_count_in_frames(void){return own_record_test?independent_frame:0;}
static unsigned handoff_test,native_handoff_starts;
void phone_native_transport_stop(void){phone_native_inject_button(0x51,1);phone_native_inject_button(0x51,0);}
void phone_native_play_from_start(void){if(handoff_test){assert(!arrange_play_state&&!independent_status);++native_handoff_starts;}phone_native_inject_button(0x52,1);phone_native_inject_button(0x52,0);}
void phone_native_play_continue(void){phone_native_play_from_start();}
static void press_record(unsigned code,int shifted){unsigned char e[16]={0};e[8]=(unsigned char)code;e[9]=1;assert(song_ui_owns(PHONE_BUTTON,code,shifted,1));assert(song_ui_button(e,shifted));e[9]=0;assert(song_ui_button(e,shifted));assert(!song_ui_owns(PHONE_BUTTON,code,0,0));}
static void record_insert(void**ctx,void*song,long step,int seq,int rep){FIELD(controller_obj,0x292,unsigned char)=1;FIELD(controller_obj,0x294,int)=(int)step;op_insert(ctx,song,step,seq,rep);}
static void wait_state(unsigned state){for(unsigned i=0;i<2000;++i){if(sample_record_state()==state)return;usleep(1000);}assert(0);}
static void begin_fault_take(void){
 arrange_midi_external=0;
 pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 struct pt_arrangement a;assert(pt_arr_info(&a));arrange_midi_revision=a.revision;
 unsigned mode;uint64_t revision;assert(am_synth_archive_snapshot(&arrange_midi_binding,&revision,&mode));
 arrange_midi_track=0;arrange_play_from=arrange_play_to=0;arrange_play_state=2;tr=3;
 am_arrange_midi_begin(&arrange_midi,0,pt_epoch());atomic_store(&arrange_midi_phase,2);arrange_midi_input_serial=midi_input_faults;
 struct step_event note={0};note.type=3;note.data[32]=15;note.data[34]=100;float velocity=.75f;memcpy(note.data,&velocity,4);
 tick_record=480;assert(song_ui_arrange_midi_input(0,&note));tick_record=960;arrange_midi_tick();
}
/* ARRANGE_TEST_COUNT_IN: these fixtures predate the separate Arrange count-in (4 Dec 2026);
 * one setting drives both, as the recorder UI does for its own mode. */
int record_count_in_arrange_set(unsigned);
static int test_count_in_set(unsigned v){int a=record_count_in_set(v),b=record_count_in_arrange_set(v);return a&&b;}
#define record_count_in_set(v) test_count_in_set(v)
#ifdef AM_RC3_RECORD_UI
#include "check_rc3_record_ui.inc"
#else
#include "check_joint_record.inc"
#include "check_recorder_track_delete.inc"
#include "check_pads_record.inc"
#include "check_overdub_record.inc"
#include "check_loop_record.inc"
#include "check_song_loop_range.inc"
#include "check_arrange_mixer_transport.inc"
#include "check_record_capacity.inc"
#include "check_record_auto.inc"
#include "check_track_record.inc"
#include "check_block_edit_ui.inc"
#include "check_record_levels.inc"
#include "check_audio_over_midi.inc"
#include "check_own_record.inc"
#include "check_own_audio_loop.inc"
#include "check_parallel_tracks.inc"
#include "check_tempo_ui.inc"
#include "check_arrange_workspace.inc"
#include "check_roll_record_live.inc"
#ifndef AM_RECORD_UI_MAIN
#define AM_RECORD_UI_MAIN main
#endif
int AM_RECORD_UI_MAIN(int argc,char**argv){
 record_count_in_set(0);record_count_in_arrange_set(0); /* fixtures start without Count-in; Arrange default is 1 bar */assert(argc==3);take_directory=argv[2];assert(!sequential_main(2,argv));screen=screen_obj;atomic_store(&shown,1);pt_init(elf_image);pt_reset();stub(0x19a2d20,record_insert);mixer_defaults(&record_mix);pt_expect_epoch(pt_epoch());uint64_t backing;assert(pt_arr_new_pattern(0,0,0,7680,&backing));arrange_open();arrange_span=7680;arrange_cursor=2880;
 unsigned led=99;assert(song_ui_button_light(0x49,&led)&&!led&&song_ui_button_light(0x50,&led)&&!led);
 atomic_store(&arrangement_editor,1);assert(!song_ui_button_light(0x49,&led)&&!song_ui_button_light(0x50,&led));atomic_store(&arrangement_editor,0);
 atomic_store(&shown,0);assert(!song_ui_button_light(0x49,&led)&&!song_ui_button_light(0x50,&led));atomic_store(&shown,1);
 sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);assert(sample_record_ui_owns(2,B3));
 assert(song_ui_button_light(0x49,&led)&&led==2&&song_ui_button_light(0x50,&led)&&!led);
 sample_record_ui_minimize(1);assert(song_ui_button_light(0x49,&led)&&led==0);sample_record_ui_minimize(0);
 sample_record_ui_arrange_visible(0);assert(!sample_record_ui_owns(2,B3)&&!sample_record_ui_owns(1,0x10)&&!sample_record_ui_pad_owns()&&!sample_record_ui_reset(0,0));
 sample_record_ui_arrange_visible(1);assert(sample_record_ui_owns(2,B3));sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);
 press_record(0x49,0);assert(!sample_record_ui_arranging());
 press_record(0x50,0);assert(sample_record_ui_arranging()&&sample_record_ui_active()&&sample_record_ui_minimized()&&!song_ui_arrange_lane());
 assert(sample_record_ui_armed());press_record(0x52,1);assert(busy_record&&arrange_record_take&&arrange_play_state==1&&!play_injections);wait_state(SAMPLE_RECORD_WAITING);arrange_play_ready_at=0;arrange_play_tick();assert(tr==3&&play_injections&&render_calls==1);
 float l[1024],r[1024];for(unsigned i=0;i<1024;++i){l[i]=.1f;r[i]=.2f;}
 for(unsigned b=0;b<30;++b){assert(sample_record_audio_begin(1024,44100));sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_timing(120,(double)b*1024*2/44100);sample_record_audio_commit(1,1,0);}
 uint64_t erase_guard=pt_serial();press_record(0x09,0);assert(pt_serial()==erase_guard&&sample_record_state()==SAMPLE_RECORD_RUNNING);
 press_record(B3,0);assert(sample_record_ui_minimized()&&sample_record_state()==SAMPLE_RECORD_RUNNING);arrange_track_focus=1;press_record(0x09,0);assert(pt_serial()==erase_guard&&sample_record_state()==SAMPLE_RECORD_RUNNING&&arrange_record_take);arrange_track_focus=0;struct sample_record_arrange_preview preview;sample_record_ui_preview(&preview);assert(preview.count==1&&preview.frames==30720&&preview.start==0&&preview.end==1337&&preview.group[0].sources==2&&fabsf(preview.group[0].peak[0]-.1f)<.00001f);uint64_t unchanged=pt_serial();arrange_tick();assert(song_ui_pattern_pads());song_ui_pattern_pad(5,0,song_ui_ticket());assert(pt_serial()==unchanged);char preview_path[4096];snprintf(preview_path,sizeof preview_path,"%s/minimized.trace",argv[2]);preview_trace=fopen(preview_path,"w");assert(preview_trace);stub(0x102d5e0,preview_colour);stub(0x102e000,preview_rect);stub(0x1082810,preview_make_font);stub(0x10817b0,preview_label);paint(screen_obj,(void*)0x10);fclose(preview_trace);preview_trace=NULL;assert(preview_meters==2&&preview_clips==1);assert(sample_record_state()==SAMPLE_RECORD_RUNNING);
 press_record(B2,0);assert(!arrange_follow);press_record(0x49,1);assert(!sample_record_ui_minimized()&&sample_record_state()==SAMPLE_RECORD_RUNNING);press_record(B1,1);assert(sample_record_ui_minimized());press_record(0x50,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();struct pt_arrangement a;assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==1);struct pt_arr_clip c;assert(pt_arr_clip_by_id(arrange_selected,&c)&&c.audio&&c.start==2880&&c.length==1337);assert(!arrange_record_take&&arrange_play_state==2&&tr==3);
 tick_record=1920;press_record(0x50,0);assert(arrange_record_take&&arrange_play_state==2&&captured.arrange_punch);wait_state(SAMPLE_RECORD_WAITING);
 assert(sample_record_audio_begin(1024,44100));sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_timing(120,0);sample_record_audio_commit(1,1,1920);
 press_record(0x50,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();assert(pt_arr_clip_by_id(arrange_selected,&c)&&c.audio&&c.start==arrange_play_from+1920&&c.length>0&&arrange_play_state==2);
 tick_record=2880;press_record(0x50,0);assert(arrange_record_take&&captured.arrange_punch);wait_state(SAMPLE_RECORD_WAITING);
 assert(sample_record_audio_begin(1024,44100));sample_record_audio_source(1,SAMPLE_RECORD_SOURCE_FX,l,r,1,1);sample_record_audio_timing(120,0);sample_record_audio_commit(1,1,2880);
 press_record(0x50,0);wait_state(SAMPLE_RECORD_READY);complete_record=1;arrange_tick();assert(pt_arr_clip_by_id(arrange_selected,&c)&&c.start==arrange_play_from+2880&&c.length>0);
 puts("PASS Audio punch/re-arm: Play continues, input PPQ resets to zero, two resumed WAVs use current song tick and retain nonzero playback origin");
 tr=2;arrange_play_tick();assert(!arrange_play_state);
 press_record(0x49,1);assert(arrange_menu==18);press_record(B2,0);assert(!arrange_menu&&!sample_record_ui_minimized());press_record(B1,0);arrange_tick();assert(!sample_record_ui_arranging()&&!sample_record_ui_active());
 assert(song_ui_button_light(0x49,&led)&&!led&&song_ui_button_light(0x50,&led)&&!led);
 puts("PASS Arrange record LEDs: idle Sample/Seq Rec off, open/minimized recorder indicator, closed recorder clears LEDs, Piano Roll and other screens retain ownership");
 arrange_selected=c.id;arrange_row=1;arrange_cursor=c.start;arrange_edit_pattern();assert(arrange_editing&&arrange_draft.audio);arrange_control(0x11,64,0);assert(arrange_draft.offset>0);press_record(B3,0);assert(!arrange_editing&&pt_arr_clip_by_id(c.id,&c)&&c.offset>0&&c.length<c.audio_ticks);assert(pt_history(-1));
 prepare_pending=1;arrange_play_start(0);assert(arrange_play_state==4&&atomic_load(&arrange_audio_preparing));press_record(0x51,0);assert(!arrange_play_state&&!atomic_load(&arrange_audio_preparing));
 arrange_play_start(0);assert(arrange_play_state==4);prepare_pending=0;arrange_play_tick();assert(arrange_play_state==1&&atomic_load(&arrange_audio_preparing));press_record(0x51,0);assert(!arrange_play_state&&!atomic_load(&arrange_audio_preparing));
 prepare_pending=1;press_record(B1,1);assert(arrange_play_state==4&&arrange_prepare_export);unsigned before_export=render_calls;prepare_pending=0;arrange_play_tick();assert(arrange_export_pending&&!arrange_play_state&&render_calls==before_export+1);assert(atomic_load(&export_menu_active)&&!atomic_load(&arrangement_active));press_record(B1,0);assert(!atomic_load(&export_menu_active));arrange_export_quiet=now_ms()-1000;song_ui_tick();assert(!arrange_export_pending&&atomic_load(&arrangement_active)&&step_count==3);
 puts("PASS Song Shift+B1 Export: asynchronous preparation, B1 Cancel restores native backing steps and returns directly to Arrange, no sequential Song screen");
 atomic_store(&export_menu_active,0);arrange_open();missing_record_audio=1;assert(!arrange_export_begin()&&!arrange_export_pending&&!arrange_play_state&&arrange_saved_count==-1);unsigned old_pad=finished.pads[0];occupied&=~(1u<<old_pad);arrange_cursor=5760;arrange_row=1;arrange_play_forward_until=0;press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,1);assert(busy_record);for(unsigned i=0;i<3;++i)if(captured.row[i].enabled)assert(captured.row[i].pad!=old_pad);sample_record_native_cancel();for(unsigned i=0;i<2000&&sample_record_state()!=SAMPLE_RECORD_ERROR;++i)usleep(1000);sample_record_release(0);arrange_play_stop(0);arrange_record_take=0;
 /* Direct Synth MIDI: real UI arm/play, values into one Pattern transaction, no WAV backend call. */
 sample_record_arrange_close();tr=2;pt_reset();arrange_epoch=pt_epoch();pt_expect_epoch(pt_epoch());arrange_open();tick_record=0;arrange_loop=0;arrange_play_looping=0;arrange_play_forward_until=0;
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);
 assert(sample_record_ui_button_at(B2,1,1));sample_record_ui_button_at(B2,0,1); /* routes */
 assert(sample_record_ui_button_at(0x6f,1,1));sample_record_ui_button_at(0x6f,0,1); /* enable Synth MIDI */
 sample_record_ui_control(0x64,1,0);assert(sample_record_ui_button_at(0x6f,1,1));sample_record_ui_button_at(0x6f,0,1); /* Mic off */
 /* Synth route K2 offers Off and straight/triplet recording grids. */
 sample_record_ui_control(0x64,127,0);assert(sample_record_ui_midi_grid()==0);
 sample_record_ui_control(0x11,127,0);assert(sample_record_ui_midi_grid()==80);
 sample_record_ui_control(0x11,64,0);assert(sample_record_ui_midi_grid()==240);
 sample_record_ui_arrange_visible(0);assert(!sample_record_ui_reset(1,0)&&sample_record_ui_midi_grid()==240);
 sample_record_ui_arrange_visible(1);assert(sample_record_ui_reset(1,0)&&sample_record_ui_midi_grid()==0);
 sample_record_ui_control(0x11,64,0);assert(sample_record_ui_midi_grid()==240);
 press_record(B1,0);assert(sample_record_ui_midi_only());
 /* Settings has a sixth MIDI-only row, committed with DATA. */
 press_record(B2,0);for(unsigned i=0;i<8;++i)sample_record_ui_control(0x64,1,0);
 press_record(0x6f,0);sample_record_ui_control(0x64,1,0);assert(sample_record_ui_midi_grid()==240);
 press_record(0x6f,0);assert(sample_record_ui_midi_grid()==160);
 press_record(0x6f,0);sample_record_ui_control(0x64,127,0);press_record(0x6f,0);assert(sample_record_ui_midi_grid()==240);
 fixture_external_ref=42;
 paint(screen_obj,(void*)0x10);press_record(B2,0);unsigned before_midi=native_starts;
 press_record(0x50,0);assert(sample_record_ui_armed());press_record(0x52,0);assert(song_ui_arrange_midi_status(NULL)==1&&!busy_record&&native_starts==before_midi);
 arrange_play_ready_at=0;arrange_play_tick();arrange_midi_tick();assert(tr==3&&song_ui_arrange_midi_status(NULL)==2&&sample_record_ui_minimized()&&arrange_midi.grid==240);
 uint64_t midi_store_before=pt_serial();assert(arrange_lane_track_count(0)==1);
 struct step_event midi={0};midi.type=3;midi.data[32]=15;midi.data[34]=100;float velocity=.75f;memcpy(midi.data,&velocity,4);
 tick_record=490;assert(song_ui_arrange_midi_input(0,&midi));arrange_midi_tick();paint(screen_obj,(void*)0x10);int first_midi_width=preview_record_width;tick_record=970;assert(song_ui_arrange_midi_input(1,&midi));
 assert(pt_serial()==midi_store_before&&arrange_midi.events[0].time==490);arrange_midi_tick();
 unsigned old_preview_clips=preview_clips;paint(screen_obj,(void*)0x10);assert(preview_clips==old_preview_clips+1&&preview_record_width>first_midi_width&&pt_serial()==midi_store_before);
 tick_record=1450;assert(song_ui_arrange_midi_input(0,NULL));tick_record=1930;assert(song_ui_arrange_midi_input(1,NULL));tick_record=2400;
 atomic_store(&arrangement_editor,1); /* Stop must beat the block editor and recorder visibility. */
 press_record(0x51,0);assert(!song_ui_arrange_midi_status(NULL)&&native_starts==before_midi&&!busy_record&&tr==2&&!arrange_play_state);
 atomic_store(&arrangement_editor,0);
 assert(pt_arr_info(&a)&&a.clips==1&&a.tracks==1);assert(pt_arr_clip_at(0,&c)&&!c.audio&&c.start==0&&c.length==2400);
 struct pt_track_instrument played_sound;assert(pt_arr_clip_instrument(c.id,&played_sound));
 assert(played_sound.synth&&played_sound.id==fixture_bound_id&&fixture_bound_ref==42&&fixture_bind_calls==1);
 fixture_external_ref=0;
 int mi=pt_pattern_index(c.pattern);struct pr_note recorded[2];assert(mi>=0&&pt_notes((unsigned)mi,recorded,2,NULL)==2);
 assert(recorded[0].event.time==480&&recorded[1].event.time==960);int64_t gate;memcpy(&gate,recorded[0].event.data+24,8);assert(gate==960);
 assert(!memcmp(recorded[0].event.data,&velocity,4));assert(pt_history(-1));assert(pt_arr_info(&a)&&!a.clips&&!pt_count());assert(pt_history(1));assert(pt_arr_info(&a)&&a.clips==1);
 assert(pt_arr_clip_instrument(c.id,&played_sound)&&played_sound.id==fixture_bound_id);
 tr=2;arrange_play_stop(0);puts("PASS direct Synth MIDI Arrange: real Record/Play/Stop UI, quantized overlapping starts with unchanged velocity/durations, growing UI preview without Store writes, Pattern block (not audio), zero WAV starts, one Undo/Redo transaction");
 arrange_play_state=2;tr=3;tick_record=0;assert(arrange_midi_start(0));assert(arrange_midi_lane>=1&&!arrange_midi_track);tick_record=240;assert(song_ui_arrange_midi_input(0,&midi));tick_record=480;assert(song_ui_arrange_midi_input(0,NULL));tick_record=960;arrange_midi_finish();assert(pt_arr_info(&a)&&a.clips==2&&a.tracks==2);arrange_play_state=0;tr=2;puts("PASS repeated MIDI take retargets occupied lane and commits on a free track");
 begin_fault_take();pt_reset();arrange_midi_instrument.id=0;arrange_epoch=pt_epoch();am_arrange_midi_begin(&arrange_midi,0,pt_epoch());arrange_midi.active=0;atomic_store(&arrange_midi_phase,1);arrange_play_state=1;tr=2;arrange_midi_buffer_count=0;arrange_midi_early_keys=0;
 assert(song_ui_arrange_midi_input(0,&midi));assert(song_ui_arrange_midi_input(0,NULL));assert(!arrange_midi.count&&arrange_midi_buffer_count==2);
 arrange_play_state=2;tr=3;tick_record=0;arrange_midi_tick();assert(arrange_midi.count==1&&arrange_midi.events[0].time==0&&!arrange_midi.held[0]);
 tick_record=480;arrange_midi_finish();assert(pt_count()==1);puts("PASS first MIDI tap before native Play readiness survives at tick zero with positive duration");
 begin_fault_take();pt_reset();arrange_midi_instrument.id=0;arrange_epoch=pt_epoch();am_arrange_midi_begin(&arrange_midi,0,pt_epoch());arrange_midi.active=0;atomic_store(&arrange_midi_phase,1);arrange_play_state=1;tr=2;arrange_midi_buffer_count=0;arrange_midi_early_keys=0;arrange_midi_early_gates=0;
 assert(song_ui_arrange_midi_input_at(0,&midi,1000));assert(song_ui_arrange_midi_input_at(0,NULL,1100));arrange_play_state=2;tr=3;tick_record=0;arrange_midi_tick();memcpy(&gate,arrange_midi.events[0].data+24,8);assert(gate==192&&arrange_midi.events[0].time==0);
 tick_record=480;arrange_midi_finish();assert(pt_count()==1);puts("PASS first short tap preserves hardware-capture duration when UI events arrive together");
 pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_play_state=0;arrange_play_forward_until=0;arrange_open();sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(record_count_in_arrange_set(1));
 press_record(0x50,0);press_record(0x52,0);arrange_play_ready_at=0;arrange_play_tick();assert(arrange_play_state==1&&record_count_in_active()==RCI_ARRANGE&&record_count_in_left()==4);
 assert(song_ui_arrange_midi_input(0,&midi));assert(song_ui_arrange_midi_input(0,NULL));assert(!arrange_midi.count);count_wall+=2000;arrange_play_tick();assert(arrange_play_state==2);tick_record=0;
 assert(song_ui_arrange_midi_input(0,&midi));assert(arrange_midi.count==1&&arrange_midi.events[0].time==0&&!record_count_in_active());tick_record=480;assert(song_ui_arrange_midi_input(0,NULL));press_record(0x51,0);assert(pt_count()==1);tr=2;arrange_play_stop(0);assert(record_count_in_arrange_set(0));
 puts("PASS real Arrange count-in: no Play before four beats, pre-count taps excluded, first downbeat captured before UI timer, Stop commits");
 /* The native transport acknowledges Play asynchronously on hardware. A short
  * first pad tap after the count-in must survive before that acknowledgement. */
 pt_reset();arrange_epoch=pt_epoch();tr=2;arrange_play_state=0;arrange_play_forward_until=0;arrange_open();sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);assert(record_count_in_arrange_set(1));
 press_record(0x50,0);press_record(0x52,0);arrange_play_ready_at=0;arrange_play_tick();assert(record_count_in_active()==RCI_ARRANGE);count_wall+=2000;
 defer_play_clock=1;arrange_play_tick();defer_play_clock=0;assert(arrange_play_state==2&&tr==2);
 assert(song_ui_arrange_midi_input_at(0,&midi,2000));assert(song_ui_arrange_midi_input_at(0,NULL,2100));
 tr=3;tick_record=0;arrange_midi_tick();assert(arrange_midi.count==1&&!arrange_midi.held[0]&&arrange_midi.events[0].time==0);
 memcpy(&gate,arrange_midi.events[0].data+24,8);assert(gate==192);
 tick_record=480;arrange_midi_finish();tr=2;arrange_play_stop(0);assert(record_count_in_arrange_set(0));
 puts("PASS short first MIDI tap after count-in survives delayed native Play acknowledgement");
 begin_fault_take();tick_record=720;arrange_midi_tick();assert(arrange_midi.fault);arrange_midi_finish();assert(!pt_count()&&!song_ui_arrange_midi_status(NULL));
 begin_fault_take();tick_record=-1;arrange_midi_tick();assert(arrange_midi.fault);arrange_midi_finish();assert(!pt_count());
 /* Stop must also detect a clock failure before the next timer callback. */
 begin_fault_take();tick_record=-1;arrange_midi_finish();assert(arrange_midi.fault&&!pt_count());
 /* Input can recover before Stop; its fault serial must still reject the partial take. */
 begin_fault_take();++midi_input_faults;arrange_midi_finish();assert(arrange_midi.fault&&!pt_count());
 /* A fault from an earlier take must not poison a fresh, valid recording. */
 begin_fault_take();arrange_midi_finish();assert(!arrange_midi.fault&&pt_count()==1);
 /* The native clock is allowed to clear on an ordinary transport Stop. */
 begin_fault_take();tr=2;tick_record=0;arrange_midi_tick();assert(!arrange_midi.fault&&pt_count()==1&&!song_ui_arrange_midi_status(NULL));arrange_play_state=0;
 puts("PASS Arrange MIDI failure lifecycle: running-clock rollback/loss rejected on tick and direct Stop, sticky input loss rejects partial take, fresh take recovers, normal native Stop still saves");
 begin_fault_take();arrange_midi_external=43;fixture_bind_fail=1;arrange_midi_finish();
 assert(!pt_count());assert(pt_arr_info(&a)&&!a.clips);fixture_bind_fail=0;arrange_midi_external=0;
 puts("PASS played external instrument is bound to new MIDI block, survives Store Undo/Redo; binding failure rolls back the new block");
 check_pads_record();
 check_overdub_record();
 check_loop_record();check_song_loop_range();check_song_audio_loop();
 fixture_external_ref=44;unsigned binds_before_joint=fixture_bind_calls;check_joint_record();assert(fixture_bind_calls>=binds_before_joint+2);fixture_external_ref=0;
 puts("PASS joint audio+MIDI records bind the played external instrument");
 check_recorder_track_delete();
 /* Pending PCM work must retry; a terminal failure is surfaced once; a later edit may recover. */
 arrange_play_state=2;arrange_record_take=arrange_midi_audio=0;atomic_store(&arrange_midi_phase,0);arrange_live_failed_serial=arrange_live_retry_after=0;
 arrange_live_serial=pt_serial()-1;uint64_t before_live=arrange_live_serial;live_render_result=-3;unsigned live_before=live_render_calls;
 arrange_live_update();assert(live_render_calls==live_before+1&&arrange_live_serial==before_live&&!arrange_live_failed_serial);
 arrange_live_update();assert(live_render_calls==live_before+1); /* bounded retry, not every UI tick */
 arrange_live_retry_after=0;live_render_result=-1;arrange_live_update();assert(arrange_live_failed_serial==pt_serial()&&arrange_live_serial==before_live);
 live_before=live_render_calls;arrange_live_update();assert(live_render_calls==live_before);
 uint64_t retry_track=0;assert(pt_arr_add_track("Live retry",&retry_track));live_render_result=0;arrange_live_retry_after=0;arrange_live_update();assert(arrange_live_serial==pt_serial()&&!arrange_live_failed_serial);
 live_before=live_render_calls;arrange_record_take=1;arrange_live_retry_after=0;arrange_live_update();assert(live_render_calls==live_before);arrange_record_take=0;arrange_play_state=0;
 puts("PASS live update lifecycle: pending render retries with a bound, terminal failure preserves old receipt and reports once, new edit recovers, recording defers publication");
 /* Shift+Play is explicitly from the selection cursor, even after a previous
  * playback stopped at a different position. Plain Play still starts at zero. */
 sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);tr=2;arrange_close();pt_reset();pt_expect_epoch(0);
 uint64_t cursor_block=0;assert(pt_arr_new_pattern(0,0,0,7680,&cursor_block));arrange_open();arrange_play_forward_until=0;
 arrange_cursor=1920;press_record(0x52,1);assert(arrange_play_state==1&&arrange_play_from==1920&&requested_render_from==1920);
 arrange_play_ready_at=0;arrange_play_tick();assert(arrange_play_state==2&&tr==3);
 tick_record=480;arrange_play_tick();tr=2;arrange_play_tick();assert(!arrange_play_state);
 arrange_cursor=3840;arrange_play_forward_until=0;press_record(0x52,1);assert(arrange_play_state==1&&arrange_play_from==3840&&requested_render_from==3840);
 arrange_play_stop(0);arrange_play_forward_until=0;press_record(0x52,0);assert(arrange_play_state==1&&!arrange_play_from&&!requested_render_from);
 arrange_play_stop(0);
 cursor_editor_active=1;atomic_store(&arrangement_editor,1);arrange_editor_clip=cursor_block;cursor_editor_song=5280;arrange_cursor=2400;arrange_play_forward_until=0;
 press_record(0x52,1);assert(arrange_play_state==1&&arrange_play_from==5280&&requested_render_from==5280);
 arrange_play_stop(0);cursor_editor_active=0;atomic_store(&arrangement_editor,0);
 puts("PASS Arrange Continue: Shift+Play uses the selection cursor before and after Stop; moving the cursor overrides previous playback, plain Play starts at zero");
 check_loop_continue();
 /* The retained Recorder must never own controls of the visible Piano Roll. */
 for(unsigned mini=0;mini<2;++mini){
  sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);sample_record_ui_minimize((int)mini);
  cursor_editor_active=editor_input_probe=1;atomic_store(&arrangement_editor,1);arrange_editor_clip=cursor_block;
  unsigned downs=editor_button_down,ups=editor_button_up,pads=editor_pad;uint64_t before=pt_serial();
  unsigned wd=editor_write_down,wu=editor_write_up;press_record(0x49,0);assert(editor_write_down==wd+1&&editor_write_up==wu+1);
  unsigned char event[16]={0};event[8]=0x0b;event[9]=1;assert(song_ui_owns(PHONE_BUTTON,0x0b,0,1)&&song_ui_button(event,0));
  assert(arrange_control(0x14,127,0)&&editor_fader==127&&editor_button_down==downs+1);
  song_ui_pattern_pad_velocity(1,0,83,song_ui_ticket());assert(editor_pad==pads+1);
  event[9]=0;assert(song_ui_button(event,0)&&editor_button_up==ups+1&&pt_serial()==before);
  cursor_editor_active=editor_input_probe=0;atomic_store(&arrangement_editor,0);sample_record_arrange_close();
 }
 puts("PASS Piano Roll priority over retained Recorder: Note Repeat Down/Up, vertical fader and pad input reach the editor with open or minimized recorder; no accidental route changes");
 sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);select_pads_source(1);keys_enabled=pad_keys_enabled=1;
 assert(sample_record_ui_pads_source()&&sample_record_ui_pad_keys_mode()&&!sample_record_ui_keys_mode());
 press_record(0x6f,1);assert(!sample_record_ui_pads_requested()&&sample_record_ui_pads_source()&&sample_record_ui_pad_keys_mode()&&!sample_record_ui_keys_mode());
 assert(arrange_control(0x12,83,0)&&pad_keys_value==83);sample_record_ui_minimize(1);
 assert(arrange_control(0x12,91,0)&&pad_keys_value==83&&song_ui_arrange_lane());sample_record_arrange_close();
 assert(arrange_control(0x12,99,0)&&pad_keys_value==99);keys_enabled=pad_keys_enabled=0;
 puts("PASS Sample 16 Levels K routing: open/minimized/closed Recorder, disabled MIDI row retains Pads source, stale Synth keyboard cannot steal sample controls");
 check_arrange_mixer_transport();
 check_record_capacity();
 check_record_auto();
 check_block_edit_ui();check_track_record();
 check_record_levels();
 check_audio_over_midi();
 check_tempo_ui();
 fixture_external_ref=45;unsigned binds_before_loop=fixture_bind_calls;check_one_pass_midi();assert(fixture_bind_calls>binds_before_loop);fixture_external_ref=0;
 check_one_pass_audio();
 arrange_play_stop(0);sample_record_arrange_close();tr=2;arrange_open();
 arrange_own=1;arrange_own_receipt=pt_serial();arrange_play_state=2;arrange_play_from=arrange_play_to=0;arrange_play_end=28800;independent_status=2;independent_frame=4096;
 int own_ops=ops;arrange_play_tick();assert(arrange_own_painted_frame==4096);
 struct am_arrange_transport_view own_view;assert(song_ui_arrange_transport_read(&own_view)&&own_view.position==9600&&own_view.flags==3&&tr==2);
 independent_frame=8192;arrange_play_tick();assert(arrange_own_painted_frame==8192);
 assert(!sample_record_ui_arranging());press_record(0x51,0);assert(independent_stops==1&&arrange_play_state==3&&tr==2&&ops==own_ops);
 arrange_play_tick();assert(!arrange_own&&!arrange_play_state);
 // Exit to Sample/Seq: keep the song, claim Stop globally and serialize Play.
 atomic_store(&shown,0);mixer_transport_context=0;arrange_own=1;arrange_own_receipt=pt_serial();arrange_play_state=2;independent_status=2;arrange_global_tick();
 unsigned char navigation_stop[16]={0};navigation_stop[8]=0x51;navigation_stop[9]=1;
 uint64_t navigation_ticket=song_ui_ticket();assert(song_ui_owns(PHONE_BUTTON,0x51,0,1));atomic_fetch_add(&input_epoch,1);
 assert(song_ui_button_ticket(navigation_stop,0,navigation_ticket)&&!independent_status);navigation_stop[9]=0;assert(song_ui_button_ticket(navigation_stop,0,navigation_ticket));arrange_play_tick();arrange_global_tick();
 arrange_own=1;arrange_own_receipt=pt_serial();arrange_play_state=2;independent_status=2;arrange_global_tick();
 unsigned starts_before=play_injections;assert(song_ui_arrange_playback());press_record(0x51,0);arrange_play_tick();arrange_global_tick();assert(!arrange_own&&!arrange_play_state&&play_injections==starts_before);
 arrange_own=1;arrange_own_receipt=pt_serial();arrange_play_state=2;independent_status=2;arrange_global_tick();handoff_test=1;
 press_record(0x52,0);assert(arrange_switch_kind==1&&arrange_play_state==3&&!native_handoff_starts);arrange_global_tick();assert(!native_handoff_starts);
 arrange_play_tick();arrange_global_tick();assert(native_handoff_starts==1&&tr==3&&!arrange_switch_kind&&!atomic_load(&arrange_transport_claim));handoff_test=0;
 // A later Arrange Play first stops green native playback, then starts its plan.
 atomic_store(&shown,1);arrange_play_forward_until=0;assert(arrange_button(0x52,0)&&arrange_switch_kind==2&&tr==2&&!arrange_play_state);arrange_global_tick();assert(arrange_play_state==1&&!arrange_switch_kind);arrange_play_stop(0);tr=2;
 puts("PASS transport ownership across Sample/Seq: exit keeps Arrange, Stop ends it, Play waits for drain before native start, returning Arrange stops green first");
 puts("PASS independent Stop input owner with recorder closed, paired release, own UI frame repaint/clock while native stopped; MIDI Stop beats block editor and saves before stopping transport");
 check_own_record();check_own_audio_loop();check_parallel_tracks();check_roll_record_live();check_arrange_workspace();assert(step_count>0);puts("PASS Arrange Record production Song/UI -> real WAV -> audio clip: minimize/expand preserves capture, real group meters/growing clip over existing structure, no Store writes while recording, Follow/Stop ownership; Record opens same window, Seq Rec arms, Shift+Play prepares Seq128, recording waits for ready, PPQ plus cursor placement, frame-derived tick length, Seq Rec ends take while playback continues; Stop saves and stops transport, restoring Song, Shift+B1 closes; native model/transport/assignment boundary fixtures");return 0;
}

#endif /* AM_RC3_RECORD_UI */

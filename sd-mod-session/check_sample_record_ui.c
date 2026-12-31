#include "src/sample_record_ui.h"
#include "src/sample_record_repeat_gate.h"
#include "src/record_count_in.h"
static uint64_t test_count_now=1000;
uint64_t record_count_in_now_ms(void){return test_count_now;}
#include "src/sample_record_native.h"
#include "src/mixer_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static struct mixer_project model;
static unsigned monitor_mode,repeat_held_test,repeat_labels;
int music_ui_repeat_held(void){return repeat_held_test!=0;}
unsigned music_ui_repeat_ticks(void){return 240;}

int rear_native_monitor(void){return (int)monitor_mode;}
int rear_native_monitor_set(unsigned mode){if(mode>2)return 0;monitor_mode=mode;return 1;}
static unsigned synth_record_mode;
unsigned am_synth_record_mode_get(void){return synth_record_mode;}
int am_synth_record_mode_set(unsigned mode){if(mode>1)return 0;synth_record_mode=mode;return 1;}
static struct sample_record_config started;
static unsigned starts,overwrite,occupied,native_busy,cancelled,done,notes,source=1,keys,waiting,pending,unready,generation=1;
static unsigned bank_probe,bank_used[8];
static unsigned choice_probe,choice_left,choice_right;
static unsigned blue,replace_text,meters,solo_text,to_seq_text,recording_text,source_markers;
static unsigned keyboard_controls,keyboard_paints;
int rear_ui_keys_control(unsigned cc,unsigned v,unsigned s){(void)v;(void)s;if(cc<0x10||cc>0x12)return 0;++keyboard_controls;return 1;}
int rear_ui_keys_reset(unsigned column,unsigned shift){(void)shift;return column<3;}
void rear_ui_keys_paint(const struct resample_painter*p){(void)p;++keyboard_paints;}
static FILE*trace;
int sample_record_mix_snapshot(struct mixer_project*p,int*wait){*p=model;*wait=(int)pending;return !unready;}
uint64_t sample_record_mix_generation(void){return generation;}
int sample_record_mix_set(unsigned id,unsigned field,float value){if(field==0)model.source[id].mix.level_db=value;else if(field==1)model.source[id].mix.pan=value;else if(field==2)model.source_output[id]=(unsigned char)value;else model.source_split=(unsigned)value;return 1;}
int rear_native_source(void){return (int)source;}
int rear_native_source_set(int value){if(native_busy)return 0;source=(unsigned)value;return 1;}
int rear_native_busy(void){return native_busy!=0;}
void rear_native_stop(void){native_busy=0;}
unsigned rear_native_bank_occupied(unsigned bank){return bank_probe?bank_used[bank]:occupied;}
uintptr_t rear_native_current_sequence(void){return 0x1234;}
unsigned rear_native_status(void){return 0;}
const char*rear_native_message(void){return "test";}
int sample_record_arrange_begin(void){return 1;}
int sample_record_native_start(const struct sample_record_config*c,unsigned mask){started=*c;++starts;overwrite=mask;native_busy=1;return 1;}
void sample_record_native_cancel(void){++cancelled;native_busy=0;}
int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*seq,unsigned*to_seq){if(!done)return 0;done=0;*count=sample_record_groups(&started,pads);*tick=123;*seq=started.sequence;*to_seq=started.to_seq;return 1;}
int step_native_insert_pad_note_at(unsigned pad,int64_t tick,uintptr_t seq){assert(pad<128&&tick==123&&seq==0x1234);++notes;return 1;}
int step_native_browser_bank(int bank){(void)bank;return 0;}
unsigned step_native_transport_playing(void){return !waiting;}
unsigned step_native_transport_state(void){return 0;}
int am_synth_keys_get(void){return (int)keys;}
static int octaves;
int rear_ui_keys_octave(int synth,int direction){
 assert(synth);octaves=direction?octaves+direction:0;return 1;
}
void source_channel_peaks(unsigned id,float peaks[2]){assert(id<4);peaks[0]=.1f;peaks[1]=.2f;}
uint32_t music_pad_rgb(unsigned pad){(void)pad;return 0xff0000;}
uint32_t music_identity_rgb(unsigned role){(void)role;return 0xff0000;}
uint32_t music_led_correct(uint32_t rgb){return rgb;}
uint32_t music_user_rgb(unsigned raw){(void)raw;return 0xff0000;}
int music_pad_colour(unsigned pad){(void)pad;return 0;}
int music_pad_lighting_mode(void){return 0;}
static void r(void*u,int x,int y,int w,int h,uint32_t colour){if(choice_probe&&colour==0xffffc247u&&w==1&&h==1&&y==68){if(x==161)++choice_left;if(x==299)++choice_right;}(void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);if(x==13&&w==6&&h==6&&colour==0xff1fd8a0u)++source_markers;if(h==3&&colour==0xff1fd8a0u)++meters;if(colour==0xff00c8ffu)++blue;if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,colour);}
static void t(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){(void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);repeat_labels+=!strcmp(s,"1/8")||!strcmp(s,"1/16")||!strcmp(s,"1/32");replace_text+=strstr(s,"Replace")!=NULL;to_seq_text+=!strncmp(s,"To Seq",6);recording_text+=!strcmp(s,"Recording");solo_text+=!strcmp(s,"Solo");if(trace)fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,colour,centre,s);}
static void button(unsigned code){assert(sample_record_ui_button(code,1));assert(sample_record_ui_button(code,0));}
static void shifted(unsigned code){assert(sample_record_ui_button_at(code,1,1));assert(sample_record_ui_button_at(code,0,1));}
/* Navigate by the visible label rather than a stale menu row number. */
static char selected_setting[40];static int selected_setting_y=-1;
static void setting_rect(void*u,int x,int y,int w,int h,uint32_t colour){r(u,x,y,w,h,colour);if(x==8&&colour==0xff283440u)selected_setting_y=y;}
static void setting_text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){t(u,s,x,y,w,h,size,colour,centre);if(x==15&&y==selected_setting_y)snprintf(selected_setting,sizeof selected_setting,"%s",s);}
static void choose_setting(const char*label){
 struct resample_painter painter={NULL,setting_rect,setting_text};
 for(unsigned i=0;i<20;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<16;++i){selected_setting[0]=0;selected_setting_y=-1;sample_record_ui_paint(&painter);if(!strcmp(selected_setting,label))return;sample_record_ui_control(0x64,1,0);}
 fprintf(stderr,"Missing recorder setting: %s\n",label);assert(0);
}
static void arrange_enable_all(void){
 for(unsigned i=0;i<5;++i)sample_record_ui_control(0x64,127,0);
 for(unsigned i=0;i<3;++i){struct sample_record_arrange_preview p;sample_record_ui_preview(&p);unsigned sources=0;for(unsigned g=0;g<p.count;++g)sources|=p.group[g].sources;
  if(!(sources&(1u<<(i?i+1:0))))shifted(0x6f);
  if(i<2)sample_record_ui_control(0x64,1,0);
 }
}
static uint64_t reserved_pads[2];
int pt_arr_audio_reserved(uint64_t out[2]){out[0]=reserved_pads[0];out[1]=reserved_pads[1];return 1;}
static void finish_fixture(void){native_busy=0;done=1;sample_record_ui_tick(1);}
int main(int argc,char**argv){
 record_count_in_set(0); /* fixtures start without Count-in; default is 1 bar */
 assert(argc==2);(void)argv;mixer_defaults(&model);pending=1;sample_record_ui_tick(1);sample_record_ui_control(0x12,127,0);pending=0;sample_record_ui_tick(1);
 /* Physical source rows toggle with plain DATA; no Shift dependency. */
 for(unsigned i=0;i<4;++i){sample_record_ui_control(0x64,127,0);}
 sample_record_ui_control(0x64,1,0);
 struct resample_painter source_painter={NULL,r,t};source_markers=0;sample_record_ui_paint(&source_painter);unsigned enabled_markers=source_markers;assert(enabled_markers);
 button(0x6f);source_markers=0;sample_record_ui_paint(&source_painter);assert(source_markers+1==enabled_markers);button(0x6f);source_markers=0;sample_record_ui_paint(&source_painter);assert(source_markers==enabled_markers);for(unsigned i=0;i<4;++i)sample_record_ui_control(0x64,127,0);
 /* Button starts with Auto, and never reuses occupied or Arrange-reserved pads. */
 occupied=3;reserved_pads[0]=1u<<2;button(0x0e);assert(starts==1&&started.row[1].pad==3);finish_fixture();
 /* Exercise Settings through the real encoder, including draft cancellation. */
 struct resample_painter choice_painter={NULL,r,t};button(0x0c);button(0x6f);choice_probe=1;
 choice_left=choice_right=0;sample_record_ui_paint(&choice_painter);assert(choice_left==1&&choice_right==1);
 sample_record_ui_control(0x64,127,0);choice_left=choice_right=0;sample_record_ui_paint(&choice_painter);assert(!choice_left&&choice_right==1);
 sample_record_ui_control(0x64,2,0);choice_left=choice_right=0;sample_record_ui_paint(&choice_painter);assert(choice_left==1&&!choice_right);
 sample_record_ui_control(0x64,127,0);button(0x6f);button(0x0c);choice_probe=0;
 puts("PASS Recorder choice arrows follow real encoder: first/right, middle/both, last/left");
 /* Enable split inputs and Synth using the real staged settings. */
 button(0x0c);choose_setting("Input mode");button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_tick(1);
 sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);button(0x0c);assert(sample_record_ui_synth_enabled()&&model.source_split);
 sample_record_ui_tick(0);sample_record_ui_tick(1);
 /* MIDI adds a virtual Synth route row. Leaving that page must clamp the row before a pad press. */
 synth_record_mode=0;sample_record_ui_tick(1);shifted(0x0d);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x64,1,0);button(0x0c);sample_record_ui_pad(6,1);synth_record_mode=1;sample_record_ui_tick(1);
 sample_record_ui_tick(0);sample_record_ui_tick(1);shifted(0x0d);
 sample_record_ui_control(0x10,30,0);sample_record_ui_tick(1);assert(model.source_output[0]==2);
 sample_record_ui_control(0x11,127,0);sample_record_ui_control(0x12,0,0);assert(strstr(sample_record_ui_notice(),"occupied"));
 sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x10,75,0);sample_record_ui_tick(1);assert(model.source_output[2]==5);
 sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,3,0); /* Manual later row is reserved before Auto chooses. */
 struct resample_painter painter={NULL,r,t};sample_record_ui_paint(&painter);button(0x0e);
 assert(starts==2&&started.tap==SAMPLE_RECORD_TRACK_FX&&started.row[0].pad==4&&started.row[1].pad==5&&started.row[2].pad==3&&started.row[0].output==2&&started.row[1].output==5);
 sample_record_ui_control(0x10,0,0);assert(strstr(sample_record_ui_notice(),"Finish recording"));sample_record_ui_paint(&painter);assert(model.source_output[3]==0);finish_fixture();
 /* Auto reset and shared pads sum the sources once into the chosen destination. */
 sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x12,7,0);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,7,0);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,7,0);button(0x0e);assert(sample_record_groups(&started,(unsigned[3]){0})==1);finish_fixture();
 sample_record_ui_reset(2,0);button(0x0c);sample_record_ui_tick(0);sample_record_ui_tick(1);
 /* Arrange: pads independent of lanes; reject occupied/reserved pads and cross-lane pad aliasing. */
 synth_record_mode=1;sample_record_ui_arrange(1,0,2);sample_record_ui_tick(1);shifted(0x0d);sample_record_ui_control(0x12,2,1);assert(strstr(sample_record_ui_notice(),"occupied"));
 sample_record_ui_control(0x12,12,1);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,12,1);unsigned before=starts;assert(!sample_record_ui_start_take()&&starts==before&&strstr(sample_record_ui_notice(),"Separate"));
 sample_record_ui_reset(2,1);assert(sample_record_ui_start_take());assert(started.row[0].pad==12&&started.row[1].pad!=12&&started.row[2].pad!=12&&started.to_arrange);sample_record_ui_paint(&painter);native_busy=0;sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);
 /* Explicit Auto Arm needs a deliberate B3 press and waits for input. */
 sample_record_ui_tick(1);sample_record_ui_control(0x12,0,0);before=starts;sample_record_ui_tick(1);assert(starts==before);button(0x0e);sample_record_ui_tick(1);assert(starts==before+1&&started.threshold>0);native_busy=0;
 /* A committed MIDI mode is authoritative even before the next UI tick refreshes the old Audio cache. */
 sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);shifted(0x0d);
 for(unsigned k=0;k<3;++k)sample_record_ui_control(0x64,127,0);
 sample_record_ui_control(0x64,1,0);shifted(0x6f);sample_record_ui_control(0x64,1,0);shifted(0x6f);
 synth_record_mode=0;before=starts;assert(!sample_record_ui_start_take()&&starts==before&&strstr(sample_record_ui_notice(),"MIDI"));
 /* Native Sample/Seq entry must release an idle Arrange owner, even minimized.
  * A live take keeps its capture context and cannot become a To Seq pad take. */
 sample_record_ui_minimize(1);sample_record_ui_arrange_visible(0);
 native_busy=1;unsigned old_cancelled=cancelled;
 assert(!sample_record_ui_sample_open()&&sample_record_ui_arranging()&&cancelled==old_cancelled);
 native_busy=0;assert(sample_record_ui_sample_open()&&!sample_record_ui_arranging());
 sample_record_ui_tick(1);assert(sample_record_ui_owns(1,0x10)&&sample_record_ui_owns(2,0x0d));
 to_seq_text=0;sample_record_ui_paint(&painter);assert(to_seq_text);
 for(unsigned i=0;i<4;++i){sample_record_ui_arrange(1,0,2);sample_record_ui_tick(1);if(i&1)sample_record_ui_minimize(1);assert(sample_record_ui_sample_open());sample_record_ui_tick(1);assert(!sample_record_ui_arranging()&&sample_record_ui_owns(2,0x0c));}
 for(unsigned arrange=0;arrange<2;++arrange){sample_record_ui_arrange((int)arrange,0,2);sample_record_ui_tick(1);keys=1;unsigned controls=keyboard_controls,paints=keyboard_paints;struct mixer_project unchanged=model;
  if(!arrange){
   sample_record_ui_tick(1);button(0x36);assert(octaves==1);
   assert(sample_record_ui_button(0x36,1)&&sample_record_ui_button(0x37,1)&&!octaves);
   assert(sample_record_ui_button(0x36,0)&&sample_record_ui_button(0x37,0));
   assert(!sample_record_ui_button_at(0x37,1,1)&&!sample_record_ui_button_at(0x37,0,1));
   puts("PASS Sample Record octave keys and paired reset");
  }
  assert(sample_record_ui_control(0x10,127,0)&&sample_record_ui_control(0x11,64,1)&&sample_record_ui_control(0x12,12,0));
  sample_record_ui_paint(&painter);assert(keyboard_controls==controls+3&&keyboard_paints==paints+1&&!memcmp(&model,&unchanged,sizeof model));assert(sample_record_ui_reset(0,0));keys=0;}
 /* The real Settings selector controls actual audio allocation, not only the preview. */
 native_busy=0;synth_record_mode=1;model.source_split=1;sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);sample_record_ui_arrange(1,0,2);sample_record_ui_tick(1);
 arrange_enable_all();
 bank_probe=1;bank_used[0]=65535;bank_used[2]=32767;bank_used[3]=65531;reserved_pads[0]=reserved_pads[1]=0;
 button(0x0d);choose_setting("Record bank");button(0x6f);
 for(unsigned i=0;i<3;++i)sample_record_ui_control(0x64,1,0);
 button(0x6f);sample_record_ui_paint(&painter);button(0x0d);
 assert(sample_record_ui_start_take()&&started.row[0].enabled&&started.row[1].enabled&&started.row[2].enabled);
 assert(started.row[0].pad==47&&started.row[1].pad==50&&started.row[2].pad==64&&!overwrite);
 for(unsigned i=0;i<3;++i)bank_used[started.row[i].pad/16]|=1u<<(started.row[i].pad%16);
 native_busy=0;assert(sample_record_ui_start_take()&&started.row[0].pad==65&&started.row[1].pad==66&&started.row[2].pad==67);
 native_busy=0;shifted(0x0d);for(unsigned i=0;i<3;++i)sample_record_ui_control(0x64,127,0);
 sample_record_ui_control(0x12,21,1);assert(sample_record_ui_start_take()&&started.row[0].pad==21);
 native_busy=0;assert(sample_record_ui_reset(2,1));
 for(unsigned i=0;i<8;++i)bank_used[i]=65535;
 bank_used[1]&=~(7u<<7);before=starts;assert(!sample_record_ui_start_take()&&starts==before&&strstr(sample_record_ui_notice(),"free"));
 puts("PASS Arrange Record bank: actual Settings C onward -> C16/D03/E01, occupied/reserved pads skipped, subsequent takes advance, explicit B06 wins, lower banks untouched and no free onward pads refuses without overwrite");
 native_busy=0;bank_probe=0;occupied=0;reserved_pads[0]=reserved_pads[1]=0;button(0x0c); /* leave Routes */
 button(0x0d);choose_setting("Input mode");button(0x6f);
 for(unsigned i=0;i<5;++i){sample_record_ui_control(0x64,1,0);}button(0x6f);sample_record_ui_tick(1);button(0x0d);
 for(unsigned i=0;i<5;++i){sample_record_ui_control(0x64,127,0);}shifted(0x6f); /* disable Synth Audio */
 sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,64,0);
 assert(sample_record_ui_start_take()&&started.row[1].enabled&&started.row[2].enabled&&!started.row[0].enabled&&started.row[1].source==2&&started.row[2].source==3&&started.row[1].pad==started.row[2].pad);
 native_busy=0;shifted(0x0d);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,51,1);assert(sample_record_ui_start_take()&&started.row[1].pad==51&&started.row[2].pad==51);
 native_busy=0;button(0x0c);button(0x0d);choose_setting("Input mode");button(0x6f);sample_record_ui_control(0x64,127,0);button(0x6f);sample_record_ui_tick(1);button(0x0d);
 assert(sample_record_ui_start_take()&&started.row[1].pad!=started.row[2].pad);
 puts("PASS Arrange L+R Mix selector: two physical sources share one WAV destination; K3 track and manual pad changes from either row stay linked; Split restores separate targets");
 native_busy=0;sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);sample_record_ui_arrange(1,0,1);sample_record_ui_tick(1);
 button(0x0d);choose_setting("Monitor");
 monitor_mode=0;button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);assert(monitor_mode==1);
 button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);assert(monitor_mode==2);
 button(0x6f);sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x64,127,0);button(0x6f);assert(monitor_mode==0);
 sample_record_ui_paint(&choice_painter);
 puts("PASS Arrange monitor setting: real Settings navigation and staged DATA editing select Off/Auto/On without changing audio routes");
 sample_record_ui_arrange(0,0,0);sample_record_ui_tick(1);assert(sample_record_ui_active()&&!sample_record_ui_arranging());
 unsigned repeat_pair=0;assert(am_sample_record_repeat_gate(&repeat_pair,0x0b,1,1)&&repeat_pair);
 assert(am_sample_record_repeat_gate(&repeat_pair,0x0b,1,0)&&am_sample_record_repeat_gate(&repeat_pair,0x0b,0,0)&&!repeat_pair);
 assert(!am_sample_record_repeat_gate(&repeat_pair,0x0b,1,0)&&!am_sample_record_repeat_gate(&repeat_pair,0x0b,0,1));
 assert(sample_record_ui_owns(2,0x0b)&&sample_record_ui_button_at(0x0b,1,0));sample_record_ui_tick(1);
 assert(sample_record_ui_button_at(0x0b,0,0)&&sample_record_ui_active());
 repeat_held_test=1;repeat_labels=0;sample_record_ui_paint(&painter);assert(repeat_labels==3);
 repeat_held_test=0;repeat_labels=0;sample_record_ui_paint(&painter);assert(!repeat_labels);
 puts("PASS recorder Repeat toolbar: host hold paints 1/8, 1/16 and 1/32 on the custom Sample Record screen; release removes it");
 puts("PASS Sample Record Note Repeat paired hold: Sample capture UI retains ownership and never forwards to stock screen");
 sample_record_ui_arrange(0,0,0);sample_record_ui_tick(0);native_busy=0;done=0;
 bank_probe=1;for(unsigned i=0;i<8;++i)bank_used[i]=65535;bank_used[1]&=~(1u<<2);
 unsigned before_audio=starts,before_notes=notes,previous_to_seq=sample_record_ui_to_seq();
 assert(sample_record_ui_mixer_record(0)&&sample_record_ui_mixer_capturing()&&starts==before_audio+1);
 assert(started.row[0].enabled&&started.row[0].source==0&&started.row[0].pad==18&&!started.row[1].enabled&&!started.row[2].enabled);
 assert(started.to_seq&&started.sequence==0x1234&&started.threshold>0&&started.tap==SAMPLE_RECORD_SOURCE_FX);
 sample_record_ui_tick(0);assert(native_busy&&sample_record_ui_mixer_capturing());
 assert(sample_record_ui_mixer_record(1)&&!native_busy);done=1;sample_record_ui_tick(0);
 assert(!sample_record_ui_mixer_capturing()&&notes==before_notes+1&&sample_record_ui_to_seq()==previous_to_seq);
 bank_used[1]=65535;before_audio=starts;assert(!sample_record_ui_mixer_record(0)&&starts==before_audio&&!sample_record_ui_mixer_capturing());
 assert(strstr(sample_record_ui_notice(),"No free"));assert(!sample_record_ui_mixer_record(1));bank_probe=0;
 puts("PASS Mixer Synth Audio: first free across A-H, source-only FX, To Seq result once, hidden recorder retained, Stop saves, full project refuses overwrite");
 puts("PASS Sample/Arrange routing: shared Mixer outputs, Dry/Source FX/Track FX, per-source Auto/manual pads, occupied and Arrange-reference exclusion, manual reservations before Auto, shared-pad sum, cross-lane conflict refusal, frozen routes during capture, deliberate Auto arm; bounded painter");return 0;
}

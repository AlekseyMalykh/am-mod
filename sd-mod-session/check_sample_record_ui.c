#include "src/sample_record_ui.h"
#include "src/sample_record_native.h"
#include "src/mixer_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static struct mixer_project model;
static struct sample_record_config started;
static unsigned starts,overwrite,occupied,native_busy,cancelled,done,notes,source=1,keys,waiting,pending,unready,generation=1;
static unsigned blue,replace_text,meters,solo_text,to_seq_text,recording_text;
static FILE*trace;
int sample_record_mix_snapshot(struct mixer_project*p,int*wait){*p=model;*wait=(int)pending;return !unready;}
uint64_t sample_record_mix_generation(void){return generation;}
int sample_record_mix_set(unsigned id,unsigned field,float value){if(field==0)model.source[id].mix.level_db=value;else if(field==1)model.source[id].mix.pan=value;else if(field==2)model.source_output[id]=(unsigned char)value;else model.source_split=(unsigned)value;return 1;}
int rear_native_source(void){return (int)source;}
int rear_native_source_set(int value){if(native_busy)return 0;source=(unsigned)value;return 1;}
int rear_native_busy(void){return native_busy!=0;}
void rear_native_stop(void){native_busy=0;}
unsigned rear_native_bank_occupied(unsigned bank){(void)bank;return occupied;}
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
int am_synth_keys_get(void){return (int)keys;}
void source_channel_peaks(unsigned id,float peaks[2]){assert(id<4);peaks[0]=.1f;peaks[1]=.2f;}
uint32_t music_pad_rgb(unsigned pad){(void)pad;return 0xff0000;}
uint32_t music_identity_rgb(unsigned role){(void)role;return 0xff0000;}
uint32_t music_led_correct(uint32_t rgb){return rgb;}
uint32_t music_user_rgb(unsigned raw){(void)raw;return 0xff0000;}
int music_pad_colour(unsigned pad){(void)pad;return 0;}
int music_pad_lighting_mode(void){return 0;}
static void r(void*u,int x,int y,int w,int h,uint32_t colour){(void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);if(h==3&&colour==0xff1fd8a0u)++meters;if(colour==0xff00c8ffu)++blue;if(trace)fprintf(trace,"R %d %d %d %d %08x\n",x,y,w,h,colour);}
static void t(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t colour,int centre){(void)u;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=320&&y+h<=240);replace_text+=strstr(s,"Replace")!=NULL;to_seq_text+=!strcmp(s,"To Seq");recording_text+=!strcmp(s,"Recording");solo_text+=!strcmp(s,"Solo");if(trace)fprintf(trace,"T %d %d %d %d %u %08x %d %s\n",x,y,w,h,size,colour,centre,s);}
static void button(unsigned code){assert(sample_record_ui_button(code,1));assert(sample_record_ui_button(code,0));}
static void shifted(unsigned code){assert(sample_record_ui_button_at(code,1,1));assert(sample_record_ui_button_at(code,0,1));}
static void target_rows(unsigned a,unsigned b,unsigned c){
 sample_record_ui_pad(a,1);sample_record_ui_pad(b,1);sample_record_ui_pad(c,1);sample_record_ui_tick(1);
}
int main(int argc,char**argv){
 assert(argc==2);mixer_defaults(&model);model.source_split=1;pending=1;sample_record_ui_tick(1);sample_record_ui_control(0x12,127,0);pending=0;sample_record_ui_tick(1);
 assert(!model.source_split&&!sample_record_ui_synth_enabled());struct resample_painter painter={NULL,r,t};uint64_t colour;
 for(unsigned i=0;i<16;++i){assert(sample_record_ui_light(i,&colour)&&colour==0);}button(0x0e);assert(!starts);shifted(0x6f);button(0x0e);assert(!starts);shifted(0x6f);
 sample_record_ui_pad(4,1);button(0x0e);assert(starts==1&&started.row[1].pad==4&&!started.row[0].enabled&&!started.row[2].enabled);native_busy=0;done=1;sample_record_ui_tick(1);
 /* Staged source configuration: Stereo -> Split; Synth off -> on. */
 button(0x0c);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);assert(!model.source_split);button(0x6f);sample_record_ui_tick(1);assert(model.source_split);
 sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);assert(!sample_record_ui_synth_enabled());button(0x6f);button(0x0c);assert(sample_record_ui_synth_enabled());
 sample_record_ui_tick(0);sample_record_ui_tick(1);unsigned before=starts;button(0x0e);assert(starts==before);
 sample_record_ui_pad(0,1);button(0x0e);assert(starts==before);sample_record_ui_pad(1,1);button(0x0e);assert(starts==before);sample_record_ui_pad(2,1);sample_record_ui_tick(1);
 char path[1024];snprintf(path,sizeof path,"%s/record-sources.trace",argv[1]);trace=fopen(path,"w");assert(trace);sample_record_ui_paint(&painter);fclose(trace);trace=NULL;assert(meters==6&&to_seq_text&&!recording_text);
 button(0x0e);assert(starts==before+1&&sample_record_groups(&started,(unsigned[3]){0})==3&&started.row[0].pad==0&&started.row[1].pad==1&&started.row[2].pad==2);native_busy=0;done=1;sample_record_ui_tick(1);
 /* Shared destinations still form one WAV, but each source must be chosen. */
 sample_record_ui_tick(0);sample_record_ui_tick(1);target_rows(6,6,6);button(0x0e);assert(sample_record_groups(&started,(unsigned[3]){0})==1);native_busy=0;done=1;sample_record_ui_tick(1);
 /* Explicit occupied pad confirmation and To Seq remain available. */
 sample_record_ui_tick(0);sample_record_ui_tick(1);occupied=1;target_rows(0,0,0);before=starts;button(0x0d);assert(sample_record_ui_to_seq());button(0x0e);assert(starts==before);sample_record_ui_paint(&painter);assert(replace_text);button(0x0e);assert(starts==before+1&&overwrite==1&&started.to_seq&&started.sequence==0x1234);native_busy=0;done=1;sample_record_ui_tick(1);assert(notes==1);
 /* Re-entry clears the previous target even while that pad remains occupied. */
 sample_record_ui_tick(0);sample_record_ui_tick(1);before=starts;button(0x0e);assert(starts==before);sample_record_ui_pad(9,1);sample_record_ui_pad(10,1);sample_record_ui_pad(11,1);pending=1;sample_record_ui_tick(1);button(0x0e);assert(starts==before);pending=0;sample_record_ui_tick(1);button(0x0e);assert(starts==before+1&&!overwrite);sample_record_ui_tick(0);assert(cancelled==0&&!native_busy);
 sample_record_ui_tick(1);sample_record_ui_control(0x10,0,0);sample_record_ui_reset(0,0);sample_record_ui_control(0x11,127,0);sample_record_ui_reset(1,0);sample_record_ui_control(0x14,0,0);sample_record_ui_reset(3,0);assert(model.source[0].mix.level_db==0&&model.source[0].mix.pan==0);
 keys=1;assert(!sample_record_ui_pad_owns());keys=0;assert(sample_record_ui_pad_owns());
 /* Arrange retains automatic reserved-pad allocation and transport ownership. */
 occupied=3;sample_record_ui_arrange(1,0,0);sample_record_ui_tick(1);before=starts;assert(sample_record_ui_start_take()&&starts==before+1&&started.to_arrange&&started.to_seq);native_busy=0;sample_record_ui_arrange(0,0,0);
 puts("PASS Sample Record UI: no inherited targets, explicit destination for every enabled source, staged Stereo/Split and Synth settings, distinct/shared groups, overwrite only after explicit choice, To Seq, no stale selection on reopen, pending mixer guard, close cancellation, knob/fader resets and keyboard lighting; Arrange allocation preserved");return 0;
}

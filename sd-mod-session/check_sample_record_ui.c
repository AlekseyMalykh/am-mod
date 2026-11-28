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
int main(int argc,char**argv){assert(argc==2);mixer_defaults(&model);model.source_split=1;sample_record_ui_tick(1);sample_record_ui_tick(1);assert(!model.source_split&&!sample_record_ui_synth_enabled());sample_record_ui_control(0x11,127,0);assert(model.source[1].mix.pan==1&&model.source[0].mix.pan==0);sample_record_ui_reset(1,0);button(0x0c);sample_record_ui_control(0x64,1,0);button(0x6f);assert(!model.source_split);sample_record_ui_control(0x64,1,0);assert(!model.source_split);button(0x6f);sample_record_ui_tick(1);assert(model.source_split);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);assert(!sample_record_ui_synth_enabled());button(0x6f);assert(sample_record_ui_synth_enabled());button(0x0c);sample_record_ui_tick(1);assert(sample_record_ui_active()&&sample_record_ui_pad_owns());struct resample_painter painter={NULL,r,t};
 char path[1024];snprintf(path,sizeof path,"%s/record-sources.trace",argv[1]);trace=fopen(path,"w");assert(trace);sample_record_ui_paint(&painter);fclose(trace);trace=NULL;assert(meters==6&&to_seq_text&&!recording_text);
 uint64_t armed[3];for(unsigned i=0;i<3;++i){assert(sample_record_ui_light(i,&armed[i])&&armed[i]);}
 sample_record_ui_control(0x64,1,0);sample_record_ui_tick(1);uint64_t colour;assert(sample_record_ui_light(0,&colour)&&colour&&colour!=armed[0]);assert(sample_record_ui_light(1,&colour)&&colour&&colour!=armed[1]);assert(sample_record_ui_light(2,&colour)&&colour);
 sample_record_ui_control(0x64,1,0);unready=1;sample_record_ui_tick(1);unready=0;sample_record_ui_tick(1);button(0x6f);sample_record_ui_pad(12,1);button(0x0e);assert(starts==1&&started.row[0].enabled&&started.row[1].enabled&&started.row[2].enabled&&started.row[2].pad==12);native_busy=0;
 sample_record_ui_tick(1);sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x64,127,0);sample_record_ui_pad(10,1);button(0x6f);sample_record_ui_control(0x64,1,0);sample_record_ui_pad(11,1);button(0x6f);sample_record_ui_control(0x64,1,0);sample_record_ui_pad(12,1);button(0x6f);button(0x0e);assert(starts==2);unsigned group_pads[3];assert(sample_record_groups(&started,group_pads)==3&&group_pads[0]==10&&group_pads[1]==11&&group_pads[2]==12);native_busy=0;
 shifted(0x6f);sample_record_ui_tick(1);button(0x0e);assert(starts==3&&!started.row[2].enabled);native_busy=0;shifted(0x6f);sample_record_ui_control(0x64,127,0);sample_record_ui_pad(1,1);sample_record_ui_control(0x64,127,0);sample_record_ui_pad(0,1);starts=0;sample_record_ui_tick(1);
 assert(sample_record_ui_control(0x10,127,1)&&model.source_output[0]==8);sample_record_ui_control(0x11,127,0);assert(model.source[0].mix.pan==1);sample_record_ui_reset(1,0);assert(model.source[0].mix.pan==0);
 sample_record_ui_control(0x64,1,0);sample_record_ui_pad(0,1);sample_record_ui_control(0x10,64,1);assert(model.source_output[2]==4);sample_record_ui_tick(1);
 occupied=1;button(0x0e);assert(!starts);sample_record_ui_paint(&painter);assert(replace_text);button(0x0c);button(0x0d);assert(sample_record_ui_to_seq());button(0x0e);button(0x0e);assert(starts==1&&overwrite==1&&started.to_seq&&started.sequence==0x1234&&started.row[0].pad==started.row[1].pad&&started.row[1].source==2&&started.row[2].source==3);
 unsigned target=started.row[1].pad;sample_record_ui_pad(9,1);sample_record_ui_control(0x12,127,0);sample_record_ui_control(0x10,127,1);assert(model.source_output[2]==4);sample_record_ui_control(0x10,64,0);assert(model.source[2].mix.level_db<0);(void)target;
 done=1;native_busy=0;sample_record_ui_tick(1);assert(notes==2);
 button(0x0c);snprintf(path,sizeof path,"%s/record-settings.trace",argv[1]);trace=fopen(path,"w");assert(trace);sample_record_ui_paint(&painter);fclose(trace);trace=NULL;sample_record_ui_control(0x10,127,0);assert(source==5);sample_record_ui_control(0x12,127,0);sample_record_ui_tick(1);button(0x0c);
 occupied=0;pending=1;sample_record_ui_tick(1);button(0x0e);assert(starts==1);pending=0;sample_record_ui_tick(1);button(0x0e);assert(starts==2&&started.tap==SAMPLE_RECORD_TRACK_FX);
 sample_record_ui_tick(0);assert(cancelled==1&&!sample_record_ui_active());sample_record_ui_tick(1);keys=1;uint64_t light;assert(!sample_record_ui_pad_owns()&&!sample_record_ui_light(0,&light));keys=0;assert(sample_record_ui_light(0,&light));
 occupied=1;sample_record_ui_pad(0,1);button(0x0e);generation++;sample_record_ui_tick(1);button(0x0e);assert(starts==2);button(0x0c);
 /* Hide Synth, then exercise physical-only targeting with no automatic space. */
 button(0x0c);button(0x6f);sample_record_ui_control(0x64,127,0);assert(sample_record_ui_synth_enabled());button(0x6f);assert(!sample_record_ui_synth_enabled());button(0x0c);keys=1;assert(sample_record_ui_pad_owns());keys=0;
 occupied=65535;generation++;sample_record_ui_tick(1);unsigned before=starts;button(0x0e);assert(starts==before);/* Existing manual target requires explicit replacement. */button(0x0c);
 sample_record_ui_pad(7,1);button(0x0e);assert(starts==before);button(0x0e);assert(starts==before+1&&!started.row[0].enabled);native_busy=0;
 occupied=3;done=1;sample_record_ui_tick(1);button(0x0e);assert(starts==before+2&&!started.row[0].enabled&&started.row[1].pad>=2&&started.row[2].pad>=2&&started.row[1].pad!=started.row[2].pad);native_busy=0;done=1;occupied=65535;sample_record_ui_tick(1);before=starts;button(0x0e);assert(starts==before);occupied=3;button(0x0e);assert(starts==before+1);native_busy=0;
 /* DATA editing is staged until the second click; leaving Settings discards it. */
 sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x64,127,0);button(0x6f);sample_record_ui_control(0x64,127,0);assert(source==5);button(0x6f);assert(source==1);
 button(0x6f);sample_record_ui_control(0x64,127,0);button(0x0c);assert(source==1);button(0x0c);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,127,0);button(0x6f);sample_record_ui_control(0x64,1,0);button(0x6f);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x64,64,0);button(0x6f);button(0x0c);occupied=0;button(0x0e);assert(started.tap==SAMPLE_RECORD_SOURCE_FX&&fabsf(started.threshold-.001f)<.000001f);native_busy=0;
 sample_record_ui_arrange(1,0,0);occupied=3;sample_record_ui_tick(1);before=starts;button(0x0e);assert(starts==before+1&&started.to_arrange&&started.to_seq&&sample_record_groups(&started,group_pads)==2&&group_pads[0]==2&&group_pads[1]==3);native_busy=0;
 sample_record_ui_control(0x64,127,0);sample_record_ui_control(0x12,0,0);sample_record_ui_control(0x64,1,0);sample_record_ui_control(0x12,0,0);snprintf(path,sizeof path,"%s/record-arrange.trace",argv[1]);trace=fopen(path,"w");assert(trace);sample_record_ui_paint(&painter);fclose(trace);trace=NULL;
 occupied=65535u^(1u<<5);before=starts;button(0x0e);assert(starts==before+1&&sample_record_groups(&started,group_pads)==1&&started.row[1].pad==5&&started.row[2].pad==5);native_busy=0;occupied=65535;before=starts;button(0x0e);assert(starts==before);sample_record_ui_arrange(0,0,0);
 puts("PASS Arrange distinct/shared track grouping, reserved free pads, no-space refusal and painter bounds; click/rotate/click commits, no live change before save, close discards draft, neutral DATA, threshold and tap editing; defaults Stereo/Synth Off, physical row mapping, Synth toggle, free-pad suggestions and manual replacement; Sample Record painter bounds/live meters, B2 To Seq, grouped pads + overwrite confirmation, mixer source edits, route/pad locks during capture, pending settings guard, sequence events after success, project/close cancellation, keyboard lighting ownership");return 0;
}

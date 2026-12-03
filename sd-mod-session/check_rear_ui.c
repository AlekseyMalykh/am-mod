#include "src/rear_ui.c"
#include <assert.h>
static unsigned settings[2][6],bank,occupied[8],starts,stops,busy,repeat,fx,monitor_on,last_overwrite,shifted;
int music_ui_repeat_active(void){return repeat;}
int music_ui_shift_active(void){return shifted!=0;}
int music_ui_knob_fx_active(void){return fx!=0;}
unsigned rear_setting(unsigned c,unsigned f){return settings[c][f];}
int rear_set_setting(unsigned c,unsigned f,unsigned v){settings[c][f]=v;return 1;}
int step_native_browser_bank(int n){if(n>=0)bank=n;return (int)bank;}
unsigned rear_native_bank_occupied(unsigned n){return occupied[n];}
int rear_native_busy(void){return busy;}
int rear_native_start(unsigned n){starts++;last_overwrite=n;busy=1;return 1;}
void rear_native_stop(void){stops++;busy=0;}
void rear_native_clear(void){}
void rear_native_monitor_on(void){monitor_on++;}
int rear_native_source(void){return 1;}
int rear_native_mic_waiting(void){return 0;}
void rear_ui_wake(void){}
int rear_native_monitor(void){return 2;}
void rear_audio_meters(float levels[2]){levels[0]=levels[1]=0;}
unsigned rear_record_state(void){return 0;}
uint64_t rear_record_frames(void){return 0;}
const char*rear_native_message(void){return "fixture";}
unsigned rear_native_status(void){return 0;}
static unsigned keys_enabled,key_cfg[5]={2,0,0,3,24},keys_panels,keys_ids[3],keys_texts;
static unsigned char key_colours[16];
static unsigned compact_probe,levels_on;static struct music_sample pad_keys_sample;
const char *const music_note_names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
const char *const music_scale_names[8]={"Major","Minor","Dorian","Phrygian","Lydian","Mixolydian","Locrian","Other"};
int music_lighting_levels_state(unsigned*enabled,unsigned*mode,unsigned*origin){*enabled=levels_on;*mode=1;*origin=0;return 1;}
int note_native_current(char*name,size_t capacity){snprintf(name,capacity,"sample-keys");return 1;}
int note_native_tick(void){return 1;}
int music_get_sample(const char*name,struct music_sample*out){(void)name;*out=pad_keys_sample;return 1;}
int music_set_sample(const char*name,int field,int value){(void)name;if(field==MUSIC_MODE)pad_keys_sample.mode=value;else if(field==MUSIC_TRANSPOSE)pad_keys_sample.transpose=value;else if(field==MUSIC_LOCAL_TONIC)pad_keys_sample.tonic=value;else if(field==MUSIC_LOCAL_SCALE)pad_keys_sample.scale=value;else assert(0);return 1;}
int music_mode_ui_index(int mode){return mode==MUSIC_DEGREES?3:mode==MUSIC_SCALE||mode==MUSIC_TONIC?2:mode==MUSIC_PIANO?1:0;}
int music_mode_from_ui_index(int index){static const int layouts[]={MUSIC_MONO,MUSIC_PIANO,MUSIC_SCALE,MUSIC_DEGREES};return layouts[index%4];}
int am_synth_keys_get(void){return (int)keys_enabled;}
void am_synth_keys_get_cfg(unsigned*l,unsigned*r,unsigned*s,unsigned*o,unsigned*t,unsigned char*c){*l=key_cfg[0];*r=key_cfg[1];*s=key_cfg[2];*o=key_cfg[3];*t=key_cfg[4];if(c)memcpy(c,key_colours,16);}
void am_synth_keys_cfg(unsigned l,unsigned r,unsigned s,unsigned o,unsigned t,const unsigned char*c){key_cfg[0]=l;key_cfg[1]=r;key_cfg[2]=s;key_cfg[3]=o;key_cfg[4]=t;if(c)memcpy(key_colours,c,16);}
void mixer_view_synth_cfg_text(unsigned id,unsigned l,unsigned r,unsigned s,unsigned t,unsigned role,const unsigned char*c,char*lab,unsigned ln,char*val,unsigned vn){(void)l;(void)r;(void)s;(void)t;(void)role;(void)c;keys_ids[keys_texts++%3]=id;snprintf(lab,ln,"Key %u",id);snprintf(val,vn,"value");}
static void keys_rect(void*u,int x,int y,int w,int h,uint32_t c){(void)u;assert(x>=0&&y>=0&&x+w<=320&&y+h<=240);if(compact_probe)assert(y>=209);keys_panels+=c==0xff153e48u;}
static void keys_text(void*u,const char*s,int x,int y,int w,int h,unsigned size,uint32_t c,int centre){(void)u;(void)s;(void)x;(void)y;(void)w;(void)h;(void)size;(void)c;(void)centre;}
static void button(unsigned c){unsigned expected=c!=0x51||busy;unsigned char e[16]={0};e[8]=c;e[9]=1;assert(rear_ui_button(e)==(int)expected);e[9]=0;assert(rear_ui_button(e)==(int)expected);}
static void cc(unsigned c,unsigned v){unsigned char e[16]={0};e[8]=c;e[9]=v;assert(rear_ui_control(e));}
int main(void){
 atomic_store(&open_panel,1);atomic_store(&visible_roots,2);panel_on_record=1;
 settings[0][REAR_MODE]=REAR_DUAL;
 rear_ui_pad(3,1);assert(waiting_right&&starts==0&&settings[0][REAR_TARGET]==3);
 button(0x0c);assert(!waiting_right&&open_panel&&!starts&&!selected_mask);
 rear_ui_pad(4,1);button(0x51);button(0x51);assert(!waiting_right&&open_panel&&!starts&&!held[0x51]);
 rear_ui_pad(4,1);rear_ui_pad(4,1);assert(!waiting_right&&!starts);
 rear_ui_pad(4,1);bank=7;rear_ui_pad(5,1);assert(starts==1&&settings[1][REAR_TARGET]==117&&busy);
 button(0x51);assert(stops==1&&!busy);
 cc(0x10,0);assert(settings[0][REAR_MODE]==REAR_LEFT);
 occupied[7]=1u<<8;rear_ui_pad(8,1);assert(confirm&&starts==1);
 button(0x0c);assert(!confirm&&!selected_mask);
 rear_ui_pad(8,1);button(0x0e);assert(starts==2&&last_overwrite==1);button(0x51);
 cc(0x10,32);assert(settings[0][REAR_MODE]==REAR_RIGHT);
 rear_ui_pad(9,1);assert(starts==3&&settings[1][REAR_TARGET]==121);button(0x51);
 button(0x0d);button(0x0e);assert(settings[0][REAR_MONITOR]&&settings[1][REAR_MONITOR]&&monitor_on==2);
 cc(0x11,0);cc(0x12,127);assert(settings[0][REAR_PAN]==0&&settings[1][REAR_PAN]==100);
 fx=2;assert(!rear_ui_owns(1,0x10)&&!rear_ui_owns(2,0x0d)&&!rear_ui_pad_owns());
 unsigned char e[16]={0};e[8]=0x11;e[9]=127;assert(!rear_ui_control(e)&&settings[0][REAR_PAN]==0);
 fx=0;repeat=1;assert(!rear_ui_owns(1,0x10)&&!rear_ui_pad_owns());repeat=0;
 assert(rear_ui_owns(1,0x10)&&rear_ui_pad_owns());
 cc(0x10,127);assert(settings[0][REAR_MODE]==REAR_MIX);
 rear_ui_pad(2,1);assert(starts==4&&!waiting_right&&selected_mask==1&&settings[0][REAR_TARGET]==114);button(0x51);
 occupied[7]|=1u<<3;rear_ui_pad(3,1);assert(confirm&&starts==4);button(0x0e);assert(starts==5&&last_overwrite==1&&!waiting_right);button(0x51);
 cc(0x10,96);assert(settings[0][REAR_MODE]==REAR_MIX);cc(0x10,95);assert(settings[0][REAR_MODE]==REAR_DUAL);
 panel_on_record=0;rear_ui_pad(0,1);assert(starts==5&&!rear_ui_pad_owns());
 settings[0][REAR_ENABLED]=0;
 e[8]=0x11;e[9]=64;
 assert(rear_ui_control_at(e,1)&&settings[0][REAR_LEVEL]==50&&!settings[0][REAR_ENABLED]);
 assert(rear_ui_reset_knob(1,1)&&settings[0][REAR_LEVEL]==100&&!settings[0][REAR_ENABLED]);
 /* Stock must not see an orphan release if completion hides the panel. */
 busy=1;e[8]=0x51;e[9]=1;assert(rear_ui_button(e));
 atomic_store(&open_panel,0);atomic_store(&visible_roots,0);e[9]=0;
 assert(rear_ui_button(e)&&!record_stop_owned&&!held[0x51]);
 /* Input B2 opens signal routing without changing recording mode or pads. */
 atomic_store(&visible_roots,1);settings[0][REAR_MODE]=REAR_STEREO;
 button(0x0d);assert(open_panel&&!panel_on_record&&settings[0][REAR_MODE]==REAR_STEREO);
 unsigned captures=starts;rear_ui_pad(1,1);assert(starts==captures&&!rear_ui_pad_owns());
 button(0x0c);assert(!open_panel);
 button(0x6c);assert(open_panel&&!panel_on_record);button(0x0c);
 atomic_store(&visible_roots,2);shifted=1;button(0x0d);assert(!open_panel&&!to_seq);
 shifted=0;button(0x0d);assert(to_seq&&!open_panel);button(0x0d);assert(!to_seq&&!open_panel);
 keys_enabled=1;assert(rear_ui_keys_control(0x10,127,0)&&key_cfg[4]==48);
 assert(rear_ui_keys_control(0x10,127,1)&&key_cfg[0]==3);
 assert(rear_ui_keys_control(0x11,64,0)&&key_cfg[1]==6);
 assert(rear_ui_keys_control(0x12,127,0)&&key_cfg[2]==8);
 struct resample_painter painter={NULL,keys_rect,keys_text};rear_ui_keys_paint(&painter);
 assert(keys_panels==3&&keys_ids[0]==14&&keys_ids[1]==11&&keys_ids[2]==12);
 shifted=1;rear_ui_keys_paint(&painter);assert(keys_panels==6&&keys_ids[0]==10&&keys_ids[1]==16&&keys_ids[2]==15);
 compact_probe=1;rear_ui_keys_paint_compact(&painter);assert(keys_panels==9);compact_probe=0;
 levels_on=1;assert(rear_ui_pad_keys_active());
 assert(rear_ui_pad_keys_control(0x10,0,0)&&pad_keys_sample.transpose==-24);
 assert(rear_ui_pad_keys_control(0x10,127,0)&&pad_keys_sample.transpose==24);
 assert(rear_ui_pad_keys_control(0x10,127,1)&&pad_keys_sample.mode==MUSIC_DEGREES);
 assert(rear_ui_pad_keys_control(0x11,0,0)&&pad_keys_sample.tonic==-1);
 assert(rear_ui_pad_keys_control(0x12,127,0)&&pad_keys_sample.scale==7);
 compact_probe=1;rear_ui_pad_keys_paint(&painter,1);shifted=0;rear_ui_pad_keys_paint(&painter,1);compact_probe=0;
 levels_on=0;assert(!rear_ui_pad_keys_active()&&!rear_ui_pad_keys_control(0x10,0,0));
 assert(rear_ui_keys_reset(0,0)&&key_cfg[4]==24);assert(rear_ui_keys_reset(0,1)&&key_cfg[0]==2);
 assert(rear_ui_keys_reset(1,0)&&key_cfg[1]==0);assert(rear_ui_keys_reset(2,0)&&key_cfg[2]==0);
 puts("PASS Rear recording Stop owns down/up through completion; idle Stop passes; mono/dual selection, occupied confirmation, monitor and FX/Repeat priority");return 0;
}

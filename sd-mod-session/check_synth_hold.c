#define main legacy_controls_main
#include "check_mixer_control.c"
#undef main
#include "src/synth.h"
#include "src/music_settings.h"
#include "src/source_input.h"
static unsigned mono=1,record_mode,record_ensures;
unsigned am_synth_record_mode_get(void){return record_mode;}
int am_synth_record_mode_set(unsigned m){if(m>1)return 0;record_mode=m;return 1;}
int workflow_synth_record_ensure(void){++record_ensures;return 1;}
unsigned music_fx_mode_active(void){return 1;}
int workflow_synth_pad(unsigned a,unsigned b,unsigned c,int down){(void)a;(void)b;(void)c;(void)down;return 0;}
int workflow_synth_record_toggle(void){return 0;}
void workflow_synth_record_stop(void){}
uint64_t music_light_snapshot(const struct music_sample*s,int t){(void)s;(void)t;return 1;}
int music_layout_pad_pitch(uint64_t s,unsigned pad,int t,int*pitch){(void)s;(void)t;*pitch=mono?0:(int)pad;return 1;}
extern int am_synth_mic_muted(void);
static float render(unsigned blocks){float energy=0;for(unsigned b=0;b<blocks;++b){float l[256]={0},r[256]={0};am_synth_render_add(l,r,256);energy=0;for(unsigned i=0;i<256;++i)energy+=fabsf(l[i])+fabsf(r[i]);}return energy;}
int main(void){
 mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);assert(c);assert(mixer_control_confirm(c,&accepted,revision,epoch));
 am_synth_keys_set(1);assert(mixer_control_open(c,1,0));
 assert(!am_synth_keys_get()&&!view(c).synth_page&&!view(c).synth_keys);
 am_synth_param_set(2,0);am_synth_param_set(3,0);am_synth_param_set(4,127);am_synth_param_set(5,0);am_synth_param_set(6,127);am_synth_param_set(1,127);am_synth_param_set(8,0);
 pad(c,8,1);pad(c,8,0);button(c,MIXER_LEVELS);assert(view(c).synth_page&&view(c).synth_keys);
 assert(view(c).synth_cursor==0&&view(c).synth_keys_setup);
 pad(c,0,1);assert(render(30)>.1f);
 button(c,MIXER_B2);assert(view(c).synth_keys&&am_synth_keys_get()&&view(c).synth_cursor==0&&!view(c).synth_keys_setup&&render(10)>.1f);
 unsigned layout,root,scale,octave,transpose;am_synth_keys_get_cfg(&layout,&root,&scale,&octave,&transpose,NULL);
 cc(c,0x10,96);assert(am_synth_param_get(0)==3&&view(c).synth_transpose==transpose&&view(c).synth_layout==layout);
 assert(mixer_control_reset(c,0x10,0,mixer_control_ticket(c))&&am_synth_param_get(0)==0&&view(c).synth_transpose==transpose);
 uint64_t setup_ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,setup_ticket);cc(c,0x10,96);
 assert(am_synth_param_get(22)==3&&view(c).synth_layout==layout);assert(mixer_control_reset(c,0x10,1,setup_ticket)&&am_synth_param_get(22)==0);mixer_control_button(c,MIXER_SHIFT,0,setup_ticket);
 button(c,MIXER_B2);assert(view(c).synth_cursor==0&&view(c).synth_keys_setup&&view(c).synth_keys&&render(10)>.1f);
 cc(c,0x10,127);assert(view(c).synth_transpose==48&&am_synth_param_get(0)==0);assert(mixer_control_reset(c,0x10,0,setup_ticket)&&view(c).synth_transpose==24);
 button(c,MIXER_B2);button(c,MIXER_BANK_NEXT);assert(view(c).synth_cursor==2&&view(c).synth_keys);cc(c,0x10,30);assert(am_synth_param_get(2)==30);
 button(c,MIXER_B2);button(c,MIXER_B2);assert(view(c).synth_cursor==2&&view(c).synth_keys&&render(10)>.1f);
 pad(c,0,0);assert(render(40)<1e-6f);am_synth_param_set(2,0);
 button(c,MIXER_LEVELS);assert(!am_synth_keys_get());button(c,MIXER_LEVELS);assert(am_synth_keys_get()&&view(c).synth_cursor==2&&view(c).synth_keys_setup);button(c,MIXER_B2);assert(view(c).synth_cursor==2);
 puts("PASS Synth key setup: B2 changes only K overlay, keeps module, real DSP and held pads alive; visible knobs own K/Shift K and defaults; physical 16 Levels still switches keyboard");
 pad(c,0,1);assert(render(30)>.1f);button(c,MIXER_B3);pad(c,0,0);assert(view(c).synth_hold&&render(40)>.1f);
 for(unsigned n=0;n<5;++n){pad(c,0,1);pad(c,0,0);assert(render(30)>.1f&&view(c).synth_hold);}
 am_synth_note(48,100,1);assert(render(10)>.1f);am_synth_note(48,0,0);assert(render(40)>.1f&&view(c).synth_hold); /* External MIDI Note Off at the held pitch. */
 pad(c,1,1);pad(c,1,0);assert(render(30)>.1f); /* Mono: another physical pad, same pitch. */
 assert(!am_synth_mic_muted()&&source_input_monitor_allowed(0,am_synth_mic_muted()));am_synth_param_set(8,1);assert(!am_synth_mic_muted()&&source_input_monitor_allowed(0,0));am_synth_param_set(8,0);
 pad(c,0,1);button(c,MIXER_B3);assert(!view(c).synth_hold&&render(30)>.1f);pad(c,0,0);assert(render(40)<1e-6f);
 pad(c,0,1);pad(c,1,1);pad(c,0,0);assert(render(30)>.1f);pad(c,1,0);assert(render(40)<1e-6f);
 button(c,MIXER_B3);assert(render(30)>.1f);mono=0;pad(c,1,1);button(c,MIXER_B3);pad(c,1,0);assert(view(c).synth_hold&&view(c).synth_hold_note==49&&render(40)>.1f);button(c,MIXER_B3);assert(render(40)<1e-6f);
 button(c,MIXER_B3);assert(render(30)>.1f);am_synth_cc(123,0);assert(render(40)<1e-6f);mixer_control_tick(c);assert(!view(c).synth_hold);
 assert(record_mode==0);assert(!mixer_control_button(c,MIXER_RECORD,1,mixer_control_ticket(c)));assert(!mixer_control_button(c,MIXER_RECORD,0,mixer_control_ticket(c)));assert(record_ensures==1);
 uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(record_mode==1&&strstr(mixer_control_message(c),"Audio"));
 button(c,MIXER_RECORD);assert(record_ensures==1&&strstr(mixer_control_message(c),"Sample Record"));
 mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(record_mode==0&&strstr(mixer_control_message(c),"MIDI"));
 am_synth_keys_set(1);mixer_control_close(c);assert(!am_synth_keys_get());mixer_control_destroy(c);puts("PASS real Synth DSP: Hold survives repeated pad and external MIDI Note Off, Mono duplicate pads; physical key ownership, move/release and panic; Mic Off/On only gates Mic monitoring");return 0;
}

#define main legacy_controls_main
#define am_synth_note fixture_synth_note
#define am_synth_param_set fixture_synth_param_set
#include "check_mixer_control.c"
#undef am_synth_note
#undef am_synth_param_set
void source_channel_peaks(unsigned channel,float peaks[2]){(void)channel;peaks[0]=peaks[1]=0;}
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
int main(void){
 mixer_defaults(&accepted);
 instrument=(struct am_synth_channel){.id=73,.name="Keys"};
 accepted.synth_shortcut[0]=(struct mixer_synth_shortcut){.kind=MIXER_SYNTH_INSTRUMENT,.instrument=73};
 ++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);assert(c);assert(mixer_control_confirm(c,&accepted,revision,epoch));
 am_synth_keys_set(1);assert(mixer_control_open(c,1,0));
 assert(!am_synth_keys_get()&&!view(c).synth_page&&!view(c).synth_keys);
 am_synth_param_set(2,0);am_synth_param_set(3,0);am_synth_param_set(4,127);am_synth_param_set(5,0);am_synth_param_set(6,127);am_synth_param_set(1,127);am_synth_param_set(8,0);
 pad(c,8,1);pad(c,8,0);button(c,MIXER_B2);button(c,MIXER_LEVELS);assert(view(c).synth_page&&view(c).synth_keys);
 assert(view(c).synth_cursor==0&&!view(c).synth_keys_setup);
 button(c,MIXER_BANK_NEXT);assert(view(c).synth_transpose==36&&!view(c).synth_cursor);
 uint64_t oct_ticket=mixer_control_ticket(c);
 assert(mixer_control_button(c,MIXER_BANK_NEXT,1,oct_ticket));
 assert(mixer_control_button(c,MIXER_BANK_PREVIOUS,1,oct_ticket));
 assert(view(c).synth_transpose==24&&!view(c).synth_cursor);
 assert(mixer_control_button(c,MIXER_BANK_NEXT,0,oct_ticket));
 assert(mixer_control_button(c,MIXER_BANK_PREVIOUS,0,oct_ticket));
 button(c,MIXER_B2);assert(view(c).synth_keys_setup);
 button(c,MIXER_BANK_PREVIOUS);assert(view(c).synth_transpose==12);
 oct_ticket=mixer_control_ticket(c);
 assert(mixer_control_button(c,MIXER_BANK_PREVIOUS,1,oct_ticket));
 assert(mixer_control_button(c,MIXER_BANK_NEXT,1,oct_ticket));
 assert(mixer_control_button(c,MIXER_BANK_PREVIOUS,0,oct_ticket));
 assert(mixer_control_button(c,MIXER_BANK_NEXT,0,oct_ticket));
 unsigned tr=0;am_synth_keys_get_cfg(NULL,NULL,NULL,NULL,&tr,NULL);
 assert(tr==24&&view(c).synth_transpose==24&&view(c).synth_keys_setup);
 button(c,MIXER_B2);button(c,MIXER_LEVELS);assert(!view(c).synth_keys);
 button(c,MIXER_BANK_NEXT);assert(view(c).synth_cursor!=0);
 mixer_control_close(c);mixer_control_destroy(c);
 puts("PASS synth keyboard octaves and two-key reset with setup hidden and visible, module navigation after exit");
 return 0;
}

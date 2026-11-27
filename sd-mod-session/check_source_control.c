/* Reuse the real controller fixtures; only exercise the new trial navigation. */
#define main legacy_mixer_checks
#include "check_mixer_control.c"
#undef main
#include "src/source_channel.h"
#include "src/rear_audio.h"
int rear_native_source_set(int value){if(rear_busy)return 0;rear_source=(unsigned)value;return 1;}
int main(void){
 source_channel_reset();mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};
 struct mixer_control*c=mixer_control_create(&ops,44100);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
 pad(c,12,1);pad(c,12,0);assert(view(c).source_page==1&&!view(c).synth_page);
 cc(c,0x10,0);assert(source_channel_get(SOURCE_SYNTH,SOURCE_LEVEL)==0);assert(source_channel_get(SOURCE_REAR_STEREO,SOURCE_LEVEL)==600);
 button(c,MIXER_MUTE);assert(source_channel_get(SOURCE_SYNTH,SOURCE_MUTE));
 button(c,MIXER_B3);assert(!source_channel_get(SOURCE_SYNTH,SOURCE_MONITOR));
 button(c,MIXER_B2);assert(view(c).synth_page&&!view(c).source_page);button(c,MIXER_B1);assert(view(c).source_page==1);
 pad(c,14,1);pad(c,14,0);assert(view(c).source_page==2&&rear_source==1);
 assert(rear_setting(0,REAR_MODE)==REAR_STEREO);button(c,MIXER_B2);assert(rear_setting(0,REAR_MODE)==REAR_DUAL);
 cc(c,0x11,0);assert(source_channel_get(SOURCE_REAR_L,SOURCE_PAN)==0);
 pad(c,13,1);pad(c,13,0);assert(view(c).source_page==3);cc(c,0x11,127);assert(source_channel_get(SOURCE_REAR_R,SOURCE_PAN)==200);
 assert(source_channel_get(SOURCE_REAR_L,SOURCE_PAN)==0);
 rear_busy=1;button(c,MIXER_B2);assert(rear_setting(0,REAR_MODE)==REAR_DUAL);rear_busy=0;
 button(c,MIXER_B2);assert(rear_setting(0,REAR_MODE)==REAR_STEREO);cc(c,0x11,127);assert(source_channel_get(SOURCE_REAR_STEREO,SOURCE_PAN)==200);
 assert(mixer_control_reset(c,0x11,0,mixer_control_ticket(c)));assert(source_channel_get(SOURCE_REAR_STEREO,SOURCE_PAN)==100);
 button(c,MIXER_B1);assert(!view(c).source_page);pad(c,0,1);pad(c,0,0);assert(!view(c).source_page&&view(c).selected);
 pad(c,12,1);pad(c,12,0);assert(view(c).source_page==1);assert(mixer_control_show_input(c,2));assert(!view(c).source_page&&view(c).master==2&&view(c).input_tab==2);
 mixer_control_destroy(c);puts("PASS stage1 source pads, Synth editor/back, Stereo/Split, independent controls, recording mode lock, reset and Input entry");return 0;
}

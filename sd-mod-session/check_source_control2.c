#define main legacy_mixer_checks
#include "check_mixer_control.c"
#undef main
#include "src/source_channel.h"
#include "src/rear_audio.h"
int rear_native_source_set(int value){if(rear_busy)return 0;rear_source=(unsigned)value;return 1;}
int main(void){
 mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
 pad(c,12,1);pad(c,12,0);assert(view(c).source_page==1&&view(c).source_tab==0);
 assert(!mixer_control_button(c,MIXER_LOOP,1,mixer_control_ticket(c)));assert(!mixer_control_button(c,MIXER_LOOP,0,mixer_control_ticket(c)));
 cc(c,0x10,86);ack(c);assert(accepted.source[0].mix.level_db<0&&accepted.input.mix.level_db==0&&accepted.track[0].mix.level_db==0);
 button(c,MIXER_B2);assert(view(c).source_tab==1&&view(c).page==MIXER_KNOB_FX);
 button(c,MIXER_PAD_FX);assert(view(c).source_page==1&&view(c).page==MIXER_KNOB_FX);
 button(c,MIXER_SELECT);assert(view(c).fx_catalog);button(c,MIXER_SELECT);ack(c);assert(accepted.source[0].fx.count==1&&!accepted.track[0].fx.count&&!accepted.input.fx.count);
 button(c,MIXER_SELECT);assert(view(c).fx_parameters);
 struct mixer_fx_monitor packet={.channel=10,.slot=0,.input_peak=.5f};mixer_control_fx_monitor(c,&packet,1000);struct mixer_view_state s;mixer_control_view(c,1001,&s);assert(s.fx_signal);
 button(c,MIXER_B1);button(c,MIXER_B1);assert(view(c).source_tab==0);button(c,MIXER_B3);assert(view(c).source_tab==2);
 cc(c,0x12,127);ack(c);assert(accepted.source_output[0]==8);
 button(c,MIXER_SELECT);cc(c,0x64,127);ack(c);assert(accepted.source_output[0]==7);button(c,MIXER_SELECT);
 button(c,MIXER_B3);ack(c);assert(!accepted.source_monitor[0]);button(c,MIXER_MUTE);ack(c);assert(accepted.source[0].mix.mute);
 pad(c,14,1);pad(c,14,0);button(c,MIXER_B3);cc(c,0x64,1);assert(view(c).cursor==1);
 rear_busy=1;button(c,MIXER_SELECT);assert(!view(c).project->source_split);rear_busy=0;button(c,MIXER_SELECT);ack(c);assert(accepted.source_split&&rear_values[0][REAR_MODE]==REAR_DUAL);
 button(c,MIXER_B1);button(c,MIXER_B2);button(c,MIXER_SELECT);button(c,MIXER_SELECT);ack(c);assert(accepted.source[2].fx.count==1);button(c,MIXER_SELECT);
 mixer_control_fx_monitor(c,&packet,1000);mixer_control_view(c,1001,&s);assert(!s.fx_signal);
 packet.channel=12;mixer_control_fx_monitor(c,&packet,1000);mixer_control_view(c,1001,&s);assert(s.fx_signal);
 mixer_control_view(c,1300,&s);assert(!s.fx_signal);
 pad(c,8,1);pad(c,8,0);assert(view(c).source_page==2&&view(c).source_tab==1);
 pad(c,13,1);pad(c,13,0);assert(view(c).source_page==3&&view(c).project->source_split);cc(c,0x11,127);ack(c);assert(accepted.source[3].mix.pan==1&&accepted.source[2].mix.pan==0);
 pad(c,12,1);pad(c,12,0);uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).synth_page);button(c,MIXER_B1);assert(view(c).source_page==1&&!view(c).synth_page);
 assert(mixer_control_show_input(c,2)&&!view(c).source_page);mixer_control_destroy(c);
 puts("PASS source MIX/FX/Route UI, separate FX ownership, output and monitor, stored Stereo/Split, busy guard, FX pads and stale/wrong-source spectrum rejection");return 0;
}

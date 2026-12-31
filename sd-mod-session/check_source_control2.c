#define main legacy_mixer_checks
#define am_external_instrument_count legacy_am_external_instrument_count
#define am_external_instrument_state legacy_am_external_instrument_state
#define workflow_synth_live_slot legacy_workflow_synth_live_slot
#define am_synth_track_slot_id legacy_am_synth_track_slot_id
#include "check_mixer_control.c"
#undef am_external_instrument_count
#undef am_external_instrument_state
#undef workflow_synth_live_slot
#undef am_synth_track_slot_id
#undef main
#include "src/source_channel.h"
#include "src/mixer_surface.h"
#include "src/source_input.h"
#include "src/rear_audio.h"
int rear_native_source_set(int value){if(rear_busy)return 0;rear_source=(unsigned)value;return 1;}
void source_channel_peaks(unsigned id,float out[2]){assert(id<4);out[0]=out[1]=0;}
static unsigned external_monitor=2,curve_setting;
unsigned music_mixer_fader_curve(void){return curve_setting;}
static unsigned input_mode=1,sample_synth_selected;
unsigned input_fx_mode(void){return input_mode;}
void input_fx_set_mode(unsigned value){input_mode=value;}
int rear_native_use_synth(void){if(rear_busy)return 0;input_mode=2;return 1;}
int sample_record_ui_input_source(unsigned synth){if(rear_busy)return 0;sample_synth_selected=synth;return 1;}
static struct mixer_control*input_owner;
int sample_record_mix_set(unsigned source,unsigned field,float value){return mixer_control_source_set(input_owner,source,field,value);}
int sample_record_mix_snapshot(struct mixer_project*out,int*pending){*pending=0;if(!input_owner)return 0;*out=*view(input_owner).project;return 1;}
static unsigned shared_tap=1;
static const struct fx_catalog_entry instrument_entries[2]={{.id=0x58000001,.name="One"},{.id=0x58000002,.name="Two"}};
unsigned am_external_instrument_count(void){return 2;}
const struct fx_catalog_entry*am_external_instrument_at(unsigned i){return i<2?instrument_entries+i:NULL;}
uint32_t am_external_snapshot_id(uint64_t ref){return ref==91?0x58000002:ref==90?0x58000001:0;}
uint64_t am_external_instrument_state(unsigned i){return i<2?90+i:0;}
unsigned sample_record_ui_record_tap(void){return shared_tap;}
int sample_record_ui_record_tap_set(unsigned tap){if(rear_busy||tap>2)return 0;shared_tap=tap;return 1;}
int rear_native_monitor(void){return (int)external_monitor;}
int rear_native_monitor_set(unsigned mode){if(mode>2)return 0;external_monitor=mode;return 1;}
static unsigned navigation_live_slot;
unsigned workflow_synth_live_slot(void){return navigation_live_slot;}
uint64_t am_synth_track_slot_id(unsigned slot){return slot?1000u+slot:0;}
static void synth_knob_navigation(void){
 for(unsigned external=0;external<2;++external)for(unsigned slot=0;slot<2;++slot){
  navigation_live_slot=slot?3u:0u;mixer_defaults(&accepted);++revision;++epoch;
  if(external){accepted.external_instrument_count=1;accepted.external_instrument[0].id=slot?1003:0;accepted.external_instrument[0].state=91;}
  struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
  assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
  pad(c,8,1);pad(c,8,0);button(c,MIXER_B2);assert(view(c).synth_page);
  unsigned unchanged=submissions;
  button(c,MIXER_LEVELS);assert(view(c).synth_keys&&!view(c).synth_keys_setup&&view(c).synth_page);
  unsigned page=view(c).synth_cursor;
  button(c,MIXER_B2);assert(view(c).synth_keys_setup&&view(c).synth_keys);
  if(external){
   uint64_t t=mixer_control_ticket(c);assert(mixer_control_button(c,MIXER_LOOP,1,t));
   assert(!view(c).synth_pick);pad(c,12,1);pad(c,12,0);
   assert(mixer_control_button(c,MIXER_LOOP,0,t));assert(view(c).synth_cursor==page&&view(c).synth_keys_setup);
   button(c,MIXER_BANK_NEXT);assert(view(c).synth_cursor==page);
  }
  button(c,MIXER_B2);assert(!view(c).synth_keys_setup&&view(c).synth_keys);
  button(c,MIXER_LEVELS);assert(!view(c).synth_keys&&!view(c).synth_keys_setup);
  assert(submissions==unchanged);button(c,MIXER_KNOB);
  assert(mixer_control_active(c)&&!view(c).synth_page&&!view(c).source_page&&view(c).page==MIXER_OVERVIEW);
  assert(!mixer_control_exit_requested(c)&&submissions==unchanged);
  pad(c,8,1);pad(c,8,0);button(c,MIXER_B2);assert(view(c).synth_page);
  uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_KNOB);mixer_control_button(c,MIXER_SHIFT,0,ticket);
  assert(mixer_control_active(c)&&!view(c).synth_page&&view(c).source_page==1&&view(c).source_tab==1&&view(c).page==MIXER_KNOB_FX);
  assert(!view(c).fx_parameters&&!view(c).fx_catalog&&submissions==unchanged);
  assert(accepted.external_instrument_count==external&&(!external||accepted.external_instrument[0].state==91));
  mixer_control_destroy(c);
 }navigation_live_slot=0;
 puts("PASS Synth Knob FX -> full Mixer; Shift+Knob FX -> Synth channel FX, paired edges, builtin/external and input/Arrange bindings retained");
}
static void erase_slots(void){
 /* All four physical top pads target their own FX slot while Erase is held. */
 mixer_defaults(&accepted);struct fx_stage stage={0};stage.kind=FX_STAGE_EQ;stage.eq.count=1;stage.eq.band[0]=(struct fx_eq_band){1000,0,1,FX_EQ_BELL,1};
 accepted.track[0].fx.count=4;for(unsigned i=0;i<4;++i)accepted.track[0].fx.stage[i]=stage;
 ++revision;++epoch;uint64_t ticket;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
 for(unsigned slot=0;slot<4;++slot){
  ticket=mixer_control_ticket(c);assert(mixer_control_button(c,MIXER_ERASE,1,ticket));
  pad(c,12+slot,1);pad(c,12+slot,0);assert(!view(c).fx_delete&&view(c).fx_slot==slot);
  assert(mixer_control_button(c,MIXER_ERASE,0,ticket));ack(c);
  assert(accepted.track[0].fx.stage[slot].kind==FX_STAGE_EMPTY);
  for(unsigned j=slot+1;j<4;++j)assert(accepted.track[0].fx.stage[j].kind==FX_STAGE_EQ);
 }
 ticket=mixer_control_ticket(c);assert(mixer_control_button(c,MIXER_ERASE,1,ticket));pad(c,15,1);pad(c,15,0);assert(mixer_control_button(c,MIXER_ERASE,0,ticket));assert(!view(c).fx_delete&&!view(c).fx_catalog&&!accepted.track[0].fx.count);
 mixer_control_destroy(c);
 puts("PASS Erase + pads 13-16 removes exactly one FX immediately");
}
int main(int argc,char **argv){
 erase_slots();
 if(argc==2&&!strcmp(argv[1],"--erase-only"))return 0;
 synth_knob_navigation();
 for(unsigned input=0;input<3;++input){rear_source=(unsigned[]){0,1,5}[input];unsigned original=rear_source;
  assert(!mixer_input_row_apply(5,0,1,127)&&input_mode==2&&sample_synth_selected&&rear_source==original);
  assert(!mixer_input_row_apply(5,0,0,0)&&input_mode==2&&rear_source==original);
  rear_busy=1;assert(mixer_input_row_apply(5,0,1,0)&&input_mode==2&&rear_source==original);rear_busy=0;
  assert(!mixer_input_row_apply(5,-1,0,0)&&input_mode==1&&!sample_synth_selected&&rear_source==5);
 }
 assert(mixer_view_source_route_max(0,0)==3);
 puts("PASS persistent Synth choice in Input menu, selection never chooses Mic, source unchanged, exclusive Audio capture and busy guard");
 mixer_defaults(&accepted);++revision;++epoch;struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,48000);assert(c);
 assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));
 rear_source=5;pad(c,8,1);pad(c,8,0);assert(view(c).source_page==1&&view(c).source_tab==0);
 assert(!mixer_control_button(c,MIXER_LOOP,1,mixer_control_ticket(c)));assert(!mixer_control_button(c,MIXER_LOOP,0,mixer_control_ticket(c)));
 cc(c,0x14,86);ack(c);assert(accepted.source[0].mix.level_db<0&&accepted.input.mix.level_db==0&&accepted.track[0].mix.level_db==0);
 button(c,MIXER_KNOB);assert(view(c).source_tab==1&&view(c).page==MIXER_KNOB_FX);
 button(c,MIXER_PAD_FX);assert(view(c).source_page==1&&view(c).page==MIXER_KNOB_FX);
 button(c,MIXER_SELECT);assert(view(c).fx_catalog);button(c,MIXER_SELECT);ack(c);assert(accepted.source[0].fx.count==1&&!accepted.track[0].fx.count&&!accepted.input.fx.count);
 button(c,MIXER_SELECT);assert(view(c).fx_parameters);
 struct mixer_fx_monitor packet={.channel=10,.slot=0,.input_peak=.5f};mixer_control_fx_monitor(c,&packet,1000);struct mixer_view_state s;mixer_control_view(c,1001,&s);assert(s.fx_signal);
 button(c,MIXER_B3);ack(c);assert(accepted.source[0].mix.solo);button(c,MIXER_B3);ack(c);assert(!accepted.source[0].mix.solo);
 button(c,MIXER_B1);button(c,MIXER_B1);assert(view(c).source_tab==0);
 unsigned before_open=submissions;button(c,MIXER_B2);assert(view(c).synth_page&&!view(c).synth_plugin_browser&&!view(c).synth_keys_setup);
 button(c,MIXER_B1);assert(view(c).source_page==1&&!view(c).synth_page);mixer_control_tick(c);assert(submissions==before_open);
 cc(c,0x11,127);ack(c);assert(accepted.source_output[0]==8);
 cc(c,0x11,100);ack(c);assert(accepted.source_output[0]==7);
 assert(accepted.source_monitor[0]);cc(c,0x12,0);ack(c);assert(!accepted.source_monitor[0]);button(c,MIXER_MUTE);ack(c);assert(accepted.source[0].mix.mute);
 pad(c,9,1);pad(c,9,0);assert(view(c).source_page==2&&rear_source==5);button(c,MIXER_B2);cc(c,0x64,1);cc(c,0x64,1);assert(view(c).cursor==2);
 rear_busy=1;button(c,MIXER_SELECT);cc(c,0x64,1);button(c,MIXER_SELECT);assert(view(c).input_edit&&!view(c).project->source_split);rear_busy=0;button(c,MIXER_SELECT);ack(c);assert(accepted.source_split&&rear_values[0][REAR_MODE]==REAR_DUAL);
 button(c,MIXER_SELECT);cc(c,0x64,1);assert(rear_values[0][REAR_MODE]==REAR_DUAL);button(c,MIXER_SELECT);ack(c);assert(rear_values[0][REAR_MODE]==REAR_MIX);
 button(c,MIXER_SELECT);cc(c,0x64,127);button(c,MIXER_SELECT);ack(c);assert(rear_values[0][REAR_MODE]==REAR_DUAL);
 cc(c,0x64,127);cc(c,0x64,127);assert(view(c).cursor==0);button(c,MIXER_SELECT);
 rear_busy=1;cc(c,0x64,127);button(c,MIXER_SELECT);assert(rear_source==5&&view(c).input_edit);rear_busy=0;button(c,MIXER_SELECT);assert(rear_source==1);button(c,MIXER_SELECT);cc(c,0x64,127);assert(rear_source==1);button(c,MIXER_SELECT);assert(rear_source==0);
 button(c,MIXER_KNOB);button(c,MIXER_SELECT);button(c,MIXER_SELECT);ack(c);assert(accepted.source[2].fx.count==1);button(c,MIXER_SELECT);
 mixer_control_fx_monitor(c,&packet,1000);mixer_control_view(c,1001,&s);assert(!s.fx_signal);
 packet.channel=12;mixer_control_fx_monitor(c,&packet,1000);mixer_control_view(c,1001,&s);assert(s.fx_signal);
 mixer_control_view(c,1300,&s);assert(!s.fx_signal);
 pad(c,12,1);pad(c,12,0);assert(view(c).source_page==2&&view(c).source_tab==1);
 pad(c,10,1);pad(c,10,0);assert(view(c).source_page==3&&view(c).source_tab==1&&rear_source==0);
 button(c,MIXER_KNOB);cc(c,0x10,127);ack(c);assert(accepted.source[3].mix.pan==1&&accepted.source[2].mix.pan==0);
 button(c,MIXER_KNOB);pad(c,11,1);pad(c,11,0);assert(!view(c).source_page&&view(c).master==1&&view(c).page==MIXER_KNOB_FX);
 pad(c,8,1);pad(c,8,0);button(c,MIXER_KNOB);uint64_t ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).synth_page&&view(c).synth_plugin_browser&&view(c).synth_plugin_index==0);button(c,MIXER_B1);assert(view(c).source_page==1&&!view(c).synth_page);
 /* Replacement is explicit; cancel retains the chosen state and K2/K3 routing. */
 mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);
 cc(c,0x64,2);button(c,MIXER_SELECT);ack(c);assert(accepted.external_instrument_count==1&&accepted.external_instrument[0].state==91);
 button(c,MIXER_B1);before_open=submissions;button(c,MIXER_B2);assert(view(c).synth_external==91&&!view(c).synth_plugin_browser&&!view(c).synth_keys_setup);button(c,MIXER_B1);
 mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B2);mixer_control_button(c,MIXER_SHIFT,0,ticket);assert(view(c).synth_plugin_index==2);
 cc(c,0x64,127);button(c,MIXER_B1);mixer_control_tick(c);assert(submissions==before_open&&accepted.external_instrument[0].state==91&&accepted.source_output[0]==7&&!accepted.source_monitor[0]);
 puts("PASS Synth B2 Open / Shift+B2 Instrument: builtin and external editor, current instrument highlight, cancel without mutation; K2/K3 and Rear Route retained");
 s=view(c);assert(mixer_surface_fx_channel(&s)==&s.project->source[0]);
 for(unsigned i=0;i<8;++i)assert(mixer_surface_light_pad(&s,i)==i);
 for(unsigned i=0;i<4;++i){assert(mixer_surface_light_pad(&s,8+i)==12+i);assert(mixer_surface_light_pad(&s,12+i)==8+i);}
 s.synth_page=1;s.source_page=0;s.master=2;s.input_tab=2;s.page=MIXER_KNOB_FX;assert(!mixer_surface_stock_pads(&s)&&mixer_surface_fx_channel(&s)==&s.project->source[0]);
 s.synth_keys=1;for(unsigned i=0;i<16;++i)assert(mixer_surface_light_pad(&s,i)==i);s.synth_keys=0;s.synth_pick=1;for(unsigned i=0;i<16;++i)assert(mixer_surface_light_pad(&s,i)==i);
 button(c,MIXER_B3);ack(c);assert(accepted.source[0].mix.solo);ticket=mixer_control_ticket(c);mixer_control_button(c,MIXER_SHIFT,1,ticket);button(c,MIXER_B3);mixer_control_button(c,MIXER_SHIFT,0,ticket);ack(c);assert(!accepted.source[0].mix.solo);
 assert(mixer_control_show_input(c,2)&&!view(c).source_page);mixer_control_close(c);
 struct mixer_project snapshot;int pending;assert(mixer_control_source_snapshot(c,&snapshot,&pending)&&!pending);
 assert(mixer_control_source_set(c,2,0,-12));assert(mixer_control_source_set(c,2,1,.5f));assert(mixer_control_source_set(c,2,2,8));
 assert(mixer_control_source_snapshot(c,&snapshot,&pending)&&pending&&snapshot.source[2].mix.level_db==-12);ack(c);assert(accepted.source[2].mix.level_db==-12&&accepted.source[2].mix.pan==.5f&&accepted.source_output[2]==8);
 assert(!mixer_control_source_set(c,4,0,0)&&!mixer_control_source_set(c,2,0,-61)&&!mixer_control_source_set(c,2,2,8.5f));
 assert(mixer_control_open(c,1,0));pad(c,9,1);pad(c,9,0);cc(c,0x12,0);ack(c);assert(external_monitor==0&&!accepted.source_monitor[1]&&!accepted.source_monitor[2]&&!accepted.source_monitor[3]);
 external_monitor=1;ack(c);assert(accepted.source_monitor[1]&&accepted.source_monitor[2]&&accepted.source_monitor[3]);
 cc(c,0x12,127);ack(c);assert(external_monitor==2);
 input_owner=c;rear_source=1;
 assert(!mixer_input_row_apply(6,0,1,127));assert(view(c).project->source_split&&rear_values[0][REAR_MODE]==REAR_MIX);ack(c);
 assert(accepted.source_split&&rear_values[0][REAR_MODE]==REAR_MIX);
 assert(mixer_control_source_set(c,2,1,0)&&mixer_control_source_set(c,3,1,0));ack(c);
 assert(rear_values[0][REAR_MODE]==REAR_MIX&&accepted.source[2].mix.pan==0&&accepted.source[3].mix.pan==0);
 assert(!mixer_input_row_apply(6,0,2,0));ack(c);assert(!accepted.source_split&&rear_values[0][REAR_MODE]==REAR_STEREO);
 input_owner=NULL;mixer_control_destroy(c);
 puts("PASS Input Config L+R Mix: independent Mixer L/R sources, centered pan retained, Mix survives unrelated Mixer acknowledgements, Stereo restores shared source");
 mixer_defaults(&accepted);++revision;++epoch;c=mixer_control_create(&ops,48000);assert(c);assert(mixer_control_confirm(c,&accepted,revision,epoch)&&mixer_control_open(c,1,0));mixer_control_set_fx_editing(c,1);
 pad(c,9,1);pad(c,9,0);button(c,MIXER_KNOB); /* Input page: K1 pan, K2 output, fader level, K3 monitor. */
 cc(c,0x10,0);ack(c);assert(accepted.source[1].mix.pan==-1);
 cc(c,0x11,127);ack(c);assert(accepted.source_output[1]==8);
 cc(c,0x14,103);ack(c);assert(accepted.source[1].mix.level_db==0);
 cc(c,0x12,0);ack(c);assert(!accepted.source_monitor[1]);assert(mixer_control_reset(c,0x12,0,mixer_control_ticket(c)));ack(c);assert(accepted.source_monitor[1]);cc(c,0x14,0);ack(c);assert(!isfinite(accepted.source[1].mix.level_db));assert(mixer_control_reset(c,0x14,0,mixer_control_ticket(c)));ack(c);assert(accepted.source[1].mix.level_db==0);
 assert(mixer_control_reset(c,0x10,0,mixer_control_ticket(c)));ack(c);assert(accepted.source[1].mix.pan==0);
 assert(mixer_control_reset(c,0x11,0,mixer_control_ticket(c)));ack(c);assert(accepted.source_output[1]==0);
 curve_setting=3;mixer_control_takeover(c,0,0,0);cc(c,0x14,0);cc(c,0x14,40);ack(c);assert(accepted.source[1].mix.level_db==0);
 cc(c,0x14,88);ack(c);cc(c,0x14,89);ack(c);assert(fabsf(accepted.source[1].mix.level_db-.125f)<.00001f);
 curve_setting=0;cc(c,0x14,40);ack(c);assert(fabsf(accepted.source[1].mix.level_db-.125f)<.00001f);mixer_control_takeover(c,2,2,2);
 mixer_control_close(c);mixer_control_destroy(c);
 puts("PASS source K1 pan/K2 output/fader level/K3 monitor and resets");
 puts("PASS source MIX/FX/Route UI, separate FX ownership, output and monitor, stored Stereo/Split, busy guard, FX pads and stale/wrong-source spectrum rejection");return 0;
}

/* Actual Mixer control/input + Sample Record UI owner, with native I/O seams.
 * No audio or hardware claim: PCM engine is checked by check_sample_record_start. */
#define main recorder_ui_legacy_main
#include "check_sample_record_ui.c"
#undef main
#include "src/mixer_control.h"
#include "src/mixer_input.h"
static unsigned midi_ensures,audio_down,audio_up,midi_down;
void am_synth_note(unsigned note,unsigned velocity,int down){(void)note;(void)velocity;(void)down;}
void am_synth_keys_set(int enabled){keys=enabled!=0;}
unsigned rear_setting(unsigned source,unsigned field){(void)source;(void)field;return 0;}
int workflow_synth_record_ensure(void){++midi_ensures;return 1;}
int workflow_synth_record_toggle(void){return 1;}
void workflow_synth_record_stop(void){}
int workflow_synth_record_target(unsigned*pad){*pad=37;return 1;}
int workflow_synth_input_midi(void){return !sample_record_ui_mixer_capturing();}
int workflow_synth_pad(unsigned key,unsigned pitch,unsigned velocity,int down){(void)key;(void)pitch;(void)velocity;if(down)++midi_down;return 1;}
int workflow_synth_audio_pad_queue(unsigned key,unsigned pitch,unsigned velocity,int down){assert(key<16);(void)pitch;(void)velocity;if(down)++audio_down;else ++audio_up;return 1;}
static int submit(void*u,const struct mixer_project*p,uint64_t old,uint64_t*next){(void)u;(void)p;*next=old+1;return 1;}
int main(void){
 mixer_defaults(&model);sample_record_ui_tick(0);
 struct mixer_control_ops ops={NULL,submit};struct mixer_control*c=mixer_control_create(&ops,44100);
 assert(c&&mixer_control_confirm(c,&model,1,1)&&mixer_control_open(c,1,0));uint64_t ticket=mixer_control_ticket(c);
 assert(mixer_control_pad(c,8,1,ticket)&&mixer_control_pad(c,8,0,ticket));
 assert(mixer_input_button(c,0x28,1,ticket)&&mixer_input_button(c,0x28,0,ticket));
 struct mixer_view_state view;mixer_control_view(c,0,&view);assert(view.synth_page&&view.synth_keys);
 unsigned before=starts;
 assert(!mixer_input_button(c,0x50,1,ticket)&&!mixer_input_button(c,0x50,0,ticket)); /* Native Seq Rec owns MIDI/transport. */
 assert(midi_ensures==1&&starts==before&&strstr(mixer_control_message(c),"C06"));
 bank_probe=1;for(unsigned i=0;i<8;++i)bank_used[i]=65535;bank_used[2]&=~(1u<<6);
 assert(mixer_input_button(c,0x49,1,ticket)&&mixer_input_button(c,0x49,0,ticket));
 assert(starts==before+1&&sample_record_ui_mixer_capturing()&&started.row[0].pad==38&&started.to_seq);
 assert(mixer_control_pad(c,0,1,ticket)&&mixer_control_pad(c,0,0,ticket)&&audio_down==1&&audio_up==1&&!midi_down);
 assert(mixer_input_button(c,0x50,1,ticket)&&mixer_input_button(c,0x50,0,ticket)&&midi_ensures==1); /* No parallel MIDI take. */
 assert(!mixer_input_button(c,0x51,1,ticket)&&!mixer_input_button(c,0x51,0,ticket)); /* Save audio and forward native Stop. */
 assert(!native_busy);done=1;unsigned old_notes=notes;sample_record_ui_tick(0);assert(notes==old_notes+1&&!sample_record_ui_mixer_capturing());
 assert(!mixer_input_button(c,0x50,1,ticket)&&!mixer_input_button(c,0x50,0,ticket)&&midi_ensures==2);
 mixer_control_view(c,0,&view);assert(mixer_control_active(c)&&view.synth_page&&view.synth_keys);mixer_control_destroy(c);
 puts("PASS Mixer Synth buttons: Seq Record forwards MIDI with carrier location; Sample Record owns audio/free pad/To Seq; live keys use audio only; Stop saves + native Stop; no screen exit");
}

#define MPC_PAD_MIDI_RECORDING_TRIAL 1
#include "src/synth.c"
#include <assert.h>
#include <stdio.h>
static unsigned mode=1,mod=1,changes;
unsigned music_fx_mode_active(void){return mod;}
unsigned input_fx_mode(void){return mode;}
void input_fx_set_mode(unsigned v){mode=v;++changes;}
int rear_native_use_synth(void){input_fx_set_mode(2);return 1;}
int main(void){
 am_synth_note(60,100,1);assert(mode==1&&!changes);
 assert(am_synth_try_note(64,90,1));assert(mode==1&&!changes);
 struct am_synth_handle owned;assert(am_synth_owned_on(62,100,&owned));assert(mode==1&&!changes);assert(am_synth_owned_off(owned));
 am_synth_keys_set(1);assert(mode==1&&!changes);
 float l[256]={0},r[256]={0},energy=0;am_synth_render_add(l,r,256);
 for(unsigned i=0;i<256;++i){assert(isfinite(l[i])&&isfinite(r[i]));energy+=fabsf(l[i])+fabsf(r[i]);}assert(energy>0);
 am_synth_keys_set(0);am_synth_note(60,0,0);am_synth_note(64,0,0);
 mod=0;am_synth_note(67,100,1);assert(mode==2&&changes==1);
 puts("PASS real Synth MIDI/keys preserve Rear source in trial; legacy autoselect outside mod retained");return 0;
}

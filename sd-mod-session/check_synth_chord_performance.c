#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "src/chords.h"
#define MPC_PAD_MIDI_RECORDING_TRIAL 1
#include "src/synth.h"
#include "src/synth_archive.h"
const char *const music_note_names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
uint32_t music_service_rgb(unsigned role){return role;}
static unsigned sample_audio;
#include "src/synth_input_policy.h"
static unsigned mode,used[16],pitch_by_key[16],ons,offs,audio_ons,audio_offs;
unsigned am_synth_record_mode_get(void){return mode;}
int workflow_synth_input_midi(void){return am_synth_input_midi(mode,(int)sample_audio,0);}
int workflow_synth_record_ensure(void){return 1;}
int workflow_synth_pad(unsigned key,unsigned pitch,unsigned velocity,int down){assert(key<16&&pitch<128);if(down){assert(!used[key]&&velocity);used[key]=1;pitch_by_key[key]=pitch;++ons;}else{if(used[key]){used[key]=0;++offs;}}return 1;}
uint64_t am_synth_pad_info(unsigned key,unsigned*out){assert(key==0);*out=60;return 0;}
int am_synth_owned_on(unsigned pitch,unsigned velocity,struct am_synth_handle*out){assert(pitch<128&&velocity);memset(out,0,sizeof *out);++audio_ons;return 1;}
int am_synth_owned_off(struct am_synth_handle handle){(void)handle;++audio_offs;return 1;}
static unsigned perf[2][3]={{0,1,0},{0,1,0}};
unsigned music_performance(unsigned bank,unsigned field){assert(bank<=1&&field<3);return perf[bank][field];}
int music_set_performance(unsigned bank,unsigned field,unsigned value){assert(bank<=1&&field<3);perf[bank][field]=value;return 1;}
void workflow_performance_cancel(unsigned bank){assert(bank<=1);}
#include "src/synth_chords.inc"
#define MPC_CHORDS 1
static unsigned key_palette_calls;
static int synth_keys_light(unsigned pad,uint64_t*out){if(pad>=16)return 0;++key_palette_calls;*out=0x123456;return 1;}
#include "src/performance_pad_light.inc"
static unsigned count(void){unsigned n=0;for(unsigned i=0;i<16;++i)n+=used[i];return n;}
int main(void){
 for(unsigned scope=0;scope<2;++scope){chords_scope_set(scope);chords_open();struct chord_config c;chords_get(&c);assert(!c.latch);chords_set(CHORD_LATCH,1);chords_close();chords_open();chords_get(&c);assert(!c.latch);chords_close();}
 chords_scope_set(1);chords_context(0,0,0,0,1);chords_open();struct chord_config opened;chords_get(&opened);assert(!opened.latch);uint64_t serial=chords_session();
 workflow_synth_chords_pad(0,1,100,serial);assert(count()==3&&ons==3);
 workflow_synth_chords_pad(2,1,100,serial);assert(count()==4&&ons==4);
 workflow_synth_chords_pad(13,1,100,serial);assert(count()==5&&ons==5&&offs==0);
 workflow_synth_chords_pad(13,0,0,serial);assert(count()==4&&offs==1);
 chords_set(CHORD_INVERSION,2);workflow_synth_chords_tick();assert(count()==5);
 workflow_synth_chords_pad(0,0,0,serial);assert(count()==3);
 workflow_synth_chords_pad(2,0,0,serial);assert(!count()&&offs==ons);
 puts("PASS live Synth revoice: held quality applies on Down/Up, inversion updates without retrigger, shared tones and all Offs balanced");
 chords_reset();workflow_synth_chords_pad(0,1,100,serial);workflow_synth_chords_arp_gate(1,1);assert(!count());int pool[16];assert(workflow_synth_chords_arp_notes(pool,16,NULL)==3);
 assert(workflow_synth_chords_arp_emit(pool[0],1,1)&&count()==1);assert(workflow_synth_chords_arp_emit(pool[0],0,1)&&!count());workflow_synth_chords_arp_gate(0,1);assert(count()==3);
 chords_close();workflow_synth_chords_tick();assert(!count());workflow_synth_chords_pad(0,1,100,serial);assert(!count());
 /* Both RGB send paths use the actual shared priority helper. */
 uint64_t light;unsigned previous_keys=key_palette_calls;
 assert(performance_pad_light(0,&light)&&light==0x123456);
 assert(key_palette_calls==previous_keys+1);
 chords_open();chords_context(0,0,0,0,1);previous_keys=key_palette_calls;
 for(unsigned pad=0;pad<16;++pad){uint64_t expected;assert(chords_light(pad,&expected)&&performance_pad_light(pad,&light)&&light==expected);}
 assert(key_palette_calls==previous_keys);
 uint64_t idle;assert(performance_pad_light(0,&idle));chords_roots(1,0);assert(performance_pad_light(0,&light)&&light!=idle);
 assert(performance_pad_light(8,&idle));chords_parameter(8,1);assert(performance_pad_light(8,&light)&&light!=idle);chords_parameter(8,0);
 chords_close();assert(performance_pad_light(0,&light)&&light==0x123456);
 puts("PASS Synth Chords RGB priority: all 16 pads use chord colours, held root and extension update, close restores keys");
 mode=AM_SYNTH_RECORD_AUDIO;chords_open();serial=chords_session();workflow_synth_chords_pad(0,1,100,serial);assert(audio_ons==3);chords_close();workflow_synth_chords_tick();assert(audio_offs==3);
 mode=AM_SYNTH_RECORD_MIDI;sample_audio=1;unsigned midi_before=ons,audio_before=audio_ons;chords_open();serial=chords_session();workflow_synth_chords_pad(0,1,100,serial);assert(ons==midi_before&&audio_ons==audio_before+3);chords_close();workflow_synth_chords_tick();assert(audio_ons==audio_offs&&!count());
 mode=AM_SYNTH_RECORD_MIDI;sample_audio=0;chords_open();serial=chords_session();
 for(unsigned root=0;root<8;++root)workflow_synth_chords_pad(root,1,100,serial);
 assert(count()==12);for(unsigned pad=8;pad<12;++pad)workflow_synth_chords_pad(pad,1,100,serial);
 assert(workflow_synth_chords_error()==1&&count()<=16);
 for(unsigned pad=8;pad<12;++pad)workflow_synth_chords_pad(pad,0,0,serial);
 assert(!workflow_synth_chords_error()&&count()==12);
 for(unsigned root=0;root<8;++root)workflow_synth_chords_pad(root,0,0,serial);
 assert(!count()&&ons==offs);chords_close();workflow_synth_chords_tick();
 puts("PASS live chord capacity: rejected oversized voicing keeps owned notes, valid voicing clears error, all final key-ups balanced");
 puts("PASS Synth Chords: real chord transitions, deduplicated shared tones, press-time releases, 16-key Recorder ownership, arp handoff, Audio ownership, close and stale session rejection");
}

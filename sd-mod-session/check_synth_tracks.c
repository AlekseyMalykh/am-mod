#include "src/synth_tracks.h"
#include "src/synth_sequence.h"
#include "src/synth_values.h"
#include "src/mixer_buses.h"
#include <assert.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
void old_am_synth_param_set(unsigned,unsigned);void old_am_synth_note(unsigned,unsigned,int);void old_am_synth_render_add(float*,float*,unsigned);
static _Atomic uint64_t epoch=10;
uint64_t pt_epoch(void){return atomic_load(&epoch);}
static float energy[9];
static int emit(void*unused,unsigned output,const float*l,const float*r,unsigned n){assert(output<=8);if(unused)assert(mixer_buses_accumulate_destination(unused,output,l,r)==MIXER_BUS_OK);for(unsigned i=0;i<n;++i){assert(isfinite(l[i])&&isfinite(r[i]));energy[output]+=fabsf(l[i])+fabsf(r[i]);}return 1;}
static void block(void){memset(energy,0,sizeof energy);assert(am_synth_tracks_render(512,emit,NULL));}
static float row_left,row_right;
static int emit_row(void*unused,unsigned output,const float*l,const float*r,unsigned n){(void)unused;assert(output==7);for(unsigned i=0;i<n;++i){row_left+=fabsf(l[i]);row_right+=fabsf(r[i]);}return 1;}
static void check_row_mix(void){
 struct am_track_synth c={0};c.id=900;c.carrier=124;c.output=7;c.parameters[1]=110;c.parameters[4]=127;c.parameters[6]=100;c.parameters[21]=127;
 float baseline=0;for(unsigned pass=0;pass<4;++pass){c.level=pass==1?-60:pass==3?-600:0;c.pan=pass==2?-50:0;am_synth_tracks_clear();assert(am_synth_tracks_publish("program",10,7,&c,1));unsigned slot;assert(am_synth_track_slot(c.id,10,&slot));struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));row_left=row_right=0;assert(am_synth_tracks_render(512,emit_row,NULL));float sum=row_left+row_right;if(!pass){baseline=sum;assert(baseline>1);}else if(pass==1)assert(fabsf(sum/baseline-powf(10.f,-6.f/20.f))<.0001f);else if(pass==2)assert(row_left>1&&row_right<.00001f);else assert(!sum);
 c.level=0;c.pan=50;assert(am_synth_tracks_publish("program",10,7,&c,1)&&am_synth_instance_owned_off(slot,h));}
 am_synth_tracks_clear();puts("PASS Synth row mix: actual PCM attenuation, pan, mute and Mixer output; live mix changes preserve held voice ownership");
}
static void check_input_synth(void){
 struct am_track_synth c={0};c.id=901;c.carrier=124;c.output=7;c.follow_input=1;c.parameters[1]=110;c.parameters[4]=127;c.parameters[6]=100;c.parameters[21]=127;
 for(unsigned p=0;p<36;++p)am_synth_param_set(p,c.parameters[p]);
 am_synth_tracks_clear();assert(am_synth_tracks_publish("program",10,7,&c,1));unsigned slot;assert(am_synth_track_slot(c.id,10,&slot)&&am_synth_track_follows_input(c.id));struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));block();assert(energy[7]>1);
 am_synth_param_set(0,2);am_synth_param_set(1,72);block();assert(am_synth_instance_param_get(slot,0)==2&&am_synth_instance_param_get(slot,1)==72&&energy[7]>0);
 for(unsigned i=0;i<3;++i)block();
 assert(am_synth_instance_param_set(slot,1,10));block();assert(am_synth_instance_param_get(slot,1)==72);
 unsigned char cc[3]={(unsigned char)(0xb0|am_synth_param_get(7)),71,91};unsigned activity=am_synth_instance_activity(0);
 am_synth_midi(cc,3);float ml[256]={0},mr[256]={0};am_synth_render_add(ml,mr,256);
 assert(am_synth_instance_activity(0)!=activity);block();assert(am_synth_instance_param_get(slot,1)==91);
 puts("PASS followed Synth parameters: stable cache, independent target edit restored, MIDI CC wakes and reaches Arrange on next callback");
 assert(am_synth_instance_owned_off(slot,h));c.follow_input=0;assert(am_synth_tracks_publish("program",10,7,&c,1));am_synth_param_set(1,60);block();assert(!am_synth_track_follows_input(c.id)&&am_synth_instance_param_get(slot,1)==110);am_synth_tracks_clear();
 puts("PASS common Synth: Mixer parameter changes reach held Arrange voice on next buffer; exact release ownership retained; legacy independent preset unaffected");
}
int main(void){
 /* Primary engine retains the existing DSP for notes and all parameter pages. */
 for(unsigned p=0;p<36;++p){unsigned v=am_synth_param_get(p);am_synth_param_set(p,v);old_am_synth_param_set(p,v);}
 for(unsigned pass=0;pass<4;++pass){unsigned values[8]={pass,80+pass*10,3,7,90,8,105,pass};unsigned ids[8]={0,1,2,3,4,5,6,17};
  for(unsigned i=0;i<8;++i){am_synth_param_set(ids[i],values[i]);old_am_synth_param_set(ids[i],values[i]);}
  am_synth_note(48+pass*7,87,1);old_am_synth_note(48+pass*7,87,1);
  for(unsigned i=0;i<30;++i){float a[512]={0},b[512]={0},c[512]={0},d[512]={0};am_synth_render_add(a,b,512);old_am_synth_render_add(c,d,512);assert(!memcmp(a,c,sizeof a)&&!memcmp(b,d,sizeof b));}
  am_synth_note(48+pass*7,0,0);old_am_synth_note(48+pass*7,0,0);
 }
 am_synth_note(60,99,1);old_am_synth_note(60,99,1);
 for(unsigned p=0;p<36;++p)for(unsigned edge=0;edge<2;++edge){unsigned v=edge?am_synth_parameter_max(p):0;assert(am_synth_value_valid(p,v)&&am_synth_param_value_valid(p,v));am_synth_param_set(p,v);old_am_synth_param_set(p,v);float a[512]={0},b[512]={0},c[512]={0},d[512]={0};am_synth_render_add(a,b,512);old_am_synth_render_add(c,d,512);assert(!memcmp(a,c,sizeof a)&&!memcmp(b,d,sizeof b));}
 am_synth_note(60,0,0);old_am_synth_note(60,0,0);
 check_row_mix();check_input_synth();
 struct am_track_synth configs[2]={0};for(unsigned i=0;i<2;++i){configs[i].id=101+i;configs[i].carrier=126-i;configs[i].output=1+i;configs[i].parameters[0]=i*2;configs[i].parameters[1]=110;configs[i].parameters[4]=127;configs[i].parameters[6]=100;configs[i].parameters[7]=15;configs[i].parameters[10]=1;configs[i].parameters[21]=127;}
 assert(am_synth_tracks_publish("program",10,7,configs,2));unsigned s1=0,s2=0;assert(am_synth_track_slot(101,10,&s1)&&am_synth_track_slot(102,10,&s2)&&s1!=s2);
 struct am_track_synth_route r1,r2;assert(am_synth_track_route(7,"program",126,&r1)&&am_synth_track_route(7,"program",125,&r2));assert(!am_synth_track_route(7,"other",126,&r1));
 struct am_synth_sequence p1={0},p2={0};p1.slot=s1;p2.slot=s2;assert(am_synth_sequence_configure(&p1,r1.serial)==1&&am_synth_sequence_configure(&p2,r2.serial)==1);
 struct am_midi_event note={0};note.velocity=100;note.duration=10000;
 struct am_synth_sequence_voice a={0},b={0};assert(am_synth_sequence_on(&p1,&a,p1.epoch,p1.transport,1,&note,0)==1&&am_synth_sequence_on(&p2,&b,p2.epoch,p2.transport,1,&note,0)==1);assert(a.handle.id!=b.handle.id&&!am_synth_instance_owned_off(s2,a.handle));block();assert(energy[1]>1&&energy[2]>1&&fabsf(energy[1]-energy[2])>.01f);
 struct am_synth_handle preview;assert(am_synth_instance_preview_on(s1,72,100,&preview));assert(am_synth_sequence_stop(&p1)==1);
 for(unsigned i=0;i<10;++i){block();}assert(energy[1]>1&&energy[2]>1);assert(am_synth_instance_owned_off(s1,preview));for(unsigned i=0;i<10;++i){block();}assert(energy[1]<.000001f&&energy[2]>1);
 configs[1].output=8;assert(am_synth_tracks_publish("program",10,7,configs,2));block();assert(!energy[2]&&energy[8]>1);struct am_track_synth_route after;assert(am_synth_track_route(7,"program",125,&after)&&after.serial==r2.serial&&after.slot==r2.slot);
 assert(am_synth_sequence_off(&p2,&b,p2.epoch,p2.transport,1)==1);for(unsigned i=0;i<10;++i){block();}assert(energy[8]<.000001f);
 struct am_synth_handle old,fresh;assert(am_synth_instance_owned_on(s1,60,100,&old));configs[0].id=303;assert(am_synth_tracks_publish("program",10,7,configs,2));assert(am_synth_instance_owned_on(s1,60,100,&fresh)&&am_synth_instance_owned_off(s1,old));block();assert(energy[1]>1);
 am_synth_tracks_export_enabled(1);struct am_synth_handle exported;assert(am_synth_instance_owned_on(s1,67,100,&exported));block();for(unsigned i=0;i<9;++i)assert(!energy[i]);memset(energy,0,sizeof energy);assert(am_synth_tracks_render_at(512,1,emit,NULL)&&energy[1]>1);block();for(unsigned i=0;i<9;++i)assert(!energy[i]);am_synth_tracks_export_enabled(0);block();assert(energy[1]<.000001f);
 struct am_synth_handle fill,held;assert(am_synth_instance_owned_on(s1,60,100,&fill)&&am_synth_instance_preview_on(s1,72,100,&held));block();struct am_synth_handle absent=fill;absent.id+=1000000;unsigned filled=0;for(unsigned i=0;i<100&&am_synth_instance_owned_off(s1,absent);++i)++filled;assert(filled==64&&!am_synth_instance_owned_off(s1,held));assert(am_synth_instance_preview_reset(s1));for(unsigned i=0;i<20;++i){block();}struct am_synth_state view;assert(am_synth_instance_peek(s1,&view)&&(view.notes[60/32]&(1u<<(60%32)))&&!(view.notes[72/32]&(1u<<(72%32))));assert(am_synth_instance_owned_off(s1,fill));
 /* Actual destination buses apply each track's mute/pan before the Master. */
 struct am_synth_handle mix1,mix2;assert(am_synth_instance_owned_on(s1,60,100,&mix1)&&am_synth_instance_owned_on(s2,67,100,&mix2));
 static struct mixer_project mixer;mixer_defaults(&mixer);mixer.track[0].mix.mute=1;mixer.track[7].mix.pan=-1;
 enum mixer_bus_result error;struct mixer_buses*bus=mixer_buses_prepare(&mixer,0,44100,512,NULL,&error);assert(bus&&error==MIXER_BUS_OK);
 assert(mixer_buses_begin(bus,512)==MIXER_BUS_OK);memset(energy,0,sizeof energy);assert(am_synth_tracks_render(512,emit,bus)&&energy[1]>1&&energy[8]>1);assert(mixer_buses_finish(bus,NULL,0)==MIXER_BUS_OK);
 struct mixer_pcm_view muted,panned,master;assert(mixer_buses_view(bus,0,&muted)&&mixer_buses_view(bus,7,&panned)&&mixer_buses_view(bus,9,&master));float audible=0;
 for(unsigned i=0;i<512;++i){assert(!muted.channel[0][i]&&!muted.channel[1][i]&&!panned.channel[1][i]);assert(fabsf(master.channel[0][i]-panned.channel[0][i])<.000001f&&!master.channel[1][i]);audible+=fabsf(panned.channel[0][i]);}assert(audible>1);mixer_buses_destroy(bus);
 atomic_store(&epoch,11);block();for(unsigned i=0;i<9;++i)assert(!energy[i]);assert(!am_synth_track_route(7,"program",126,&after));am_synth_tracks_clear();
 puts("PASS independent Synths: bit-identical legacy PCM, separate simultaneous timbres and parameters, unique ownership, sequence Off/Stop isolation, paired preview survives sequence reset, output changes without voice restart, real Mixer mute/pan/Master routing, stale Off and project isolation");return 0;
}

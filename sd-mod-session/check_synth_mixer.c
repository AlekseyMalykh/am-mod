#include "src/synth_mixer.h"
#include <assert.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
unsigned music_fx_mode_active(void){return 1;}
static _Atomic uint64_t project=10;
uint64_t pt_epoch(void){return atomic_load(&project);}
static unsigned created,destroyed,processing,fail_create,fx_blocks;
static unsigned external_calls,external_enabled,external_pending,muted_policy;
int pt_arr_synth_muted(uint64_t id,uint64_t epoch){return muted_policy&&epoch==10&&(!id||id==901);}
int am_external_instrument_active(unsigned slot){return !slot&&external_enabled;}
int am_external_instrument_pending(unsigned slot){return !slot&&external_enabled&&external_pending;}
int am_external_instrument_render(unsigned slot,uint64_t id,float*l,float*r,unsigned frames,const unsigned*notes,const unsigned*velocities,const uint64_t*tokens,unsigned count,float bend,float mod){
 (void)id;(void)notes;(void)velocities;(void)tokens;(void)bend;(void)mod;
 if(slot||!external_enabled)return 0;
 ++external_calls;external_pending=0;
 for(unsigned i=0;i<frames;++i){l[i]+=count?.25f:0;if(r)r[i]+=count?.25f:0;}
 am_synth_slot_quiet(0,frames,!count);return 1;
}
static void check_legacy_sleep(void){
 float l[256],r[256];external_enabled=1;am_synth_keys_set(0);am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);
 for(unsigned n=0;n<5600;++n){memset(l,0,sizeof l);memset(r,0,sizeof r);am_synth_render_add(l,r,256);}assert(am_synth_slot_sleeping(0));unsigned before=external_calls;
 for(unsigned n=0;n<10;++n){am_synth_render_add(l,r,256);}assert(external_calls==before);
 am_synth_keys_set(1);am_synth_render_add(l,r,256);assert(am_synth_slot_sleeping(0)&&external_calls==before);
 for(unsigned n=0;n<5600;++n){am_synth_render_add(l,r,256);}assert(am_synth_slot_sleeping(0));am_synth_keys_set(0);
 for(unsigned n=0;n<5600;++n){am_synth_render_add(l,r,256);}assert(am_synth_slot_sleeping(0));
 external_pending=1;am_synth_render_add(l,r,256);assert(!am_synth_slot_sleeping(0)&&!external_pending);
 for(unsigned n=0;n<5600;++n){am_synth_render_add(l,r,256);}assert(am_synth_slot_sleeping(0));
 am_synth_note(60,100,1);memset(l,0,sizeof l);memset(r,0,sizeof r);am_synth_render_add(l,r,256);assert(l[0]==.25f&&!am_synth_slot_sleeping(0));am_synth_note(60,0,0);am_synth_render_add(l,r,256);
 external_enabled=0;puts("PASS legacy idle: external process stops, Keys/16 Levels preserves external sleep, pending control and first MIDI wake in the same buffer");
}
struct test_fx {float gain,memory[2];};
static void*create(void*u,uint32_t id,double rate,const float*p){(void)u;assert(!processing&&id==1234&&rate==44100);if(fail_create)return NULL;struct test_fx*f=calloc(1,sizeof *f);assert(f);f->gain=p[0];++created;return f;}
static void destroy(void*u,void*p){(void)u;assert(!processing);++destroyed;free(p);}
static void fx(void*u,void*p,float*pcm,size_t n){(void)u;assert(processing);++fx_blocks;struct test_fx*f=p;for(size_t i=0;i<n;++i)for(unsigned ch=0;ch<2;++ch){float in=pcm[2*i+ch];pcm[2*i+ch]=(in+f->memory[ch])*f->gain;f->memory[ch]=in*.125f;}}
static unsigned commits,reject_commit;
static int commit(void*user){struct am_synth_mixer*m=user;assert(!processing);++commits;assert(!am_synth_mixer_update(m,NULL,0,10,0));return !reject_commit;}
static float pcm[9][2][256];
static int emit(void*u,unsigned output,const float*l,const float*r,unsigned n){(void)u;assert(output<=8&&n>0&&n<=256);for(unsigned i=0;i<n;++i){assert(isfinite(l[i])&&isfinite(r[i]));pcm[output][0][i]+=l[i];pcm[output][1][i]+=r[i];}return 1;}
static float energy(unsigned out){float sum=0;for(unsigned i=0;i<256;++i)sum+=fabsf(pcm[out][0][i])+fabsf(pcm[out][1][i]);return sum;}
static void block_n(struct am_synth_mixer*m,unsigned n){memset(pcm,0,sizeof pcm);processing=1;assert(am_synth_mixer_render(m,n,0,emit,NULL));processing=0;am_synth_mixer_collect(m);}
static void block(struct am_synth_mixer*m){block_n(m,256);}
static void check_gain_after_fx(void){
 struct am_track_synth instrument={0};instrument.id=1;instrument.carrier=126;instrument.output=2;instrument.parameters[1]=100;instrument.parameters[4]=127;instrument.parameters[6]=100;instrument.parameters[21]=127;
 struct am_synth_channel c={0};c.id=1;c.output=2;c.fx.count=1;c.fx.stage[0].kind=FX_STAGE_NATIVE;c.fx.stage[0].native_id=1234;c.fx.stage[0].parameter[0]=.5f;
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m);
 am_synth_tracks_clear();assert(am_synth_tracks_publish("kit",10,7,&instrument,1));assert(am_synth_mixer_update(m,&c,1,10,0));unsigned slot;assert(am_synth_track_slot(1,10,&slot));struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));block(m);block(m);assert(energy(2)>1&&am_synth_mixer_ready(m));
 unsigned before=created;c.level=-60;c.pan=-50;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(created==before&&am_synth_mixer_ready(m));assert(energy(2)>0);for(unsigned i=0;i<256;++i)assert(pcm[2][1][i]==0);
 c.mute=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(!energy(2)&&created==before);
 c.solo=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(energy(2)>0); /* same Solo-over-Mute policy as the mixer */
 c.mute=c.solo=0;c.output=8;c.fx_bypass=1;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);block(m);assert(!energy(2)&&energy(8)>0);
 assert(am_synth_instance_owned_off(slot,h));am_synth_mixer_destroy(m);am_synth_tracks_clear();
}
static void check_idle_sleep(void){
 struct am_track_synth instrument={0};instrument.id=901;instrument.carrier=126;instrument.output=2;instrument.parameters[1]=100;instrument.parameters[4]=127;instrument.parameters[5]=0;instrument.parameters[6]=100;instrument.parameters[21]=127;
 struct am_synth_channel c={0};c.id=901;c.output=2;c.fx.count=1;c.fx.stage[0].kind=FX_STAGE_NATIVE;c.fx.stage[0].native_id=1234;c.fx.stage[0].parameter[0]=.5f;
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m);
 am_synth_tracks_clear();assert(am_synth_tracks_publish("kit",10,7,&instrument,1));assert(am_synth_mixer_update(m,&c,1,10,0));unsigned slot;assert(am_synth_track_slot(901,10,&slot));
 am_synth_tracks_live_slot(slot);for(unsigned n=0;n<5600;++n){block(m);}assert(!am_synth_slot_sleeping(slot));
 am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);for(unsigned n=0;n<5400;++n){block(m);}assert(am_synth_slot_sleeping(slot));unsigned before=fx_blocks,prepared=created;
 for(unsigned n=0;n<20;++n){block(m);}assert(fx_blocks==before&&created==prepared);
 am_synth_tracks_live_slot(slot);block(m);assert(!am_synth_slot_sleeping(slot)&&fx_blocks>before&&created==prepared);
 am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);for(unsigned n=0;n<5400;++n){block(m);}assert(am_synth_slot_sleeping(slot));
 struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));block(m);assert(energy(2)>0&&!am_synth_slot_sleeping(slot)&&created==prepared);
 for(unsigned n=0;n<200;++n){block(m);}assert(!am_synth_slot_sleeping(slot));assert(am_synth_instance_owned_off(slot,h));
 for(unsigned n=0;n<5600;++n){block(m);}assert(am_synth_slot_sleeping(slot));
 assert(am_synth_instance_param_set(slot,0,1));block(m);assert(!am_synth_slot_sleeping(slot)&&created==prepared);
 for(unsigned n=0;n<5600;++n){block(m);}assert(am_synth_slot_sleeping(slot));
 c.fx.stage[0].parameter[0]=.6f;assert(am_synth_mixer_update(m,&c,1,10,0));block(m);assert(!am_synth_slot_sleeping(slot)&&created==prepared+1);
 am_synth_mixer_destroy(m);am_synth_tracks_clear();
 puts("PASS idle sleep without Freeze: generator/FX stop after silence; live pin, queued first note, held/release voices, parameter and FX changes wake prepared DSP");
}
static void check_loaded_freeze(void){
 struct am_track_synth instrument={0};instrument.id=901;instrument.carrier=126;instrument.output=2;instrument.parameters[1]=100;instrument.parameters[4]=127;instrument.parameters[5]=0;instrument.parameters[6]=100;instrument.parameters[21]=127;
 struct am_synth_channel c={0};c.id=901;c.output=2;c.fx.count=1;c.fx.stage[0].kind=FX_STAGE_NATIVE;c.fx.stage[0].native_id=1234;c.fx.stage[0].parameter[0]=.5f;
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m);am_synth_tracks_clear();assert(am_synth_tracks_publish("kit",10,7,&instrument,1)&&am_synth_mixer_update(m,&c,1,10,0));unsigned slot;assert(am_synth_track_slot(901,10,&slot));
 muted_policy=1;external_enabled=external_pending=1;am_synth_keys_set(0);am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);unsigned before=fx_blocks,generator=external_calls;float l[256]={0},r[256]={0};
 for(unsigned n=0;n<100;++n){block(m);am_synth_render_add(l,r,256);}assert(am_synth_slot_sleeping(slot)&&am_synth_slot_sleeping(0)&&fx_blocks==before&&external_calls==generator+1&&!external_pending);generator=external_calls;
 am_synth_tracks_live_slot(slot);block(m);assert(!am_synth_slot_sleeping(slot)&&fx_blocks>before);am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);assert(am_synth_slot_sleeping(slot));
 struct am_synth_handle h;assert(am_synth_instance_owned_on(slot,60,100,&h));block(m);assert(energy(2)>0&&!am_synth_slot_sleeping(slot));assert(am_synth_instance_owned_off(slot,h));
 am_synth_note(60,100,1);am_synth_render_add(l,r,256);assert(external_calls==generator+1&&l[0]==.25f&&!am_synth_slot_sleeping(0));am_synth_note(60,0,0);am_synth_render_add(l,r,256);
 muted_policy=external_enabled=0;am_synth_mixer_destroy(m);am_synth_tracks_clear();puts("PASS loaded all-Freeze: zero generator/FX calls immediately without 16 Levels, prepared keyboard wake and first queued note sound in the same buffer; played sources retain tail policy");
}
int main(void){
 check_loaded_freeze();
 check_gain_after_fx();
 check_idle_sleep();
 check_legacy_sleep();
 struct am_track_synth voices[2]={0};struct am_synth_channel channels[2]={0};struct am_synth_handle held[2];unsigned slots[2];
 for(unsigned i=0;i<2;++i){voices[i].id=100+i;voices[i].carrier=126-i;voices[i].output=i+1;voices[i].parameters[0]=i;voices[i].parameters[1]=100;voices[i].parameters[4]=127;voices[i].parameters[6]=100;voices[i].parameters[21]=127;
  channels[i].id=voices[i].id;channels[i].output=i+1;channels[i].fx.count=1;channels[i].fx.stage[0].kind=FX_STAGE_NATIVE;channels[i].fx.stage[0].native_id=1234;channels[i].fx.stage[0].parameter[0]=i?.75f:.25f;}
 struct fx_backend backend={NULL,create,destroy,fx};struct am_synth_mixer*m=am_synth_mixer_create(44100,256,&backend);assert(m&&am_synth_mixer_update(m,channels,2,10,0));
 assert(am_synth_tracks_publish("kit",10,7,voices,2));
 for(unsigned i=0;i<2;++i)assert(am_synth_track_slot(voices[i].id,10,slots+i));
 am_synth_tracks_live_slot(AM_SYNTH_INSTANCES);
 for(unsigned i=0;i<5400;++i)block(m);
 assert(am_synth_slot_sleeping(slots[0])&&am_synth_slot_sleeping(slots[1]));
 unsigned idle_fx=fx_blocks;
 for(int i=1;i<=16;++i){
  channels[0].pan=i;
  assert(am_synth_mixer_update(m,channels,2,10,0));block(m);
  assert(am_synth_slot_sleeping(slots[1])&&!am_synth_slot_sleeping(slots[0]));
  assert(fx_blocks==idle_fx+(unsigned)i&&!energy(2));
 }
 channels[0].pan=0;assert(am_synth_mixer_update(m,channels,2,10,0));
 for(unsigned i=0;i<2;++i)assert(am_synth_instance_owned_on(slots[i],60+i*7,100,held+i));
 puts("PASS 16 mixer transitions keep unrelated silent synth asleep with zero FX calls");
 block(m);assert(energy(1)>0&&energy(2)>0);unsigned before=created;
 struct am_synth_channel burst[2]={channels[0],channels[1]};
 for(int i=1;i<=40;i++){
  burst[0].output=3+i%5;burst[0].pan=i;burst[0].level=-i;
  assert(am_synth_mixer_update_committed(m,burst,2,10,commit,m));
 }
 assert(!am_synth_mixer_ready(m)&&created==before);
 burst[0].output=8;reject_commit=1;
 assert(!am_synth_mixer_update_committed(m,burst,2,10,commit,m));reject_commit=0;
 block(m);block(m);block(m);assert(am_synth_mixer_ready(m)&&energy(3)>0&&!energy(1)&&!energy(8)&&created==before);
 assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);
 puts("PASS 40 rapid Out/Pan/level changes, rejected commit, final route and FX reuse");
 /* Reorder and mix-only edits reuse BOTH exact live processors. */
 struct am_synth_channel reordered[2]={channels[1],channels[0]};assert(am_synth_mixer_update(m,reordered,2,10,0));block(m);block(m);assert(created==before);
 channels[0].fx.stage[0].parameter[0]=.9f;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(created==before+1&&energy(2)>0);
 unsigned saved_commits=commits;reject_commit=1;channels[0].fx.stage[0].parameter[0]=.8f;
 assert(!am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+1);block(m);assert(energy(1)>0&&am_synth_mixer_ready(m));reject_commit=0;
 fail_create=1;assert(!am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+1);fail_create=0;
 assert(am_synth_mixer_update_committed(m,channels,2,10,commit,m)&&commits==saved_commits+2);block(m);block(m);assert(am_synth_mixer_ready(m));
 /* Failed FX construction is transactional: bank and voices remain audible. */
 fail_create=1;channels[0].fx.stage[0].parameter[0]=.1f;assert(!am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(energy(1)>0&&energy(2)>0&&am_synth_mixer_ready(m));fail_create=0;
 channels[0].fx.stage[0].parameter[0]=.9f;channels[1].solo=1;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(!energy(1)&&energy(2)>0);
 channels[1].solo=0;assert(am_synth_mixer_update(m,channels,2,10,0));block(m);block(m);assert(energy(1)>0&&energy(2)>0);
 assert(am_synth_instance_owned_off(slots[1],held[1]));for(unsigned i=0;i<40;++i)block(m);assert(energy(1)>0&&energy(2)<.00001f);
 /* New instrument On during another channel transition uses its prepared
  * pending processor immediately, even before the old-bank collector runs. */
 channels[0].fx.stage[0].parameter[0]=.5f;assert(am_synth_mixer_update(m,channels,2,10,0));block_n(m,64);
 struct am_track_synth three[3]={voices[0],voices[1],voices[0]};three[2].id=303;three[2].carrier=124;three[2].output=3;
 struct am_synth_channel added[3]={channels[0],channels[1],channels[0]};added[2].id=303;added[2].output=3;
 assert(am_synth_mixer_update(m,added,3,10,0)&&am_synth_tracks_publish("kit",10,7,three,3));unsigned third;struct am_synth_handle first;
 assert(am_synth_track_slot(303,10,&third)&&am_synth_instance_owned_on(third,72,100,&first));block_n(m,64);assert(energy(3)>0);
 block(m);block(m);assert(am_synth_mixer_ready(m)&&energy(3)>0);
 /* No old-project delay/voice is emitted after epoch invalidation. */
 atomic_store(&project,11);block(m);assert(!energy(1)&&!energy(2));
 assert(am_synth_mixer_update(m,NULL,0,11,0));block(m);block(m);assert(am_synth_mixer_ready(m));
 am_synth_mixer_destroy(m);am_synth_tracks_clear();assert(created==destroyed);
 puts("PASS Synth channel DSP: per-ID independent FX, post-FX gain/pan/out, group Solo/Mute, reorder and other-channel tail preservation, atomic backend failure, voice releases, epoch silence, processor lifetime off audio");return 0;
}

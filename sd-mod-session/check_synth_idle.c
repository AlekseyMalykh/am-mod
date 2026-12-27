#include "src/synth.h"
#include "src/synth_tracks.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static unsigned calls,tail,pending,external=1,played,last_notes,echo_delay,echo_remaining,echoes;
static float left[128],right[128];
int am_external_instrument_active(unsigned slot){return external&&slot==0;}
int am_external_instrument_pending(unsigned slot){return slot==0&&pending;}
int am_external_instrument_render(unsigned slot,uint64_t id,float*l,float*r,unsigned n,
 const unsigned*notes,const unsigned*velocities,const uint64_t*tokens,unsigned count,float bend,float mod){
 (void)id;(void)notes;(void)velocities;(void)tokens;(void)bend;(void)mod;
 if(slot||!external)return 0;
 ++calls;pending=0;
 if(count){played=1;tail=44100u*3;echo_delay=44100u*7;echo_remaining=0;}
 int silent=1;
 for(unsigned i=0;i<n;++i){
  if(!count&&echo_delay&&!--echo_delay){echo_remaining=128;++echoes;}
  float v=count?.25f:(tail||echo_remaining)?.125f:0.f;
  if(tail&&!count){--tail;}
  if(echo_remaining){--echo_remaining;}
  if(v!=0.f){silent=0;}
  l[i]+=v;if(r){r[i]+=v;}
 }
 last_notes=count;am_synth_slot_quiet(0,n,silent);return 1;
}
static float block(void){
 memset(left,0,sizeof left);memset(right,0,sizeof right);am_synth_render_add(left,right,128);
 float sum=0;for(unsigned i=0;i<128;++i){assert(isfinite(left[i])&&isfinite(right[i]));sum+=fabsf(left[i])+fabsf(right[i]);}return sum;
}
static void until_sleep(unsigned limit){for(unsigned i=0;i<limit&&!am_synth_slot_sleeping(0);++i)block();assert(am_synth_slot_sleeping(0));}
int main(void){
 am_synth_keys_set(1);am_synth_tracks_live_slot(0);pending=1;
 /* Enabled Keys/live destination alone must not burn empty plugin buffers. */
 for(unsigned i=0;i<10320;++i){block();assert(!am_synth_slot_sleeping(0));}
 until_sleep(30);unsigned before=calls;
 for(unsigned i=0;i<3400;++i){assert(block()==0);}
 assert(calls==before);
 printf("PASS idle external DSP: Keys/live remain enabled; %u calls to reach silence sleep, 3400 subsequent buffers cause zero plugin process calls\n",before);
 struct am_synth_handle h;assert(am_synth_owned_on(60,100,&h));
 assert(!am_synth_slot_sleeping(0)&&block()>0&&calls==before+1&&last_notes==1&&played);
 assert(am_synth_owned_off(h));
 /* Preserve the three-second tail, then an echo after four seconds of silence. */
 for(unsigned i=0;i<1030;++i){assert(block()>0);assert(!am_synth_slot_sleeping(0));}
 for(unsigned i=0;i<1400;++i){block();assert(!am_synth_slot_sleeping(0));}
 assert(echoes==1);until_sleep(11000);before=calls;assert(block()==0&&calls==before);
 pending=1;assert(!am_synth_slot_sleeping(0));block();assert(calls==before+1&&!pending);
 until_sleep(11000);before=calls;am_synth_param_set(1,64);assert(!am_synth_slot_sleeping(0));block();assert(calls==before+1);
 until_sleep(11000);assert(am_synth_owned_on(60,100,&h));assert(block()>0);assert(am_synth_owned_off(h));block();
 /* Builtin keyboard keeps the earlier pinning behavior. */
 external=0;for(unsigned i=0;i<12000;++i){am_synth_slot_quiet(0,128,1);}
 assert(!am_synth_slot_sleeping(0));
 puts("PASS same-buffer first-note wake and release, retained 3-second tail and delayed echo across 4-second silence, pending plugin control wake, parameter wake and builtin pin preservation");
}

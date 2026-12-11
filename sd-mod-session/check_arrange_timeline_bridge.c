#include "src/arrange_timeline_bridge.h"
#include "src/arrange_event_clock.h"
#include "src/arrange_event_gate.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static struct am_timeline_bridge bridge;
static const struct am_arrange_tempo_point curve[]={
 {0,120,AM_TEMPO_LINEAR},{1920,60,AM_TEMPO_STEP},{2880,180,AM_TEMPO_STEP}};
static struct am_timeline_snapshot snapshot(void){struct am_timeline_snapshot s;assert(am_timeline_bridge_read(&bridge,&s));return s;}
static struct am_arrange_timeline_span process(unsigned frames){struct am_arrange_timeline_span s;assert(am_timeline_bridge_process(&bridge,11,8000,frames,&s));return s;}
static void check_restart(void){
 am_timeline_bridge_init(&bridge);
 for(unsigned repeat=0;repeat<6;++repeat){
  uint64_t ticket=am_timeline_bridge_start(&bridge,11,0,3840,0,8000,0,curve,3);assert(ticket);
  struct am_arrange_timeline_span s=process(128);assert(s.frame==0&&s.tick==0&&s.bpm==120);
  struct am_timeline_snapshot v=snapshot();assert(v.acknowledged==ticket&&v.accepted&&v.running&&v.position>0);
  for(unsigned n=0;n<10;++n)process(128);
  assert(am_timeline_bridge_stop(&bridge,11));
  assert(!am_timeline_bridge_process(&bridge,11,8000,128,&s));v=snapshot();assert(v.accepted&&!v.running);
  double stopped=v.position;assert(stopped>0);assert(!am_timeline_bridge_process(&bridge,11,8000,128,&s));assert(snapshot().position==stopped);
 }
 puts("PASS timeline bridge: six Play/Stop/Play cycles start exactly at frame/tick zero, without any native sequence clock");
}
static void check_curve_loop_continue(unsigned chunk){
 am_timeline_bridge_init(&bridge);
 /* Continue at yellow cursor 1920, complete subsequent loops [960,3840). */
 assert(am_timeline_bridge_start(&bridge,11,960,3840,1920,8000,1,curve,3));
 struct am_arrange_timeline_span s=process(chunk);assert(s.tick==1920&&s.bpm==60);
 long double origin=bridge.core.origin,length=bridge.core.to_seconds-bridge.core.from_seconds;
 int64_t notes[]={960,1920,2880};uint64_t actual[32],expected[32];unsigned count=0,want=0;
 for(unsigned lap=0;lap<4;++lap)for(unsigned n=0;n<3;++n){
  long double seconds=n==0?2*logl(4.L/3):n==1?2*logl(2.L):2*logl(2.L)+1;
  long double reference_length=2*logl(2.L)+1+1.L/3-2*logl(4.L/3);
  long double target=lap*reference_length+seconds-2*logl(4.L/3);
  long double reference_origin=2*logl(2.L)-2*logl(4.L/3);
  if(target<reference_origin-1e-12L)continue;
  expected[want++]=(uint64_t)ceill((target-reference_origin)*8000-1e-8L);
 }
 for(unsigned block=0;block<5000&&count<want;++block){
  for(uint64_t lap=s.lap?s.lap-1:0;lap<=s.next_lap;++lap)for(unsigned n=0;n<3;++n){
   long double seconds;assert(am_arrange_prepared_seconds(&bridge.core.plan.tempo,notes[n],&seconds));
   long double target=lap*length+seconds-bridge.core.from_seconds;if(target<origin)continue;
   long double q=(target-origin)*8000;long double quantized=ceill(q-16*__LDBL_EPSILON__*fmaxl(1,fabsl(q)));
   if(quantized>=s.frame&&quantized<s.frame+s.frames){assert(count<32);actual[count++]=(uint64_t)quantized;}
  }
  if(count<want)s=process(chunk);
 }
 assert(count>=want);for(unsigned n=0;n<want;++n){if(actual[n]!=expected[n])fprintf(stderr,"n=%u actual=%llu expected=%llu chunk=%u\n",n,(unsigned long long)actual[n],(unsigned long long)expected[n],chunk);assert(actual[n]==expected[n]);}
 assert(actual[0]==0&&snapshot().wraps>=3);
 long double off;assert(am_arrange_event_gate_end(&bridge.core,2880,1920,0,&off));
 assert(off>length); /* Held note crosses the loop; it is not truncated. */
 assert(am_timeline_bridge_seek(&bridge,11,960));s=process(chunk);assert(s.frame==0&&s.tick==960);
 long double bpm;assert(am_arrange_prepared_bpm(&bridge.core.plan.tempo,960,&bpm)&&bpm==90);
 printf("PASS timeline bridge: Step/Linear, exact onset frames, Continue from 1920, full following loops, held gate across wrap, seek; buffer %u\n",chunk);
}
static void check_commands(void){
 am_timeline_bridge_init(&bridge);
 for(unsigned i=0;i<AM_TIMELINE_QUEUE-1;++i)assert(am_timeline_bridge_start(&bridge,11,0,3840,0,8000,1,curve,3));
 assert(!am_timeline_bridge_seek(&bridge,11,960));assert(am_timeline_bridge_stop(&bridge,11));assert(!am_timeline_bridge_stop(&bridge,11));
 struct am_arrange_timeline_span s;assert(!am_timeline_bridge_process(&bridge,11,8000,128,&s));assert(!snapshot().running&&snapshot().accepted);
 assert(am_timeline_bridge_start(&bridge,11,0,3840,0,8000,0,curve,3));process(128);
 assert(!am_timeline_bridge_process(&bridge,12,8000,128,&s));assert(!snapshot().running&&!snapshot().valid&&snapshot().fault);
 assert(am_timeline_bridge_start(&bridge,11,0,3840,0,8000,0,curve,3));process(128);
 assert(!am_timeline_bridge_process(&bridge,11,44100,128,&s));assert(!snapshot().running&&snapshot().fault);
 assert(!am_timeline_bridge_start(&bridge,11,0,3840,0,8000,0,NULL,0));
 puts("PASS timeline bridge: FIFO commands, reserved Stop capacity, stale project/rate stops, missing map rejected");
}
int main(void){check_restart();check_curve_loop_continue(128);check_curve_loop_continue(37);check_commands();return 0;}

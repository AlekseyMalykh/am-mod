#include "src/arrange_flex_position.h"
#include <assert.h>
#include <stdio.h>
static void run(unsigned rate,unsigned ramp,unsigned size){
 struct am_arrange_tempo_point points[]={{0,120,AM_TEMPO_STEP},{3840,90,AM_TEMPO_STEP},
  {7680,160,AM_TEMPO_LINEAR},{11520,80,AM_TEMPO_STEP},{15360,140,AM_TEMPO_STEP}};
 if(ramp)points[0].curve=points[1].curve=AM_TEMPO_LINEAR;
 unsigned count=ramp?5:2;
 struct am_arrange_tempo_segment segments[5];
 struct am_arrange_timeline_plan plan={.epoch=7,.from=ramp?480:0,.to=ramp?16320:7680,.rate=rate,.looping=1};
 assert(am_arrange_tempo_prepare(points,count,segments,5,&plan.tempo));
 struct am_arrange_timeline_transport transport;
 assert(am_arrange_timeline_start(&transport,&plan,plan.from));
 unsigned slices=0,errors=0;
 long double length=transport.to_seconds-transport.from_seconds;
 for(unsigned block=0;block*size<length*rate*4;block++){
  struct am_arrange_timeline_span span;
  assert(am_arrange_timeline_advance(&transport,7,rate,size,&span));
  for(unsigned at=0;at<size;){
   unsigned char pos[88];unsigned n=0;
   assert(am_arrange_flex_position(&plan,&span,at,pos,&n)&&n&&n<=size-at);
   double bpm,ppq;
   memcpy(&bpm,pos,8);memcpy(&ppq,pos+40,8);
   long double frame=(long double)block*size+at;
   long double rel=frame-floorl((frame+1e-7L)/(length*rate))*length*rate;
   long double sec=transport.from_seconds+fmaxl(0,rel)/rate;
   long double tick,tempo;
   assert(am_arrange_seconds_to_tick(points,count,sec,&tick));
   for(unsigned j=0;j<count;j++)if(fabsl(tick-points[j].tick)<1e-8L)tick=points[j].tick;
   assert(am_arrange_tempo_at(points,count,tick,&tempo));
   if(!pos[60]||fabsl(bpm-tempo)>1e-7L||fabsl(ppq*960-tick)>1e-7L){
    if(!errors)printf("mismatch frame=%.0Lf got %.9f @ %.6f expected %.9Lf @ %.6Lf\n",frame,bpm,ppq*960,tempo,tick);
    ++errors;
   }
   long double end=sec+(long double)(n-1)/rate;
   assert(end<transport.to_seconds+1e-12L);
   for(unsigned j=1;j<count;j++)assert(segments[j].seconds<=sec+1e-12L||segments[j].seconds>end+1e-12L);
   if(ramp&&tick<11520)assert(n<=32);
   ++slices;at+=n;
  }
 }
 printf("rate=%u ramp=%u size=%u slices=%u errors=%u\n",rate,ramp,size,slices,errors);
 assert(!errors);
}
int main(void){
 setbuf(stdout,NULL);
 for(unsigned r=0;r<2;r++)for(unsigned ramp=0;ramp<2;ramp++){
  run(r?48000:44100,ramp,512);
  run(r?48000:44100,ramp,127);
 }
}

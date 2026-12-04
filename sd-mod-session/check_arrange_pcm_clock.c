#define _GNU_SOURCE
#include "src/arrange_pcm_clock.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Drives the clock like the device: host blocks split into Program pieces,
 * native PPQ cached per block (optionally rounded or refreshed rarely),
 * native PPQ speed differing from bpm/rate. Asserts the cursor never jumps
 * while locked and converges onto the native timeline. */
static double run(double nominal,double truth,int rounded,unsigned refresh,double hz,double*max_jump,double*final_error){
 struct am_arrange_pcm_clock c;memset(&c,0,sizeof c);
 uint64_t block=1;int64_t sample=0;double last_tick=-1,last_step=0,worst=0;*max_jump=0;double cached=0;
 for(unsigned host=0;host<4000;++host,++block){
  unsigned pieces[]={31,96,1};int64_t begin=sample;
  if(host%refresh==0){cached=begin*truth;if(rounded)cached=round(cached);}
  for(unsigned i=0;i<3;++i){double s;double tick=am_arrange_pcm_clock_tick(&c,block,begin,cached,nominal,pieces[i],hz,&s);
   assert(tick>=0&&s>0);
   if(last_tick>=0){double expected=last_tick+last_step;double jump=fabs(tick-expected);if(jump>*max_jump)*max_jump=jump;}
   last_tick=tick;last_step=s*pieces[i];
   double e=fabs(tick-sample*truth);if(host>2000&&e>worst)worst=e;sample+=pieces[i];}
 }
 *final_error=worst;return c.ratio;
}
int main(void){setbuf(stdout,NULL);
 double hz=44100,step=128.*960./(60.*hz),jump,error;
 /* 1. Exact native PPQ, same speed: locked, no correction. */
 double r=run(step,step,0,1,hz,&jump,&error);assert(jump<1e-9&&error<1e-6&&fabs(r-1)<1e-9);
 /* 2. Device case: native PPQ 0.92 % slower than bpm/rate. Old clock: sawtooth with 18-sample jumps. */
 r=run(step,step/1.0092,0,1,hz,&jump,&error);
 printf("device drift: learned ratio %.6f, max cursor discontinuity %.3g ticks, locked error %.3g samples\n",r,jump,error/step);
 assert(jump<1e-9&&error<0.5*step&&fabs(r*1.0092-1)<1e-4);
 /* 3. Same, PPQ rounded to whole ticks each block (quantised host PPQ). */
 r=run(step,step/1.0092,1,1,hz,&jump,&error);
 printf("rounded PPQ: ratio %.6f, locked error %.3g samples\n",r,error/step);
 assert(jump<1e-9&&error<16*step&&fabs(r*1.0092-1)<2e-3);
 /* 4. Native PPQ refreshed only every 18 blocks. */
 r=run(step,step/1.0092,0,18,hz,&jump,&error);
 printf("PPQ every 18 blocks: ratio %.6f, locked error %.3g samples\n",r,error/step);
 assert(jump<1e-9&&error<32*step&&fabs(r*1.0092-1)<2e-3);
 /* 5. Seek, transport frame jump, Stop restart, tempo change and loop wrap re-anchor at once. */
 struct am_arrange_pcm_clock c;memset(&c,0,sizeof c);double s;uint64_t b=1;
 assert(am_arrange_pcm_clock_tick(&c,b++,0,0,step,128,hz,&s)==0);
 assert(fabs(am_arrange_pcm_clock_tick(&c,b++,128,128*step,step,128,hz,&s)-128*step)<1e-9);
 assert(am_arrange_pcm_clock_tick(&c,b++,256,5000,step,128,hz,&s)==5000);        /* seek in PPQ */
 assert(am_arrange_pcm_clock_tick(&c,b++,90000,5100,step,128,hz,&s)==5100);      /* transport frame jump */
 c.valid=0;assert(am_arrange_pcm_clock_tick(&c,b++,0,0,step,128,hz,&s)==0);     /* Stop */
 double next=100.*960./(60.*hz);
 assert(am_arrange_pcm_clock_tick(&c,b++,128,88,next,128,hz,&s)==88&&fabs(s-next)<1e-12); /* tempo */
 assert(am_arrange_pcm_clock_tick(&c,b++,256,0,next,128,hz,&s)==0);              /* loop wrap */
 assert(am_arrange_pcm_clock_tick(&c,0,0,0,step,64,hz,&s)<0);
 printf("PASS Arrange sample clock (DLL): no cursor jumps while locked, native 0.92%% drift learned, rounded/stale PPQ tolerated, seeks/Stop/tempo/wrap re-anchor\n");
 return 0;
}

#include "src/arrange_pcm_clock.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct am_arrange_pcm_clock c={0};double step=128.*960./(60.*44100.);
 /* Each host timestamp is deliberately rounded to whole musical ticks. Its
  * cached sample frame and PPQ are reused by every Program sub-render. */
 uint64_t block=1;int64_t sample=0;double worst=0;
 for(unsigned host=0;host<3000;++host,++block){
  unsigned pieces[]={31,96,129};int64_t begin=sample;double ppq=round(begin*step);
  for(unsigned i=0;i<3;++i){double tick=am_arrange_pcm_clock_tick(&c,block,begin,ppq,step,pieces[i]);double error=fabs(tick-sample*step);if(error>worst)worst=error;assert(error<1e-6);sample+=pieces[i];}
 }
 /* Real seeks, missing render blocks and Stop restart re-anchor immediately. */
 assert(am_arrange_pcm_clock_tick(&c,block++,1000,123,step,64)==123);
 assert(am_arrange_pcm_clock_tick(&c,block++,5000,900,step,64)==900);
 c.valid=0;assert(am_arrange_pcm_clock_tick(&c,block++,0,0,step,64)==0);
 double next_step=100.*960./(60.*44100.);
 assert(am_arrange_pcm_clock_tick(&c,block++,64,88,next_step,64)==88);
 /* Native PPQ wrap with a continuous sample frame needs no PCM seek; the
  * looped graph maps the continuous cursor into its own range. */
 double expected=88+64*next_step;
 assert(fabs(am_arrange_pcm_clock_tick(&c,block++,128,0,next_step,64)-expected)<1e-9);
 c.valid=0;assert(am_arrange_pcm_clock_tick(&c,block++,0,0,step,64)==0);
 assert(am_arrange_pcm_clock_tick(&c,block++,0,0,step,64)==0); /* native sample clock also wraps */
 assert(am_arrange_pcm_clock_tick(&c,0,0,0,step,64)<0);
 printf("PASS Arrange sample clock: 9000 cached-PPQ sub-renders, quantized host PPQ, seeks/gaps/Stop/tempo/loop wrap; max tick error %.9g\n",worst);
 return 0;
}

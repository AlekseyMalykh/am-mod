#ifndef AM_ARRANGE_PCM_CLOCK_H
#define AM_ARRANGE_PCM_CLOCK_H
#include <stdint.h>
#include <math.h>
/* Audio-owner cursor for Arrange WAV playback.
 *
 * Device analysis (4 Dec 2026, Resample of Arrange playback): the cursor ran
 * ~0.9 % faster than the native PPQ (bpm*960/(60*rate) does not match how the
 * native playhead actually advances), and every ~18 blocks it was hard
 * re-anchored to the native tick. The WAV position therefore followed a
 * sawtooth (+-9 samples, ~19 Hz) with an ~18-sample jump back each time:
 * audible crackle and "modulation".
 *
 * This clock is a delay-locked loop: the cursor advances continuously and a
 * small difference to the native PPQ is corrected by a tiny rate change spread
 * over the block, never by a jump. The rate converges to the real native PPQ
 * speed and is remembered across restarts. Only start, seek, Stop, tempo change
 * or a large error (> ~23 ms) re-anchor the cursor to the native tick.
 * A native PPQ repeated for several Program sub-renders of one host block, or
 * not refreshed for a few blocks, is not treated as new information. */
struct am_arrange_pcm_clock {
 uint64_t block;
 int64_t frame;
 unsigned consumed,valid;
 double pos,rate,block_rate,step,native,ratio;
 uint64_t anchors,updates,since;
 double error;
};
#define AM_ARRANGE_PCM_CLOCK_SNAP_FRAMES 1024.
#define AM_ARRANGE_PCM_CLOCK_BANDWIDTH 1.0
static inline void am_arrange_pcm_clock_anchor(struct am_arrange_pcm_clock*c,
 uint64_t block,int64_t frame,double tick,double step){
 /* The learned native/nominal ratio survives Stop, seeks and tempo changes. */
 if(!(c->ratio>0.97&&c->ratio<1.03))c->ratio=1;
 double r=step*c->ratio;
 c->pos=tick;c->rate=r;c->block_rate=r;c->native=tick;c->step=step;
 c->block=block;c->frame=frame;c->consumed=0;c->valid=1;c->error=0;c->since=0;++c->anchors;
}
/* Returns the tick of the first frame of this render; *out_step is ticks per
 * output frame to use for this render (rate including the smooth correction). */
static inline double am_arrange_pcm_clock_tick(struct am_arrange_pcm_clock*c,
 uint64_t block,int64_t frame,double tick,double step,unsigned frames,double hz,double*out_step){
 if(!c||!out_step||!block||frame<0||!isfinite(tick)||tick<0||!isfinite(step)||step<=0||!frames||!isfinite(hz)||hz<=0)return -1;
 if(!c->valid||fabs(step-c->step)>step*1e-6){
  /* Tempo change keeps the learned native/nominal ratio. */
  am_arrange_pcm_clock_anchor(c,block,frame,tick,step);
 }else if(block!=c->block){
  int64_t gap=c->frame<=INT64_MAX-(int64_t)c->consumed?frame-(c->frame+(int64_t)c->consumed):INT64_MAX;
  double snap=c->rate*AM_ARRANGE_PCM_CLOCK_SNAP_FRAMES;
  if(gap>(int64_t)AM_ARRANGE_PCM_CLOCK_SNAP_FRAMES||gap<-(int64_t)AM_ARRANGE_PCM_CLOCK_SNAP_FRAMES)
   am_arrange_pcm_clock_anchor(c,block,frame,tick,step);
  else{
   if(tick!=c->native){
    /* Native PPQ is fresh: correct over the span since the previous update.
     * The correction stays in block_rate until the next fresh PPQ. */
    double e=tick-c->pos;
    if(fabs(e)>snap){am_arrange_pcm_clock_anchor(c,block,frame,tick,step);goto render;}
    double length=c->since?(double)c->since:(double)frames;
    double w=6.283185307179586*AM_ARRANGE_PCM_CLOCK_BANDWIDTH*length/hz;if(w>0.25)w=0.25;
    double b=sqrt(2.)*w,k=w*w;
    c->rate+=k*e/length;
    if(c->rate<step*0.95)c->rate=step*0.95;
    if(c->rate>step*1.05)c->rate=step*1.05;
    c->block_rate=c->rate+b*e/length;
    if(c->block_rate<c->rate*0.98)c->block_rate=c->rate*0.98;
    if(c->block_rate>c->rate*1.02)c->block_rate=c->rate*1.02;
    c->ratio=c->rate/step;c->error=e;++c->updates;c->native=tick;c->since=0;
   }
   c->block=block;c->frame=frame;c->consumed=0;
  }
 }
render:;
 double result=c->pos;c->pos+=c->block_rate*frames;c->consumed+=frames;c->since+=frames;*out_step=c->block_rate;
 return result;
}
#endif

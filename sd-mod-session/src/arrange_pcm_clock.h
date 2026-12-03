#ifndef AM_ARRANGE_PCM_CLOCK_H
#define AM_ARRANGE_PCM_CLOCK_H
#include <stdint.h>
#include <math.h>
/* Audio-owner cursor. The native playhead describes a host block; a Program
 * may render it in smaller pieces. Do not restart WAV PCM at that cached PPQ
 * for each piece, or quantize every new block back to musical ticks. */
struct am_arrange_pcm_clock {
 uint64_t block,advanced;
 int64_t frame;
 unsigned consumed,valid;
 double anchor,step;
};
static inline double am_arrange_pcm_clock_tick(struct am_arrange_pcm_clock*c,
 uint64_t block,int64_t frame,double tick,double step,unsigned frames){
 if(!c||!block||frame<0||!isfinite(tick)||tick<0||!isfinite(step)||step<=0||!frames)return -1;
 int continuous=c->valid&&step==c->step;
 if(continuous&&block!=c->block)
  continuous=c->frame<=INT64_MAX-(int64_t)c->consumed&&frame==c->frame+(int64_t)c->consumed;
 if(!continuous){c->anchor=tick;c->advanced=0;}
 if(!c->valid||block!=c->block){c->frame=frame;c->consumed=0;}
 double result=c->anchor+step*c->advanced;c->advanced+=frames;c->consumed+=frames;
 c->valid=1;c->block=block;c->step=step;return result;
}
#endif

#ifndef AM_ARRANGE_CAPTURE_CLOCK_H
#define AM_ARRANGE_CAPTURE_CLOCK_H
#include "arrange_tempo_prepared.h"
#include <math.h>
#include <float.h>
/* Value packet borrowed only by the serialized live audio owner, never UI or
 * file workers. Segments remain immutable until the whole audio block ends. */
struct am_arrange_capture_span {
 uint64_t epoch,frame;
 unsigned frames,rate,looping,ended,fault;
 int64_t from,to;
 long double origin,begin_seconds,end_seconds;
 struct am_arrange_tempo_prepared tempo;
};
static inline long double am_capture_epsilon(long double x){return 32*LDBL_EPSILON*fmaxl(1,fabsl(x));}
static inline uint64_t am_capture_boundary(const struct am_arrange_capture_span*s,uint64_t lap){
 long double f=((long double)lap*(s->end_seconds-s->begin_seconds)-s->origin)*s->rate;
 f=ceill(f-am_capture_epsilon(f));return f<=0?0:f>=0x1p64L?UINT64_MAX:(uint64_t)f;
}
static inline uint64_t am_capture_lap(const struct am_arrange_capture_span*s,uint64_t frame){
 if(!s->looping)return 0;
 long double length=s->end_seconds-s->begin_seconds,t=s->origin+(long double)frame/s->rate;
 return (uint64_t)floorl((t+am_capture_epsilon(t))/length);
}
static inline int am_capture_tick(const struct am_arrange_capture_span*s,unsigned offset,long double*out){
 if(!s||!out||!s->rate||offset>s->frames||!s->tempo.count||!s->tempo.segments||s->end_seconds<=s->begin_seconds)return 0;
 uint64_t frame=s->frame+offset;long double t=s->origin+(long double)frame/s->rate,length=s->end_seconds-s->begin_seconds;
 if(s->looping)t-=am_capture_lap(s,frame)*length;else if(t>length)t=length;
 if(t<0)t=0;
 t+=s->begin_seconds;
 unsigned lo=0,hi=s->tempo.count;
 while(hi-lo>1){unsigned mid=lo+(hi-lo)/2;if(s->tempo.segments[mid].seconds<=t)lo=mid;else hi=mid;}
 const struct am_arrange_tempo_segment*p=s->tempo.segments+lo;
 double dt=(double)(t-p->seconds),bpm=(double)p->bpm,slope=(double)p->slope;
 double distance=slope==0?dt*bpm*16:bpm*expm1(dt*slope*16)/slope;
 *out=p->tick+(long double)distance;return isfinite(*out)&&*out>=0;
}
#endif

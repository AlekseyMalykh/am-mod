#include "arrange_frame_transport.h"
#include <float.h>
#include <math.h>
#include <string.h>
static int tempo_ok(double bpm){return isfinite(bpm)&&bpm>=20&&bpm<=999;}
static int plan_ok(const struct am_arrange_frame_plan*p){return p&&p->epoch&&p->from>=0&&p->to>p->from&&p->to<=(INT64_C(1)<<40)&&p->rate>=8000&&p->rate<=192000&&p->looping<=1&&tempo_ok(p->bpm);}
static long double stride(const struct am_arrange_frame_transport*s){return (long double)s->plan.bpm*16/s->plan.rate;}
static long double raw(const struct am_arrange_frame_transport*s){return s->origin+(long double)s->frames*stride(s);}
static long double epsilon(long double x){return 16*LDBL_EPSILON*fmaxl(1,fabsl(x));}
static long double laps(long double x,long double length){return floorl((x+epsilon(x))/length);}
static long double local(const struct am_arrange_frame_transport*s,long double x){
 long double length=s->plan.to-s->plan.from;
 if(!s->plan.looping)return fminl(x,length);
 long double phase=x-laps(x,length)*length;return phase<0?0:phase;
}
static void bump(struct am_arrange_frame_transport*s){if(!++s->serial)++s->serial;}
static int fail(struct am_arrange_frame_transport*s,unsigned why){if(s){s->running=0;s->fault=why;bump(s);}return 0;}
int am_arrange_frame_start(struct am_arrange_frame_transport*s,const struct am_arrange_frame_plan*p,int64_t at){
 if(!s||!plan_ok(p)||at<p->from||at>p->to)return 0;
 struct am_arrange_frame_plan copy=*p;s->plan=copy;s->frames=0;s->origin=at-copy.from;s->fault=AM_FRAME_OK;
 s->running=copy.looping||at<copy.to;if(copy.looping&&at==copy.to)s->origin=0;bump(s);return 1;
}
int am_arrange_frame_seek(struct am_arrange_frame_transport*s,int64_t at){
 if(!s||!plan_ok(&s->plan)||at<s->plan.from||at>s->plan.to)return 0;
 s->frames=0;s->origin=at-s->plan.from;if(s->plan.looping&&at==s->plan.to)s->origin=0;
 if(!s->plan.looping&&at==s->plan.to)s->running=0;
 s->fault=AM_FRAME_OK;bump(s);return 1;
}
int am_arrange_frame_tempo(struct am_arrange_frame_transport*s,double bpm){
 if(!s||!plan_ok(&s->plan)||!tempo_ok(bpm))return 0;
 s->origin=raw(s);s->frames=0;s->plan.bpm=bpm;bump(s);return 1;
}
void am_arrange_frame_stop(struct am_arrange_frame_transport*s){if(s&&s->running){s->running=0;bump(s);}}
int am_arrange_frame_advance(struct am_arrange_frame_transport*s,uint64_t epoch,unsigned rate,unsigned frames,struct am_arrange_frame_span*out){
 if(!out)return 0;
 memset(out,0,sizeof *out);
 if(!s||!plan_ok(&s->plan)||!frames||frames>8192)return fail(s,AM_FRAME_ARGUMENT);
 if(epoch!=s->plan.epoch)return fail(s,AM_FRAME_EPOCH);
 if(rate!=s->plan.rate)return fail(s,AM_FRAME_RATE);
 if(!s->running)return 0;
 if(s->frames>UINT64_MAX-frames)return fail(s,AM_FRAME_OVERFLOW);
 long double step=stride(s),begin=raw(s),length=s->plan.to-s->plan.from;
 unsigned count=frames;
 if(!s->plan.looping){
  long double last=ceill((length-s->origin)/step-epsilon((length-s->origin)/step));
  long double remaining=last-(long double)s->frames;
  if(remaining<=0){s->running=0;return 0;}
  if(remaining<count)count=(unsigned)remaining;
 }
 long double end=s->origin+(long double)(s->frames+count)*step;
 long double crossings=s->plan.looping?laps(end,length)-laps(begin,length):0;
 if(crossings>UINT64_MAX)return fail(s,AM_FRAME_OVERFLOW);
 out->epoch=epoch;out->serial=s->serial;out->frame=s->frames;out->frames=count;out->bpm=s->plan.bpm;out->step=(double)step;
 out->local=(double)local(s,begin);out->position=(double)(s->plan.from+local(s,begin));out->next_position=(double)(s->plan.from+local(s,end));out->wraps=(uint64_t)crossings;
 s->frames+=count;
 if(!s->plan.looping&&end+epsilon(end)>=length){s->running=0;out->ended=1;}
 return 1;
}

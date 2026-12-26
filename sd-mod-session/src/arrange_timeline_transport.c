#include "arrange_timeline_transport.h"
#include <float.h>
#include <math.h>
#include <string.h>

static long double eps(long double x){
    return 16*LDBL_EPSILON*fmaxl(1,fabsl(x));
}

static int fail(struct am_arrange_timeline_transport *s){
    if(s){
        s->running=0;
        s->fault=1;
    }
    return 0;
}

static long double elapsed(
    const struct am_arrange_timeline_transport *s,
    uint64_t frames
){
    return s->origin+
        (long double)frames/s->plan.rate;
}

static long double lap(
    long double t,long double length
){
    return floorl((t+eps(t))/length);
}

static long double position(
    const struct am_arrange_timeline_transport *s,
    long double t
){
    long double length=s->to_seconds-s->from_seconds;

    if(s->plan.looping){
        t-=lap(t,length)*length;
        if(t<0)t=0;
    }else{
        t=fminl(t,length);
    }

    return s->from_seconds+t;
}

int am_arrange_timeline_start(
    struct am_arrange_timeline_transport *s,
    const struct am_arrange_timeline_plan *p,
    int64_t at
){
    if(!s || !p || !p->epoch ||
       p->from<0 || p->to<=p->from ||
       at<p->from || at>p->to ||
       p->rate<8000 || p->rate>192000 ||
       p->looping>1)
        return 0;

    struct am_arrange_timeline_transport v={0};
    v.plan=*p;

    long double begin;

    if(!am_arrange_prepared_seconds(
           &p->tempo,p->from,&v.from_seconds) ||
       !am_arrange_prepared_seconds(
           &p->tempo,p->to,&v.to_seconds) ||
       !am_arrange_prepared_seconds(
           &p->tempo,at,&begin))
        return 0;

    if(v.to_seconds<=v.from_seconds)return 0;

    v.origin=begin-v.from_seconds;

    if(p->looping && at==p->to)
        v.origin=0;

    v.running=p->looping || at<p->to;

    *s=v;
    return 1;
}

int am_arrange_timeline_seek(
    struct am_arrange_timeline_transport *s,
    int64_t at
){
    if(!s || !s->plan.epoch)return 0;

    unsigned running=s->running;
    struct am_arrange_timeline_plan p=s->plan;

    if(!am_arrange_timeline_start(s,&p,at))
        return 0;

    s->running=s->running && running;
    return 1;
}

void am_arrange_timeline_stop(
    struct am_arrange_timeline_transport *s
){
    if(s)s->running=0;
}

int am_arrange_timeline_advance(
    struct am_arrange_timeline_transport *s,
    uint64_t epoch,
    unsigned rate,
    unsigned frames,
    struct am_arrange_timeline_span *out
){
    if(!out)return 0;
    memset(out,0,sizeof *out);

    if(!s || !frames || frames>8192 ||
       !epoch || epoch!=s->plan.epoch ||
       !rate || rate!=s->plan.rate)
        return fail(s);

    if(!s->running)return 0;

    if(s->frames>UINT64_MAX-frames)
        return fail(s);

    long double length=s->to_seconds-s->from_seconds;
    long double begin=elapsed(s,s->frames);
    unsigned count=frames;

    if(!s->plan.looping){
        long double total=
            (length-s->origin)*rate;

        long double remaining=
            ceill(total-eps(total))-s->frames;

        if(remaining<=0){
            s->running=0;
            return 0;
        }

        if(remaining<count)
            count=(unsigned)remaining;
    }

    long double end=elapsed(s,s->frames+count);

    long double wraps=s->plan.looping
        ? lap(end,length)-lap(begin,length)
        : 0;

    if(wraps<0 || wraps>=0x1p64L)
        return fail(s);

    struct am_arrange_timeline_span v={0};

    v.epoch=epoch;
    v.frame=s->frames;
    v.frames=count;
    v.wraps=(uint64_t)wraps;

    v.elapsed=begin;
    v.next_elapsed=end;

    if(s->plan.looping){
        long double first=lap(begin,length);
        long double last=lap(end,length);

        if(first<0 || first>=0x1p64L ||
           last<0 || last>=0x1p64L)
            return fail(s);

        v.lap=(uint64_t)first;
        v.next_lap=(uint64_t)last;
    }

    v.seconds=position(s,begin);
    v.next_seconds=position(s,end);

    if(!am_arrange_prepared_tick(
           &s->plan.tempo,v.seconds,&v.tick) ||
       !am_arrange_prepared_tick(
           &s->plan.tempo,v.next_seconds,&v.next_tick) ||
       !am_arrange_prepared_bpm(
           &s->plan.tempo,v.tick,&v.bpm) ||
       !am_arrange_prepared_bpm(
           &s->plan.tempo,v.next_tick,&v.next_bpm))
        return fail(s);

    s->frames+=count;

    if(!s->plan.looping && end+eps(end)>=length){
        s->running=0;
        v.ended=1;
    }

    *out=v;
    return 1;
}

/* Audio owner; fixed immutable map handoff, preserving tick/lap and PCM frame. */
int am_arrange_timeline_retime(struct am_arrange_timeline_transport*s,const struct am_arrange_timeline_plan*p){
 if(!s||!p||!s->running||s->fault||s->plan.epoch!=p->epoch||s->plan.rate!=p->rate||s->plan.from!=p->from||s->plan.to!=p->to||s->plan.looping!=p->looping)return 0;
 struct am_arrange_timeline_transport peek=*s,next;struct am_arrange_timeline_span at;
 if(!am_arrange_timeline_advance(&peek,p->epoch,p->rate,1,&at)||!am_arrange_timeline_start(&next,p,p->from))return 0;
 long double seconds=0;if(!am_arrange_prepared_seconds(&p->tempo,at.tick,&seconds))return 0;
 next.frames=s->frames;next.origin=(long double)at.lap*(next.to_seconds-next.from_seconds)+seconds-next.from_seconds-(long double)next.frames/p->rate;
 if(!isfinite(next.origin))return 0;
 *s=next;return 1;
}

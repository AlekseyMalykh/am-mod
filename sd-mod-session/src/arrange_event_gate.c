#include "arrange_event_gate.h"
#include <math.h>

int am_arrange_event_gate_end(
    const struct am_arrange_timeline_transport *t,
    int64_t onset,
    int64_t duration,
    uint64_t lap,
    long double *out
){
    if(!t || !out || !t->plan.epoch ||
       t->plan.from<0 ||
       t->plan.to<=t->plan.from ||
       onset<t->plan.from ||
       onset>=t->plan.to ||
       duration<0 ||
       duration>INT64_MAX-onset)
        return 0;

    const int64_t end=onset+duration;

    long double result;

    if(!t->plan.looping){
        if(lap)return 0;

        long double seconds;

        if(!am_arrange_prepared_seconds(
            &t->plan.tempo,end,&seconds))
            return 0;

        result=seconds-t->from_seconds;

    }else{
        const int64_t ticks=
            t->plan.to-t->plan.from;

        const long double length=
            t->to_seconds-t->from_seconds;

        if(!isfinite(length) || length<=0)
            return 0;

        const int64_t local=end-t->plan.from;

        const uint64_t extra=
            (uint64_t)(local/ticks);

        if(extra>UINT64_MAX-lap)
            return 0;

        const int64_t position=
            t->plan.from+local%ticks;

        long double seconds;

        if(!am_arrange_prepared_seconds(
            &t->plan.tempo,position,&seconds))
            return 0;

        result=(long double)(lap+extra)*length+
            seconds-t->from_seconds;
    }

    if(!isfinite(result) || result<0)
        return 0;

    *out=result;

    return 1;
}

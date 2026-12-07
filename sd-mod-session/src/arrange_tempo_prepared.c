#include "arrange_tempo_prepared.h"
#include "arrange_meter_map.h"
#include <math.h>

#define TICK_LIMIT (INT64_C(1)<<40)
#define FACTOR (60.0L/AM_ARRANGE_PPQ)

static long double duration(
    const struct am_arrange_tempo_segment *s,
    long double ticks
){
    if(s->slope==0)
        return FACTOR*ticks/s->bpm;

    return FACTOR*
        log1pl(s->slope*ticks/s->bpm)/s->slope;
}

static long double distance(
    const struct am_arrange_tempo_segment *s,
    long double seconds
){
    if(s->slope==0)
        return seconds*s->bpm/FACTOR;

    return s->bpm*
        expm1l(s->slope*seconds/FACTOR)/s->slope;
}

int am_arrange_tempo_prepare(
    const struct am_arrange_tempo_point *p,
    unsigned count,
    struct am_arrange_tempo_segment *storage,
    unsigned capacity,
    struct am_arrange_tempo_prepared *out
){
    if(!out || !storage || count>capacity ||
       !am_arrange_tempo_map_valid(p,count))
        return 0;

    long double seconds=0;

    for(unsigned i=0;i<count;++i){
        struct am_arrange_tempo_segment s={
            .tick=p[i].tick,
            .seconds=seconds,
            .bpm=p[i].bpm,
            .slope=0
        };

        if(i+1<count){
            int64_t length=p[i+1].tick-p[i].tick;

            if(p[i].curve==AM_TEMPO_LINEAR)
                s.slope=
                    ((long double)p[i+1].bpm-s.bpm)
                    /length;

            long double next=seconds+duration(&s,length);

            if(!isfinite(next) || next<=seconds)
                return 0;

            seconds=next;
        }

        storage[i]=s;
    }

    out->segments=storage;
    out->count=count;

    return 1;
}

static int ready(
    const struct am_arrange_tempo_prepared *m
){
    return m && m->segments && m->count;
}

static unsigned find_tick(
    const struct am_arrange_tempo_prepared *m,
    long double tick
){
    unsigned lo=0,hi=m->count;

    while(hi-lo>1){
        unsigned mid=lo+(hi-lo)/2;

        if(m->segments[mid].tick<=tick)
            lo=mid;
        else
            hi=mid;
    }

    return lo;
}

static unsigned find_seconds(
    const struct am_arrange_tempo_prepared *m,
    long double seconds
){
    unsigned lo=0,hi=m->count;

    while(hi-lo>1){
        unsigned mid=lo+(hi-lo)/2;

        if(m->segments[mid].seconds<=seconds)
            lo=mid;
        else
            hi=mid;
    }

    return lo;
}

int am_arrange_prepared_seconds(
    const struct am_arrange_tempo_prepared *m,
    long double tick,
    long double *out
){
    if(!ready(m) || !out || !isfinite(tick) ||
       tick<0 || tick>TICK_LIMIT)
        return 0;

    const struct am_arrange_tempo_segment *s=
        m->segments+find_tick(m,tick);

    long double result=s->seconds+
        duration(s,tick-s->tick);

    if(!isfinite(result))return 0;

    *out=result;
    return 1;
}

int am_arrange_prepared_tick(
    const struct am_arrange_tempo_prepared *m,
    long double seconds,
    long double *out
){
    if(!ready(m) || !out ||
       !isfinite(seconds) || seconds<0)
        return 0;

    const struct am_arrange_tempo_segment *s=
        m->segments+find_seconds(m,seconds);

    long double result=s->tick+
        distance(s,seconds-s->seconds);

    if(!isfinite(result) ||
       result<0 || result>TICK_LIMIT)
        return 0;

    *out=result;
    return 1;
}

int am_arrange_prepared_bpm(
    const struct am_arrange_tempo_prepared *m,
    long double tick,
    long double *out
){
    if(!ready(m) || !out || !isfinite(tick) ||
       tick<0 || tick>TICK_LIMIT)
        return 0;

    const struct am_arrange_tempo_segment *s=
        m->segments+find_tick(m,tick);

    *out=s->bpm+s->slope*(tick-s->tick);
    return 1;
}

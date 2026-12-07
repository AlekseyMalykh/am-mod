#include "arrange_tempo_map.h"
#include "arrange_meter_map.h"
#include <math.h>

#define TICK_LIMIT (INT64_C(1)<<40)
#define SECONDS_FACTOR (60.0L/AM_ARRANGE_PPQ)

int am_arrange_tempo_map_valid(
    const struct am_arrange_tempo_point *p,
    unsigned count
){
    if(!p || !count || p[0].tick!=0)return 0;

    for(unsigned i=0;i<count;++i){
        if(p[i].tick<0 || p[i].tick>TICK_LIMIT ||
           !isfinite(p[i].bpm) ||
           p[i].bpm<20 || p[i].bpm>999 ||
           p[i].curve>AM_TEMPO_LINEAR)
            return 0;

        if(i && p[i].tick<=p[i-1].tick)
            return 0;
    }

    return 1;
}

static long double slope(
    const struct am_arrange_tempo_point *p,
    unsigned count,
    unsigned i
){
    if(i+1==count || p[i].curve==AM_TEMPO_STEP)
        return 0;

    return ((long double)p[i+1].bpm-p[i].bpm)
        /(p[i+1].tick-p[i].tick);
}

static long double segment_seconds(
    long double bpm,
    long double k,
    long double ticks
){
    if(k==0)return SECONDS_FACTOR*ticks/bpm;

    return SECONDS_FACTOR*log1pl(k*ticks/bpm)/k;
}

static long double segment_ticks(
    long double bpm,
    long double k,
    long double seconds
){
    if(k==0)return seconds*bpm/SECONDS_FACTOR;

    return bpm*expm1l(k*seconds/SECONDS_FACTOR)/k;
}

int am_arrange_tempo_at(
    const struct am_arrange_tempo_point *p,
    unsigned count,
    long double tick,
    long double *out
){
    if(!out || !isfinite(tick) ||
       tick<0 || tick>TICK_LIMIT ||
       !am_arrange_tempo_map_valid(p,count))
        return 0;

    unsigned i=0;

    while(i+1<count && p[i+1].tick<=tick)
        ++i;

    *out=p[i].bpm+
        slope(p,count,i)*(tick-p[i].tick);

    return 1;
}

int am_arrange_tick_to_seconds(
    const struct am_arrange_tempo_point *p,
    unsigned count,
    long double tick,
    long double *out
){
    if(!out || !isfinite(tick) ||
       tick<0 || tick>TICK_LIMIT ||
       !am_arrange_tempo_map_valid(p,count))
        return 0;

    long double total=0;

    for(unsigned i=0;i<count;++i){
        long double end=tick;

        if(i+1<count && p[i+1].tick<end)
            end=p[i+1].tick;

        total+=segment_seconds(
            p[i].bpm,slope(p,count,i),
            end-p[i].tick);

        if(end==tick)break;
    }

    if(!isfinite(total))return 0;

    *out=total;
    return 1;
}

int am_arrange_seconds_to_tick(
    const struct am_arrange_tempo_point *p,
    unsigned count,
    long double seconds,
    long double *out
){
    if(!out || !isfinite(seconds) ||
       seconds<0 ||
       !am_arrange_tempo_map_valid(p,count))
        return 0;

    long double remaining=seconds;

    for(unsigned i=0;i<count;++i){
        long double k=slope(p,count,i);

        if(i+1<count){
            long double duration=segment_seconds(
                p[i].bpm,k,p[i+1].tick-p[i].tick);

            if(remaining>=duration){
                remaining-=duration;
                continue;
            }
        }

        long double tick=p[i].tick+
            segment_ticks(p[i].bpm,k,remaining);

        if(!isfinite(tick) || tick<0 ||
           tick>TICK_LIMIT)return 0;

        *out=tick;
        return 1;
    }

    return 0;
}

#include "arrange_meter_map.h"

int am_arrange_meter_valid(struct am_arrange_meter m){
    if(!m.numerator || m.numerator>64)return 0;

    unsigned d=m.denominator;
    return d && d<=64 && !(d&(d-1))
        && (AM_ARRANGE_PPQ*4)%d==0;
}

int64_t am_arrange_meter_beat(struct am_arrange_meter m){
    return am_arrange_meter_valid(m)
        ? AM_ARRANGE_PPQ*4/m.denominator : 0;
}

int64_t am_arrange_meter_bar(struct am_arrange_meter m){
    return am_arrange_meter_beat(m)*m.numerator;
}

int am_arrange_meter_map_valid(
    const struct am_arrange_meter_point *p,
    unsigned count
){
    if(!p || !count || p[0].tick!=0)return 0;

    for(unsigned i=0;i<count;++i){
        if(p[i].tick<0 ||
           !am_arrange_meter_valid(p[i].meter))
            return 0;

        if(i){
            if(p[i].tick<=p[i-1].tick)return 0;

            int64_t delta=p[i].tick-p[i-1].tick;
            int64_t bar=am_arrange_meter_bar(p[i-1].meter);

            /* A new meter starts at a bar boundary. */
            if(delta%bar)return 0;
        }
    }

    return 1;
}

int am_arrange_meter_position(
    const struct am_arrange_meter_point *p,
    unsigned count,
    int64_t tick,
    struct am_arrange_bbt *out
){
    if(!out || tick<0 ||
       !am_arrange_meter_map_valid(p,count))
        return 0;

    int64_t bars=0;
    unsigned i=0;

    while(i+1<count && p[i+1].tick<=tick){
        bars+=(p[i+1].tick-p[i].tick)
            /am_arrange_meter_bar(p[i].meter);
        ++i;
    }

    int64_t delta=tick-p[i].tick;
    int64_t beat=am_arrange_meter_beat(p[i].meter);
    int64_t bar=am_arrange_meter_bar(p[i].meter);

    out->bar=bars+delta/bar+1;
    out->beat=(unsigned)((delta%bar)/beat)+1;
    out->tick=(unsigned)(delta%beat);

    return 1;
}

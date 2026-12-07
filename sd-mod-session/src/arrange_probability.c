#include "arrange_probability.h"

static uint64_t mix(uint64_t x){
    x^=x>>30;
    x*=UINT64_C(0xbf58476d1ce4e5b9);
    x^=x>>27;
    x*=UINT64_C(0x94d049bb133111eb);
    x^=x>>31;
    return x;
}

static uint64_t append(
    uint64_t state,
    uint64_t value
){
    return mix(
        state ^ mix(
            value+UINT64_C(0x9e3779b97f4a7c15)
        )
    );
}

uint64_t am_arrange_probability_hash(
    const struct am_arrange_probability_key *k
){
    if(!k)return 0;

    uint64_t h=mix(k->seed);

    h=append(h,k->track);
    h=append(h,k->clip);
    h=append(h,k->pattern);
    h=append(h,k->event);
    h=append(h,k->cycle);
    h=append(h,k->lap);

    return h;
}

int am_arrange_probability_accept(
    const struct am_arrange_probability_key *k,
    unsigned percent
){
    if(!k || percent>100)return 0;

    if(percent==0)return 0;
    if(percent==100)return 1;

    return am_arrange_probability_hash(k)%100
        < percent;
}

#include "src/arrange_tempo_map.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(long double a,long double b){
    assert(fabsl(a-b)<1e-8L);
}

int main(void){
    const struct am_arrange_tempo_point step[]={
        {0,120,AM_TEMPO_STEP},
        {3840,90,AM_TEMPO_STEP},
        {6720,180,AM_TEMPO_STEP}
    };

    long double seconds,tick,bpm;

    assert(am_arrange_tempo_map_valid(step,3));

    assert(am_arrange_tick_to_seconds(
        step,3,3840,&seconds));
    near(seconds,2);

    assert(am_arrange_tick_to_seconds(
        step,3,6720,&seconds));
    near(seconds,4);

    assert(am_arrange_tick_to_seconds(
        step,3,9600,&seconds));
    near(seconds,5);

    assert(am_arrange_tempo_at(
        step,3,3840,&bpm));
    near(bpm,90);

    assert(am_arrange_seconds_to_tick(
        step,3,4,&tick));
    near(tick,6720);

    const struct am_arrange_tempo_point ramp[]={
        {0,120,AM_TEMPO_LINEAR},
        {15360,180,AM_TEMPO_LINEAR},
        {30720,80,AM_TEMPO_STEP}
    };

    assert(am_arrange_tempo_map_valid(ramp,3));

    assert(am_arrange_tempo_at(
        ramp,3,7680,&bpm));
    near(bpm,150);

    assert(am_arrange_tick_to_seconds(
        ramp,3,15360,&seconds));
    near(seconds,16.0L*logl(1.5L));

    for(unsigned i=0;i<=500;++i){
        long double original=i*97.25L;

        assert(am_arrange_tick_to_seconds(
            ramp,3,original,&seconds));

        assert(am_arrange_seconds_to_tick(
            ramp,3,seconds,&tick));

        near(original,tick);
    }

    /* Equal and nearly equal ramp endpoints. */
    const struct am_arrange_tempo_point flat[]={
        {0,120,AM_TEMPO_LINEAR},
        {3840,120,AM_TEMPO_LINEAR},
        {7680,120.000000001,AM_TEMPO_STEP}
    };

    assert(am_arrange_tick_to_seconds(
        flat,3,3840,&seconds));
    near(seconds,2);

    assert(am_arrange_tick_to_seconds(
        flat,3,6000,&seconds));

    assert(am_arrange_seconds_to_tick(
        flat,3,seconds,&tick));
    near(tick,6000);

    const struct am_arrange_tempo_point bad[]={
        {0,120,AM_TEMPO_STEP},
        {0,140,AM_TEMPO_STEP}
    };

    assert(!am_arrange_tempo_map_valid(bad,2));

    assert(!am_arrange_tick_to_seconds(
        step,3,-1,&seconds));

    assert(!am_arrange_seconds_to_tick(
        step,3,INFINITY,&tick));

    puts("PASS tempo map Step/Linear and bidirectional timing");
    return 0;
}

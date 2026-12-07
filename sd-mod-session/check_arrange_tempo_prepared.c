#include "src/arrange_tempo_prepared.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(long double a,long double b){
    assert(fabsl(a-b)<1e-8L);
}

int main(void){
    const struct am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP},
        {3840,90,AM_TEMPO_LINEAR},
        {6720,180,AM_TEMPO_STEP},
        {9600,140,AM_TEMPO_LINEAR},
        {19200,80,AM_TEMPO_LINEAR},
        {38400,80.000000001,AM_TEMPO_STEP}
    };

    struct am_arrange_tempo_segment storage[6];
    struct am_arrange_tempo_prepared map={0};

    assert(!am_arrange_tempo_prepare(
        points,6,storage,5,&map));

    assert(am_arrange_tempo_prepare(
        points,6,storage,6,&map));

    for(unsigned i=0;i<=4096;++i){
        long double tick=i*17.125L;
        long double a,b,back;

        assert(am_arrange_tick_to_seconds(
            points,6,tick,&a));

        assert(am_arrange_prepared_seconds(
            &map,tick,&b));

        near(a,b);

        assert(am_arrange_prepared_tick(
            &map,b,&back));

        near(tick,back);

        assert(am_arrange_tempo_at(
            points,6,tick,&a));

        assert(am_arrange_prepared_bpm(
            &map,tick,&b));

        near(a,b);
    }

    for(unsigned i=0;i<6;++i){
        long double seconds,tick,bpm;

        assert(am_arrange_prepared_seconds(
            &map,points[i].tick,&seconds));

        assert(am_arrange_prepared_tick(
            &map,seconds,&tick));

        near(tick,points[i].tick);

        assert(am_arrange_prepared_bpm(
            &map,points[i].tick,&bpm));

        near(bpm,points[i].bpm);
    }

    long double value=123;

    assert(!am_arrange_prepared_seconds(
        &map,-1,&value));

    assert(!am_arrange_prepared_tick(
        &map,INFINITY,&value));

    near(value,123);

    puts("PASS prepared tempo map matches reference");
    return 0;
}

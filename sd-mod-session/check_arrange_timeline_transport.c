#include "src/arrange_timeline_transport.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(long double a,long double b){
    assert(fabsl(a-b)<1e-7L);
}

int main(void){
    const struct am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP},
        {3840,90,AM_TEMPO_LINEAR},
        {6720,180,AM_TEMPO_STEP},
        {9600,120,AM_TEMPO_STEP}
    };

    struct am_arrange_tempo_segment storage[4];
    struct am_arrange_tempo_prepared map={0};

    assert(am_arrange_tempo_prepare(
        points,4,storage,4,&map));

    struct am_arrange_timeline_plan p={
        .epoch=7,
        .from=960,
        .to=9600,
        .rate=44100,
        .looping=1,
        .tempo=map
    };

    struct am_arrange_timeline_transport a,b;
    struct am_arrange_timeline_span x,y;

    assert(am_arrange_timeline_start(&a,&p,p.from));
    assert(am_arrange_timeline_start(&b,&p,p.from));

    uint64_t wraps_a=0,wraps_b=0;

    /* Same total frames, different buffer partition. */
    for(unsigned i=0;i<20000;++i){
        assert(am_arrange_timeline_advance(
            &a,7,44100,256,&x));

        wraps_a+=x.wraps;

        assert(am_arrange_timeline_advance(
            &b,7,44100,63,&y));

        wraps_b+=y.wraps;

        assert(am_arrange_timeline_advance(
            &b,7,44100,193,&y));

        wraps_b+=y.wraps;

        near(x.next_tick,y.next_tick);
        near(x.next_bpm,y.next_bpm);

        assert(wraps_a==wraps_b);
    }

    assert(wraps_a>10);

    assert(am_arrange_timeline_seek(&a,6720));

    assert(am_arrange_timeline_advance(
        &a,7,44100,128,&x));

    near(x.tick,6720);
    near(x.bpm,180);

    am_arrange_timeline_stop(&a);

    assert(!am_arrange_timeline_advance(
        &a,7,44100,128,&x));

    /* Non-looping: exact final playable frame count. */
    p.from=0;
    p.to=3840;
    p.looping=0;

    assert(am_arrange_timeline_start(&a,&p,0));

    uint64_t frames=0;

    while(am_arrange_timeline_advance(
        &a,7,44100,128,&x)){
        frames+=x.frames;
    }

    assert(frames==88200);
    assert(!a.running);

    /* A short loop can wrap repeatedly in one buffer. */
    p.from=0;
    p.to=1;
    p.looping=1;

    assert(am_arrange_timeline_start(&a,&p,0));

    assert(am_arrange_timeline_advance(
        &a,7,44100,128,&x));

    assert(x.wraps>1);

    /* Stale epoch must stop the transport. */
    assert(!am_arrange_timeline_advance(
        &a,8,44100,128,&x));

    assert(a.fault && !a.running);

    printf("PASS variable tempo transport: %llu wraps\n",
        (unsigned long long)wraps_a);

    return 0;
}

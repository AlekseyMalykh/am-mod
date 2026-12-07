#include "src/arrange_event_gate.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(long double a,long double b){
    assert(fabsl(a-b)<1e-8L);
}

int main(void){
    const struct am_arrange_tempo_point points[]={
        {0,120,AM_TEMPO_STEP},
        {1920,60,AM_TEMPO_STEP},
        {4800,180,AM_TEMPO_STEP}
    };

    struct am_arrange_tempo_segment storage[3];

    struct am_arrange_tempo_prepared tempo={0};

    assert(am_arrange_tempo_prepare(
        points,3,storage,3,&tempo));

    struct am_arrange_timeline_plan p={
        .epoch=7,
        .from=0,
        .to=4800,
        .rate=44100,
        .looping=1,
        .tempo=tempo
    };

    struct am_arrange_timeline_transport t={0};

    assert(am_arrange_timeline_start(&t,&p,0));

    long double end;

    /* Gate entirely inside the first tempo segment. */
    assert(am_arrange_event_gate_end(
        &t,0,960,0,&end));

    near(end,0.5L);

    /* Gate crosses the tempo boundary. */
    assert(am_arrange_event_gate_end(
        &t,960,1920,0,&end));

    near(end,2.0L);

    /* Gate ends exactly at the loop boundary. */
    assert(am_arrange_event_gate_end(
        &t,3840,960,0,&end));

    near(end,4.0L);

    /* Gate continues into the next loop. */
    assert(am_arrange_event_gate_end(
        &t,3840,1920,0,&end));

    near(end,4.5L);

    /* Same event on the seventh loop. */
    assert(am_arrange_event_gate_end(
        &t,3840,1920,6,&end));

    near(end,28.5L);

    /* Gate crosses several loops. */
    assert(am_arrange_event_gate_end(
        &t,0,14400,0,&end));

    near(end,12.0L);

    /* Nonzero loop start. */
    p.from=960;

    assert(am_arrange_timeline_start(
        &t,&p,1920));

    assert(am_arrange_event_gate_end(
        &t,3840,1920,0,&end));

    near(end,4.0L);

    /* Linear playback does not wrap its gate. */
    p.from=0;
    p.looping=0;

    assert(am_arrange_timeline_start(
        &t,&p,0));

    assert(am_arrange_event_gate_end(
        &t,3840,1920,0,&end));

    near(end,4.0L+1.0L/3.0L);

    /* Invalid inputs preserve the output. */
    end=123;

    assert(!am_arrange_event_gate_end(
        &t,4800,960,0,&end));

    assert(!am_arrange_event_gate_end(
        &t,0,-1,0,&end));

    assert(!am_arrange_event_gate_end(
        &t,0,960,1,&end));

    near(end,123);

    puts("PASS event gates across tempo and loop boundaries");

    return 0;
}

#ifndef AM_ARRANGE_TIMELINE_TRANSPORT_H
#define AM_ARRANGE_TIMELINE_TRANSPORT_H

#include "arrange_tempo_prepared.h"

#ifdef __cplusplus
extern "C" {
#endif

struct am_arrange_timeline_plan {
    uint64_t epoch;
    int64_t from,to;
    unsigned rate,looping;
    struct am_arrange_tempo_prepared tempo;
};

struct am_arrange_timeline_transport {
    struct am_arrange_timeline_plan plan;
    uint64_t frames;
    long double from_seconds,to_seconds;
    long double origin;
    unsigned running,fault;
};

struct am_arrange_timeline_span {
    uint64_t epoch,frame,wraps;
    unsigned frames,ended;
    long double seconds,next_seconds;

    /* Unwrapped elapsed time relative to loop start.
     * Never resets at a loop boundary.
     */
    long double elapsed,next_elapsed;
    uint64_t lap,next_lap;
    long double tick,next_tick;
    long double bpm,next_bpm;
};

int am_arrange_timeline_start(
    struct am_arrange_timeline_transport *,
    const struct am_arrange_timeline_plan *,
    int64_t at
);

int am_arrange_timeline_seek(
    struct am_arrange_timeline_transport *,
    int64_t at
);

int am_arrange_timeline_retime(struct am_arrange_timeline_transport*,const struct am_arrange_timeline_plan*);

void am_arrange_timeline_stop(
    struct am_arrange_timeline_transport *
);

int am_arrange_timeline_advance(
    struct am_arrange_timeline_transport *,
    uint64_t epoch,
    unsigned rate,
    unsigned frames,
    struct am_arrange_timeline_span *
);

#ifdef __cplusplus
}
#endif
#endif

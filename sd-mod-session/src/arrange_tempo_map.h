#ifndef AM_ARRANGE_TEMPO_MAP_H
#define AM_ARRANGE_TEMPO_MAP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum am_arrange_tempo_curve {
    AM_TEMPO_STEP=0,
    AM_TEMPO_LINEAR=1
};

struct am_arrange_tempo_point {
    int64_t tick;
    double bpm;
    unsigned curve;
};

/* Curve describes the segment to the next point.
 * The final point remains constant.
 * Linear means BPM linear in musical ticks.
 */

int am_arrange_tempo_map_valid(
    const struct am_arrange_tempo_point *,
    unsigned count
);

int am_arrange_tempo_at(
    const struct am_arrange_tempo_point *,
    unsigned count,
    long double tick,
    long double *bpm
);

int am_arrange_tick_to_seconds(
    const struct am_arrange_tempo_point *,
    unsigned count,
    long double tick,
    long double *seconds
);

int am_arrange_seconds_to_tick(
    const struct am_arrange_tempo_point *,
    unsigned count,
    long double seconds,
    long double *tick
);

#ifdef __cplusplus
}
#endif
#endif

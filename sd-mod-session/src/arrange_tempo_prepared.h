#ifndef AM_ARRANGE_TEMPO_PREPARED_H
#define AM_ARRANGE_TEMPO_PREPARED_H

#include "arrange_tempo_map.h"

#ifdef __cplusplus
extern "C" {
#endif

struct am_arrange_tempo_segment {
    int64_t tick;
    long double seconds;
    long double bpm;
    long double slope;
};

struct am_arrange_tempo_prepared {
    const struct am_arrange_tempo_segment *segments;
    unsigned count;
};

/* Prepare outside the audio thread.
 * Storage belongs to the caller and must remain immutable
 * for the entire lifetime of the published map.
 */
int am_arrange_tempo_prepare(
    const struct am_arrange_tempo_point *,
    unsigned count,
    struct am_arrange_tempo_segment *storage,
    unsigned capacity,
    struct am_arrange_tempo_prepared *
);

int am_arrange_prepared_seconds(
    const struct am_arrange_tempo_prepared *,
    long double tick,
    long double *seconds
);

int am_arrange_prepared_tick(
    const struct am_arrange_tempo_prepared *,
    long double seconds,
    long double *tick
);

int am_arrange_prepared_bpm(
    const struct am_arrange_tempo_prepared *,
    long double tick,
    long double *bpm
);

#ifdef __cplusplus
}
#endif
#endif

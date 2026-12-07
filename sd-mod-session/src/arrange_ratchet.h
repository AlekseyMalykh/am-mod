#ifndef AM_ARRANGE_RATCHET_H
#define AM_ARRANGE_RATCHET_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct am_arrange_ratchet_part {
    int64_t onset;
    int64_t duration;
    unsigned index;
    unsigned count;
};

/*
 * Split a source gate into evenly distributed
 * musical sub-gates without losing remainder ticks.
 *
 * No allocation, locks, native calls or random state.
 */
int am_arrange_ratchet_part_get(
    int64_t onset,
    int64_t duration,
    unsigned count,
    unsigned index,
    struct am_arrange_ratchet_part *out
);

#ifdef __cplusplus
}
#endif
#endif

#ifndef AM_ARRANGE_EVENT_GATE_H
#define AM_ARRANGE_EVENT_GATE_H

#include "arrange_timeline_transport.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Resolve the end of a musical gate on the unwrapped
 * transport timeline.
 *
 * onset: absolute musical tick inside the play range.
 * duration: musical duration in ticks.
 * lap: loop occurrence of the onset.
 *
 * Gates may cross multiple loop boundaries.
 * No voice ownership, allocation or native calls.
 */
int am_arrange_event_gate_end(
    const struct am_arrange_timeline_transport *,
    int64_t onset,
    int64_t duration,
    uint64_t lap,
    long double *elapsed
);

#ifdef __cplusplus
}
#endif
#endif

#ifndef AM_ARRANGE_EVENT_CLOCK_H
#define AM_ARRANGE_EVENT_CLOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Resolve an event crossing within the current audio buffer.
 *
 * begin: unwrapped musical position at buffer start.
 * step: ticks per audio frame.
 * target: unwrapped musical event position.
 * frames: playable frames in this buffer.
 *
 * Buffer interval is [begin, begin + frames * step).
 * The returned frame is the first sample at or after target.
 * A crossing rounded to frames belongs to the next buffer.
 *
 * Return:
 *  1: event belongs to this buffer
 *  0: event belongs to another buffer
 * -1: invalid arguments
 */
int am_arrange_event_offset(
    long double begin,
    long double step,
    long double target,
    unsigned frames,
    unsigned *offset
);

#ifdef __cplusplus
}
#endif
#endif

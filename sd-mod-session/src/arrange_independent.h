#ifndef AM_ARRANGE_INDEPENDENT_H
#define AM_ARRANGE_INDEPENDENT_H
#include <stdint.h>
#include "step_native.h"
/* T4: independent Arrange note emission.
 * Arrange notes are no longer written into the service Seq 128 for live Play.
 * The UI publishes an immutable plan (native step events, ticks relative to the
 * Seq 128 start). The engine tick hook (2118c20, audio thread) emits each note
 * through the stock explicit-track entry 211aa30 at the exact engine time,
 * like the stock player; voices, durations and releases stay native. */
#define AM_ARRANGE_INDEPENDENT_CAPACITY 8192u
/* UI owner. events sorted by time; track = native Track of the rendered list. */
int am_arrange_independent_publish(uintptr_t image,void *track,const struct step_event *events,
                                   unsigned count,int64_t span,uint64_t epoch);
void am_arrange_independent_clear(void);
unsigned am_arrange_independent_active(void);
/* Hook installer, called from the MIDI native constructor. */
int am_arrange_independent_hook_words(const uint32_t **words);
void am_arrange_independent_tick(void *engine,unsigned a,int64_t limit,void *c);
extern void (*am_arrange_independent_original)(void*,unsigned,int64_t,void*);
#endif

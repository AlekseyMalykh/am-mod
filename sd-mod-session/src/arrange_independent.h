#ifndef AM_ARRANGE_INDEPENDENT_H
#define AM_ARRANGE_INDEPENDENT_H
#include <stdint.h>
#include "step_native.h"
/* T4: independent Arrange note emission.
 * Arrange notes are no longer written into the service Seq 128 for live Play.
 * The UI publishes an immutable plan (native step events, ticks relative to the
 * Seq 128 start). The engine tick hook (2118c20, audio thread) emits each note
 * through stock sequence input 211a230 with musical time and frame offset kept separate,
 * like the stock player; voices, durations and releases stay native. */
#define AM_ARRANGE_INDEPENDENT_CAPACITY 8192u
/* UI owner. events sorted by time; track = native Track of the rendered list. */
int am_arrange_independent_publish(uintptr_t image,void *track,const struct step_event *events,
                                   unsigned count,int64_t span,uint64_t epoch);
/* Arm the exact first native window before Play/Continue. Never used for live rebuilds. */
void am_arrange_independent_start_at(int64_t tick);
/* Live music owner only, once BEFORE native pulse processing for a buffer.
 * Tick callbacks must never mutate the clock from inside a pulse callback. */
void am_arrange_independent_before_music(void*engine);
void am_arrange_independent_clear(void);
unsigned am_arrange_independent_active(void);
/* Hook installer, called from the MIDI native constructor. */
int am_arrange_independent_hook_words(const uint32_t **words);
void am_arrange_independent_tick(void *engine,unsigned a,int64_t limit,void *c);
extern void (*am_arrange_independent_original)(void*,unsigned,int64_t,void*);
/* 2118ed0: the same tick through the secondary base (this = engine+0x98). */
void am_arrange_independent_tick2(void *self,unsigned a,int64_t limit,void *c);
extern void (*am_arrange_independent_original2)(void*,unsigned,int64_t,void*);
#endif

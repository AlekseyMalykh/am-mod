#ifndef AM_ARRANGE_TEMPO_CLOCK_H
#define AM_ARRANGE_TEMPO_CLOCK_H
#include <stdint.h>
/* Pinned native music-executor owner only. The fresh clock belongs to the
 * current Engine callback; no old clock pointer is ever dereferenced. */
int am_arrange_tempo_clock_supported(uintptr_t image);
void am_arrange_tempo_clock_project(uint64_t epoch);
void am_arrange_tempo_clock_tick(uintptr_t image,void *clock,int active);
void am_arrange_tempo_clock_stats(unsigned out[4]);
#endif

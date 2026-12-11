#ifndef AM_ARRANGE_PLAYBACK_LIVE_H
#define AM_ARRANGE_PLAYBACK_LIVE_H
#include <stdint.h>
#include "arrange_audio_player.h"
#ifdef __cplusplus
extern "C" {
#endif
/* UI producer; unsupported sources return 0 for whole-song legacy fallback.
 * -1 is a failed supported Start: never silently fall back after publication. */
int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm) __attribute__((weak));
/* Mixer audio owner: 0 = legacy, 1 = owned (possibly silent), -1 = fault. */
int am_arrange_playback_audio(unsigned frames,unsigned rate,arrange_audio_emit,void*) __attribute__((weak));
void am_arrange_playback_stop(void) __attribute__((weak));
unsigned am_arrange_playback_fault(void) __attribute__((weak));
unsigned am_arrange_playback_state(void) __attribute__((weak));
int64_t am_arrange_playback_clock(uint64_t*,unsigned*) __attribute__((weak));
void am_arrange_playback_collect(void) __attribute__((weak));
void am_arrange_playback_bind(uintptr_t) __attribute__((weak));
#ifdef __cplusplus
}
#endif
#endif

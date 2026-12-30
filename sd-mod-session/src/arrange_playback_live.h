#ifndef AM_ARRANGE_PLAYBACK_LIVE_H
#define AM_ARRANGE_PLAYBACK_LIVE_H
#include <stdint.h>
#include "arrange_audio_player.h"
#include "arrange_audio_edit.h"
#include "arrange_capture_clock.h"
#include "arrange_automation.h"
#ifdef __cplusplus
extern "C" {
#endif
/* UI producer; unsupported sources return 0 for whole-song legacy fallback.
 * -1 is a failed supported Start: never silently fall back after publication. */
int am_arrange_playback_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm) __attribute__((weak));
/* Audition one immutable audio draft. No Store, MIDI, Sequence or Song edits. */
int am_arrange_playback_audio_preview(uint64_t clip,const struct pt_audio_edit*,int64_t offset,int64_t length,unsigned loop,double bpm) __attribute__((weak));
int am_arrange_playback_record_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar) __attribute__((weak));
int am_arrange_playback_capture_start(int64_t from,int64_t to,int64_t at,unsigned loop,double bpm,unsigned beats,unsigned ticks,unsigned per_bar) __attribute__((weak));
/* Serialized Mixer owner only: 1 owned (including silent pre-roll), 0 legacy. */
int am_arrange_playback_capture_clock(unsigned,unsigned,struct am_arrange_capture_span*) __attribute__((weak));
int64_t am_arrange_playback_automation_clock(uint64_t *epoch,uint64_t *lap) __attribute__((weak));
int64_t am_arrange_playback_clock_lap(uint64_t*,unsigned*,uint64_t*) __attribute__((weak));
uint64_t am_arrange_playback_count_in_frames(void) __attribute__((weak));
/* Mixer audio owner: 0 = legacy, 1 = owned (possibly silent), -1 = fault. */
int am_arrange_playback_automation_position(uint64_t *epoch,long double *tick) __attribute__((weak));
int am_arrange_playback_automation_stamp(uint64_t *epoch,int64_t *tick,uint64_t *lap) __attribute__((weak));
/* Current audio owner only, JUCE PositionInfo at a PCM offset. */
int am_arrange_playback_flex_position(unsigned offset,void *position88,unsigned *available) __attribute__((weak));
int am_arrange_playback_mix_automation(struct am_auto_mix out[AM_AUTO_TRACKS]) __attribute__((weak));
int am_arrange_synth_render(unsigned slot,float*,float*,unsigned) __attribute__((weak));
int am_arrange_playback_audio(unsigned frames,unsigned rate,arrange_audio_emit,void*) __attribute__((weak));
int am_arrange_playback_refresh(void) __attribute__((weak)); /* UI: notes-only update without transport restart; -3 retry. */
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

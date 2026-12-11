#ifndef AM_RECORD_COUNT_IN_H
#define AM_RECORD_COUNT_IN_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {RCI_SAMPLE=1,RCI_ARRANGE,RCI_MIDI_PUNCH,RCI_NATIVE_PLAY,RCI_NATIVE_RECORD};
/* UI owns scheduling. Optional in fixture/legacy builds. */
unsigned record_count_in_get(void) __attribute__((weak));
unsigned record_count_in_meter_get(void) __attribute__((weak));
int record_count_in_meter_set(unsigned) __attribute__((weak));
int record_count_in_meter(unsigned*,unsigned*) __attribute__((weak));
int record_count_in_set(unsigned) __attribute__((weak));
/* Arrange recorder count-in (bars), separate from Sample Record / native Seq recording. */
unsigned record_count_in_arrange_get(void) __attribute__((weak));
int record_count_in_arrange_set(unsigned) __attribute__((weak));
int record_count_in_wait(unsigned,float) __attribute__((weak));
/* UI reserves the shared display; music owner publishes progress. No wall
 * clock or synthetic output click: independent playback supplies native clicks. */
int record_count_in_audio_prepare(unsigned,unsigned*,unsigned*,unsigned*) __attribute__((weak));
void record_count_in_audio_progress(unsigned,unsigned) __attribute__((weak));
int record_count_in_due(unsigned) __attribute__((weak));
unsigned record_count_in_active(void) __attribute__((weak));
unsigned record_count_in_left(void) __attribute__((weak));
void record_count_in_finish(unsigned) __attribute__((weak));
void record_count_in_cancel(void) __attribute__((weak));
float record_count_in_tempo(void) __attribute__((weak));
/* Final output only, after all input/track recording taps. Audio owner only. */
int record_count_in_render(float*,float*,unsigned,unsigned,float) __attribute__((weak));
#ifdef __cplusplus
}
#endif
#endif

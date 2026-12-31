#ifndef AM_SAMPLE_LIVE_TUNER_H
#define AM_SAMPLE_LIVE_TUNER_H
#include <stdint.h>
/* Reserved non-pointer identity for the live Synth tap. */
#define TUNER_SYNTH_SOURCE UINTPTR_MAX
#ifdef __cplusplus
extern "C" {
#endif
/* Input tuner, UI thread only. Independent from the PCM worker. */
int input_key_estimate(unsigned session,float hz,unsigned *frames);
/* UI owner: NULL program disables capture; no native pointer is dereferenced. */
void sample_live_tuner_target(uintptr_t program,unsigned pad);
/* Live engine clock, including blocks where the selected Sound is silent. */
void sample_live_tuner_clock(unsigned frames,unsigned rate);
/* Audio owner, one live engine only. NULL channels mean a silent buffer.
 * Bounded PCM copies only: no allocation, locks, waits or pitch analysis. */
void sample_live_tuner_push(uintptr_t program,unsigned pad,const float *left,
                            const float *right,unsigned frames,unsigned rate);
/* UI: only fresh pitch of the currently requested Sound is returned. */
int sample_live_tuner_info(float *hz,unsigned *pad);
/* UI thread. Pass a new session to clear the analysis. Result 0..11 major,
 * 12..23 minor, -1 insufficient evidence, -2 ambiguous. */
void sample_live_tuner_key_session(unsigned session);
int sample_live_tuner_key(unsigned *frames);
#ifdef __cplusplus
}
#endif
#endif

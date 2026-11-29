#ifndef AM_ARRANGE_AUDIO_CACHE_H
#define AM_ARRANGE_AUDIO_CACHE_H
#include "arrange_audio_window.h"
#ifdef __cplusplus
extern "C" {
#endif
/* UI/control owner, transport stopped or recorder waiting. 1 ready, 0 queued,
 * -1 refused; no mutations of original source pads/markers. */
int arrange_audio_cache_prepare(struct arrange_audio_window*,unsigned count,uint64_t receipt);
const char*arrange_audio_cache_error(void);
unsigned arrange_audio_cache_missing(void);
void arrange_audio_cache_abandon(void);
void arrange_audio_cache_consumed(void);
void arrange_audio_cache_tick(void);
#ifdef __cplusplus
}
#endif
#endif

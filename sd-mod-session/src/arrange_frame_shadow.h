#ifndef AM_ARRANGE_FRAME_SHADOW_H
#define AM_ARRANGE_FRAME_SHADOW_H
#include "arrange_frame_bridge.h"
/* Diagnostic only: UI is the sole command producer; the outer live engine
 * callback is the sole consumer. No access to native audio or project data. */
void am_arrange_shadow_ui(uint64_t epoch,int64_t from,int64_t to,int64_t requested,
                          int64_t native_at,double bpm,unsigned looping,uint64_t now);
void am_arrange_shadow_stop(void);
/* scope=0 means non-live. A nested call or repeated live scope is ignored.
 * binding is the Mixer generation, separate from the Store project epoch. */
void am_arrange_shadow_audio(uint64_t scope,uint64_t previous_scope,uint64_t epoch,
                             uint64_t binding,double rate,unsigned frames);
int am_arrange_shadow_read(struct am_frame_snapshot*);
#endif

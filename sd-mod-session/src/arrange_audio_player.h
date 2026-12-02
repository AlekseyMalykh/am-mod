#ifndef AM_ARRANGE_AUDIO_PLAYER_H
#define AM_ARRANGE_AUDIO_PLAYER_H
#include "arrange_audio_window.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Control owner. Assets are relative to directory. 0 loading, 1 published, -1 refused.
 * Publication preserves the previous graph on failure; no pad or sample is edited. */
int arrange_audio_player_prepare(const struct arrange_audio_window*,const char assets[][128],unsigned,
 const char*directory,uint64_t epoch,uint64_t receipt,int64_t length,int looping);
int arrange_audio_player_commit(uint64_t epoch,uint64_t receipt);
const char*arrange_audio_player_error(void);
void arrange_audio_player_enable(int);
/* UI/control heartbeat: reclaim retired graphs and release stopped/stale PCM off RT. */
void arrange_audio_player_collect(uint64_t epoch,int retain);
/* Single audio owner. The callback receives already cleared stereo scratch per clip.
 * tick is local to the rendered Arrange range; step is ticks/output sample. */
typedef int (*arrange_audio_emit)(void*,unsigned,const float*,const float*,unsigned);
int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit,void*);
#ifdef __cplusplus
}
#endif
#endif

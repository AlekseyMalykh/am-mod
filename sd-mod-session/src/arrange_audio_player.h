#ifndef AM_ARRANGE_AUDIO_PLAYER_H
#define AM_ARRANGE_AUDIO_PLAYER_H
#include "arrange_audio_window.h"
#include "arrange_timeline_transport.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Control owner. Assets are relative to directory. 0 loading, 1 published, -1 refused.
 * Absent files are silent windows; malformed files still refuse preparation.
 * Publication preserves the previous graph on failure; no pad or sample is edited. */
int arrange_audio_player_prepare(const struct arrange_audio_window*,const char assets[][128],unsigned,
 const char*directory,uint64_t epoch,uint64_t receipt,int64_t length,int looping);
int arrange_audio_player_commit(uint64_t epoch,uint64_t receipt);
const char*arrange_audio_player_error(void);
void arrange_audio_player_enable(int);
/* UI marks exclusive offline ownership; live callbacks must not play this graph. */
void arrange_audio_player_export(int on);
/* UI/control heartbeat: reclaim retired graphs and release stopped/stale PCM off RT. */
void arrange_audio_player_collect(uint64_t epoch,int retain);
/* Single audio owner. The callback receives already cleared stereo scratch per clip.
 * tick is local to the rendered Arrange range; step is ticks/output sample. */
/* emit(user, source pad, out, left, right, frames): out 255 = source pad route, 0 Master, 1..8 Mixer A-H. */
typedef int (*arrange_audio_emit)(void*,unsigned,unsigned,const float*,const float*,unsigned);
/* Block mix table (control owner writes, audio owner reads; seqlock, no allocation).
 * begin, then mix(slot,key,out,dB,pan -1..1), then end(count). dB <= -100 is off.
 * window.mix supplies the block key; zero retains legacy window.track lookup. */
void arrange_audio_player_mix_begin(void);
void arrange_audio_player_mix(unsigned,uint64_t,unsigned,float,float);
void arrange_audio_player_mix_end(unsigned);
int arrange_audio_player_render_offline_at(double tick,double step,unsigned frames,unsigned rate,int64_t frame,arrange_audio_emit,void*);
int arrange_audio_player_render(double tick,double step,unsigned frames,arrange_audio_emit,void*);
/* Sample-clock playback: tempo changes never resample the source WAV.
 * Musical block bounds still determine when it may sound. */
int arrange_audio_player_render_at(double tick,double step,unsigned frames,unsigned rate,int64_t frame,arrange_audio_emit,void*);
/* Independent live path: absolute song windows, exact immutable tempo map.
 * span.frames may be shorter than the output buffer at natural song end.
 * Does not consult the native PPQ, legacy enable flag or natural-frame cache. */
int arrange_audio_player_render_timeline(const struct am_arrange_timeline_plan*,
 const struct am_arrange_timeline_span*,uint64_t receipt,unsigned frames,arrange_audio_emit,void*);
#ifdef __cplusplus
}
#endif
#endif

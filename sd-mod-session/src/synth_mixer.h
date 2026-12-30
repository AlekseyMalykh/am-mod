#ifndef AM_SYNTH_MIXER_H
#define AM_SYNTH_MIXER_H
#include "synth_channel.h"
#include "synth_tracks.h"
#ifdef __cplusplus
extern "C" {
#endif
struct am_synth_mixer;
struct mixer_fx_monitor;
int am_synth_mixer_monitor(struct am_synth_mixer*,uint64_t,uint64_t,unsigned,struct mixer_fx_monitor*);
/* Single control producer, one audio renderer. Prepare/update/collect/destroy
 * are never called on audio. Destroy after audio is stopped/joined. */
struct am_synth_mixer*am_synth_mixer_create(double,unsigned,const struct fx_backend*);
int am_synth_mixer_update(struct am_synth_mixer*,const struct am_synth_channel*,unsigned,uint64_t epoch,int reset_fx);
int am_synth_mixer_ready(const struct am_synth_mixer*);
/* UI meter: independent channel output after FX, gain/pan and solo/mute.
 * Shared-source instruments have no isolated post-FX value. */
int am_synth_mixer_peak(const struct am_synth_mixer*,uint64_t id,uint64_t epoch,float*);
/* Prepare ALL changed processors before committing the project. If commit
 * rejects (stale epoch/receipt), discard the prepared bank without audio edits.
 * Single control owner; nested updates from commit are rejected. */
typedef int (*am_synth_channel_commit)(void*);
int am_synth_mixer_update_committed(struct am_synth_mixer*,const struct am_synth_channel*,unsigned,uint64_t epoch,am_synth_channel_commit,void*);
void am_synth_mixer_collect(struct am_synth_mixer*);
void am_synth_mixer_destroy(struct am_synth_mixer*);
/* Returns 0 on invalid/resource/busy update; previous bank remains complete. */
/* Audio: adopt once, then use the exact same bank for masks and this render. */
void am_synth_mixer_begin(struct am_synth_mixer*,int offline,unsigned*current,unsigned*previous,unsigned*position,unsigned*total);
typedef float (*am_synth_mixer_gate)(void*,unsigned solo,unsigned destination,unsigned frame,unsigned previous);
int am_synth_mixer_render_gated(struct am_synth_mixer*,unsigned,int offline,am_synth_track_emit,void*,am_synth_mixer_gate,void*);
int am_synth_mixer_render_gated_keyed(struct am_synth_mixer*,unsigned,int offline,am_synth_track_emit,void*,am_synth_mixer_gate,void*,const float*const keys[FX_SIDECHAIN_KEYS]);
int am_synth_mixer_render(struct am_synth_mixer*,unsigned,int offline,am_synth_track_emit,void*);
#ifdef __cplusplus
}
#endif
#endif

#ifndef AM_SYNTH_MIXER_H
#define AM_SYNTH_MIXER_H
#include "synth_channel.h"
#include "synth_tracks.h"
#ifdef __cplusplus
extern "C" {
#endif
struct am_synth_mixer;
/* Single control producer, one audio renderer. Prepare/update/collect/destroy
 * are never called on audio. Destroy after audio is stopped/joined. */
struct am_synth_mixer*am_synth_mixer_create(double,unsigned,const struct fx_backend*);
int am_synth_mixer_update(struct am_synth_mixer*,const struct am_synth_channel*,unsigned,uint64_t epoch,int reset_fx);
int am_synth_mixer_ready(const struct am_synth_mixer*);
void am_synth_mixer_collect(struct am_synth_mixer*);
void am_synth_mixer_destroy(struct am_synth_mixer*);
/* Returns 0 on invalid/resource/busy update; previous bank remains complete. */
int am_synth_mixer_render(struct am_synth_mixer*,unsigned,int offline,am_synth_track_emit,void*);
#ifdef __cplusplus
}
#endif
#endif

#ifndef AM_SYNTH_TRACKS_H
#define AM_SYNTH_TRACKS_H
#include "synth.h"
#ifdef __cplusplus
extern "C" {
#endif
#define AM_TRACK_SYNTHS 8u
struct am_track_synth {uint64_t id;unsigned carrier,output;int level,pan;unsigned char parameters[AM_SYNTH_PARAMS];unsigned follow_input;};
struct am_track_synth_route {uint64_t id,serial;unsigned slot,carrier,output;};
/* UI owner. Stable track identities own voices; slot numbers are runtime only. */
int am_synth_tracks_publish(const char*program,uint64_t epoch,uint64_t generation,const struct am_track_synth*,unsigned);
void am_synth_tracks_clear(void);
void am_synth_tracks_stop(void);
int am_synth_track_binding(uint64_t id,uint64_t epoch,unsigned*carrier);
int am_synth_track_identity(uint64_t epoch,uint64_t id,struct am_track_synth_route*);
int am_synth_track_slot(uint64_t id,uint64_t epoch,unsigned*slot);
int am_synth_track_follows_input(uint64_t id);
uint64_t am_synth_track_slot_id(unsigned slot); /* lock-free stable identity, 0 if unbound */
/* UI pins the current performance destination before the first pad press.
 * slot >= AM_SYNTH_INSTANCES clears the pin. Keys/16 Levels also pins its slot. */
void am_synth_tracks_live_slot(unsigned slot);
/* Single audio owner. Idle sleep observes the complete instrument FX tail. */
int am_synth_slot_sleeping(unsigned slot);
void am_synth_slot_quiet(unsigned slot,unsigned frames,int silent);
void am_synth_track_wake(uint64_t epoch,uint64_t id);
int am_synth_track_sleeping(uint64_t epoch,uint64_t id);
void am_synth_track_quiet(uint64_t epoch,uint64_t id,unsigned frames,int silent);
int am_synth_track_route(uint64_t generation,const char*program,unsigned carrier,struct am_track_synth_route*);
typedef int (*am_synth_track_emit)(void*,unsigned,const float*,const float*,unsigned);
int am_synth_tracks_render(unsigned frames,am_synth_track_emit,void*);
int am_synth_tracks_render_at(unsigned frames,int offline,am_synth_track_emit,void*);
/* Independent channel renderer receives raw instrument PCM, before old row gain. */
typedef int (*am_synth_channel_emit)(void*,uint64_t epoch,uint64_t id,const float*,const float*,unsigned);
int am_synth_tracks_render_channels(unsigned frames,int offline,am_synth_channel_emit,void*);
uint64_t am_synth_tracks_audio_epoch(int offline);

void am_synth_tracks_export_enabled(int);
#ifdef __cplusplus
}
#endif
#endif

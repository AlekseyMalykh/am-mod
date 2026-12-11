#ifndef AM_ARRANGE_TIMELINE_BRIDGE_H
#define AM_ARRANGE_TIMELINE_BRIDGE_H
#include "arrange_timeline_transport.h"
#include <stdatomic.h>

/* UI producer / audio consumer. All queued tempo data is owned by value.
 * No native Song, Sequence, Track, wall-clock time, allocation or RT locks.
 * Initialize before either owner runs; never reset an active bridge. */
#define AM_TIMELINE_QUEUE 8u
#define AM_TIMELINE_POINTS 128u
enum am_timeline_command_kind {AM_TIMELINE_START=1,AM_TIMELINE_SEEK,AM_TIMELINE_STOP};
struct am_timeline_command {
 unsigned kind,rate,looping,count;
 uint64_t epoch,ticket;
 int64_t from,to,at;
 struct am_arrange_tempo_segment segments[AM_TIMELINE_POINTS];
};
struct am_timeline_snapshot {
 uint64_t epoch,serial,acknowledged,frame,wraps;
 double position,bpm;
 unsigned running,valid,accepted,fault;
};
struct am_timeline_bridge {
 _Atomic unsigned head,tail;
 struct am_timeline_command queue[AM_TIMELINE_QUEUE];
 uint64_t submitted; /* UI only */
 struct am_arrange_tempo_segment segments[AM_TIMELINE_POINTS];
 struct am_arrange_timeline_transport core; /* audio only */
 struct am_timeline_snapshot audio;
 _Atomic uint64_t generation,epoch,serial,acknowledged,frame,wraps,position_bits,bpm_bits;
 _Atomic unsigned running,valid,accepted,fault;
};
void am_timeline_bridge_init(struct am_timeline_bridge*);
/* UI: prepare and validate the map before publishing. Returned ticket is not
 * acceptance. Stop has one reserved queue slot, and must be retried if full. */
uint64_t am_timeline_bridge_start(struct am_timeline_bridge*,uint64_t epoch,
 int64_t from,int64_t to,int64_t at,unsigned rate,unsigned looping,
 const struct am_arrange_tempo_point*,unsigned count);
uint64_t am_timeline_bridge_seek(struct am_timeline_bridge*,uint64_t epoch,int64_t at);
uint64_t am_timeline_bridge_stop(struct am_timeline_bridge*,uint64_t epoch);
/* Audio: once per outer live output buffer. Consumers use precisely this
 * span and core map for notes, releases, WAV and metronome. Invalid binding,
 * epoch or rate stops playback; it never falls back to native clock time. */
int am_timeline_bridge_process(struct am_timeline_bridge*,uint64_t epoch,
 unsigned rate,unsigned frames,struct am_arrange_timeline_span*);
int am_timeline_bridge_read(const struct am_timeline_bridge*,struct am_timeline_snapshot*);
#endif

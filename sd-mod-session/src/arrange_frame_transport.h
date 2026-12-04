#ifndef AM_ARRANGE_FRAME_TRANSPORT_H
#define AM_ARRANGE_FRAME_TRANSPORT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* One audio owner only, including command application at buffer boundaries.
 * UI commands/snapshots require a separate queue/publication adapter. No native
 * Song/Sequence, wall clock, allocation, locks or file access in this core.
 * Zero-initialize state before first start. Musical positions use 960 PPQ;
 * frame and origin restart at tempo/seek commands, serial identifies the change. */
enum am_arrange_frame_fault {AM_FRAME_OK,AM_FRAME_ARGUMENT,AM_FRAME_EPOCH,AM_FRAME_RATE,AM_FRAME_OVERFLOW};
struct am_arrange_frame_plan {uint64_t epoch;int64_t from,to;double bpm;unsigned rate,looping;};
struct am_arrange_frame_transport {
 struct am_arrange_frame_plan plan;
 uint64_t serial,frames;long double origin;
 unsigned running,fault;
};
struct am_arrange_frame_span {
 uint64_t epoch,serial,frame,wraps;
 unsigned frames,ended;
 double bpm,step,local,position,next_position;
};
int am_arrange_frame_start(struct am_arrange_frame_transport*,const struct am_arrange_frame_plan*,int64_t);
int am_arrange_frame_seek(struct am_arrange_frame_transport*,int64_t);
int am_arrange_frame_tempo(struct am_arrange_frame_transport*,double);
void am_arrange_frame_stop(struct am_arrange_frame_transport*);
/* Render consumers share this span; advance exactly once per output buffer.
 * A non-looping last buffer exposes only its valid prefix in out->frames. */
int am_arrange_frame_advance(struct am_arrange_frame_transport*,uint64_t,unsigned,unsigned,struct am_arrange_frame_span*);
#ifdef __cplusplus
}
#endif
#endif

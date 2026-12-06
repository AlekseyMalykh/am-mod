#ifndef AM_ARRANGE_FRAME_BRIDGE_H
#define AM_ARRANGE_FRAME_BRIDGE_H
#include "arrange_frame_transport.h"
#include <stdatomic.h>
/* SPSC: one UI producer, one audio consumer. Init before either runs.
 * No copying/resetting the bridge while either owner is active. */
#define AM_FRAME_BRIDGE_CAP 32u
enum am_frame_command_kind {AM_FRAME_CMD_START=1, AM_FRAME_CMD_SEEK, AM_FRAME_CMD_TEMPO, AM_FRAME_CMD_STOP};
struct am_frame_command {
 unsigned kind;
 uint64_t epoch;
 struct am_arrange_frame_plan plan;
 int64_t at;
 double bpm;
};
struct am_frame_packet {struct am_frame_command command; uint64_t ticket;};
struct am_frame_snapshot {
 uint64_t epoch, serial, acknowledged;
 double position;
 unsigned running, fault, accepted, valid;
};
struct am_frame_bridge {
 _Atomic unsigned head,tail;
 struct am_frame_packet queue[AM_FRAME_BRIDGE_CAP];
 uint64_t submitted; /* UI only */
 struct am_arrange_frame_transport core; /* audio only */
 struct am_frame_snapshot audio; /* audio only */
 unsigned rate;
 /* Atomic payload avoids C data races even when a read overlaps publication. */
 _Atomic uint64_t generation, epoch, serial, acknowledged, position_bits;
 _Atomic unsigned running,fault,accepted,valid;
};
void am_frame_bridge_init(struct am_frame_bridge*);
/* Returns nonzero ticket on enqueue, zero on refusal. One queue slot reserved
 * for Stop; a full queue still requires retry. Enqueue is not acknowledgment. */
uint64_t am_frame_bridge_submit(struct am_frame_bridge*,const struct am_frame_command*);
/* Audio owner: once per live output buffer, never from offline export.
 * Returns 1 if span contains playable frames. Invalid context stops transport.
 * Commands are applied FIFO before advance. */
int am_frame_bridge_process(struct am_frame_bridge*,uint64_t epoch,unsigned rate,unsigned frames,struct am_arrange_frame_span*);
/* UI owner: bounded retry; 0 means no consistent snapshot, retry next poll.
 * acknowledged/accepted describe ONLY the last processed command. */
int am_frame_bridge_read(const struct am_frame_bridge*,struct am_frame_snapshot*);
#endif

#ifndef MPC_BATCH_COPY_H
#define MPC_BATCH_COPY_H
#include <stdint.h>
#define BATCH_MAX_ITEMS 16u
enum { BATCH_JOB_IDLE, BATCH_JOB_PREPARE, BATCH_JOB_COPY, BATCH_JOB_ROLLBACK,
       BATCH_JOB_DONE, BATCH_JOB_FAILED };
struct batch_copy_progress {unsigned phase,done,total;};
#ifdef __cplusplus
extern "C" {
#endif
void batch_copy_init(uintptr_t base);
int batch_arrange_reconcile(uintptr_t base,void*context,void*program,const void*events,unsigned count);
int batch_copy_submit(uintptr_t base,void *context,const unsigned *sources,const unsigned *destinations,unsigned count);
/* One owned job on the same native ThreadQueues worker used by stock Copy.
 * UI reads only atomic progress; acknowledge completion before another job. */
int batch_copy_begin(uintptr_t base,void *context,const unsigned *sources,const unsigned *destinations,unsigned count);
int batch_copy_begin_events(uintptr_t base,void *context,const unsigned *sources,const unsigned *destinations,unsigned count,int events);
int batch_copy_submit_events(uintptr_t base,void *context,const unsigned *sources,const unsigned *destinations,unsigned count,int events);
void batch_copy_poll(struct batch_copy_progress *result);
int batch_copy_release(void);
/* Close native Copy mode on its own worker, as stock1517dc0 does. UI must
 * wait for DONE before releasing its pad capture. No command is performed. */
enum {BATCH_EXIT_IDLE,BATCH_EXIT_PENDING,BATCH_EXIT_DONE,BATCH_EXIT_FAILED};
void batch_copy_hold_native_exit(int hold);
int batch_copy_native_release_exit(void *mode,int reason,int id);
int batch_copy_exit_begin(uintptr_t base,void *context);
unsigned batch_copy_exit_poll(void);
void batch_copy_exit_reset(void);
enum {BATCH_PREVIEW_IDLE,BATCH_PREVIEW_QUEUED,BATCH_PREVIEW_PLAYING,BATCH_PREVIEW_RECORDING,BATCH_PREVIEW_FAILED};
int batch_copy_preview(uintptr_t base,void *context,unsigned source,int down);
unsigned batch_copy_preview_status(void);
/* Event editor uses the ordinary Sample/16 Levels input on the native worker.
 * The complete 56-byte event is copied before enqueue; no borrowed UI data. */
int batch_event_preview(uintptr_t base,void *context,void *program,const void *event,unsigned key,unsigned mode);
int batch_event_preview_stop(uintptr_t base,void *context,int cancel_pending);
int batch_event_preview_override(void *properties,void *generated_event);
unsigned batch_event_preview_status(void);
unsigned batch_event_preview_pending(void);
int batch_piano_input(uintptr_t base,void *context,void *program,const void *event,unsigned key);
int batch_piano_input_stop(uintptr_t base,void *context);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
/* Isolated session-only Synth recording prototype. Not enabled in release
 * builds. Explicit empty carrier and native Tune event; occurrence is a
 * nonzero input gesture ID captured on Down and reused on Up. Gate ownership
 * stays on one music worker; trial Synth command transport is MPSC. No playback binding
 * or project serialization is created by these calls. Stop uses the existing
 * batch_piano_input_stop; the caller must stop before replacing its context. */
int batch_piano_synth_input(uintptr_t base,void *context,void *program,
                           const void *event,unsigned key,uint64_t occurrence);
unsigned batch_piano_synth_faults(void); /* asynchronous rejected Downs */
unsigned batch_piano_synth_held(void); /* music-worker snapshot; retry failed releases before closing */
/* Record through the native timing/quantize/history owner, with no Synth
 * monitor voice. Keys 0..15 local, 16..31 external; releases retain occurrence. */
int batch_piano_record_input(uintptr_t,void*,void*,const void*,unsigned key,uint64_t occurrence,uint64_t project_generation);
#endif
/* Chops are independent native Extract results, not pad Trim aliases.
 * slices[i] is a zero-based source slice index, copied before dispatch. */
int batch_chop_begin(uintptr_t base,void *context,void *services,unsigned source,
                     const unsigned *slices,const unsigned *destinations,unsigned count);
int batch_chop_submit(uintptr_t base,void *context,void *services,unsigned source,
                      const unsigned *slices,const unsigned *destinations,unsigned count);
struct batch_audio_refresh {unsigned source,target;uintptr_t expected_source,expected_target;};
/* Refresh native pad settings/FX but retain the extracted target Sample.
 * Source and target identities are checked before any Copy; one Undo group. */
int batch_audio_refresh_begin(uintptr_t,void*context,const struct batch_audio_refresh*,unsigned count);
int batch_audio_refresh_submit(uintptr_t,void*context,const struct batch_audio_refresh*,unsigned count);
struct batch_audio_range {unsigned source,target;uint64_t first,end;uintptr_t expected_sample;};
/* Control owner, transport stopped. Independent native Extract results from
 * immutable frame ranges. Source markers never change; empty targets only. */
int batch_range_begin(uintptr_t,void*context,void*services,const struct batch_audio_range*,unsigned count);
/* One independent native mono Sample, channel0 Left/1 Right. Same-pad
 * replacement is supported; Copy/Assign/conversion form one Undo command. */
int batch_mono_begin(uintptr_t base,void *context,void *services,unsigned source,unsigned target,unsigned channel);
int batch_mono_submit(uintptr_t base,void *context,void *services,unsigned source,unsigned target,unsigned channel);
void *batch_copy_source(void *program,int source);
#ifdef __cplusplus
}
#endif
#endif

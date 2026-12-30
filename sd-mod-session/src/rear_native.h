#ifndef MPC_REAR_NATIVE_H
#define MPC_REAR_NATIVE_H
#include "rear_audio.h"
#ifdef __cplusplus
extern "C" {
#endif
int rear_native_install(uintptr_t base);
int rear_native_arrange_context(uintptr_t*base,void**context,void**services,uintptr_t*program,uint64_t*epoch,uint64_t reserved[2]);
uintptr_t rear_native_arrange_sample(unsigned pad,uint64_t*frames);
typedef void *(*rear_render_fn)(void *,void *,void *);
void *rear_native_process(void *thread,void *position,void *buffer,rear_render_fn original);
void rear_native_bind(void *copy_context, void *services);
void rear_native_dead(void *copy_context);
void rear_native_project_changed(void);
void rear_native_tick(int record_screen_visible);
int rear_native_start(unsigned overwrite_mask);
int rear_native_busy(void);
int rear_native_source(void);
int rear_native_monitor(void);
int rear_native_threshold(float*db); /* stock Input Config Threshold (dB); 0 if not available */
void rear_native_monitor_on(void);
/* Recorder monitor switch: 0 Off, 1 Auto, 2 On. Returns 0 when no recorder session is live. */
int rear_native_monitor_set(unsigned value);
int rear_native_use_synth(void);                /* Synth as Input source: off Resample, then Synth mode; 0 while recording */
int rear_native_source_set(int source);      /* stock Input Config Source: 0 Mic, 1 Rear, 2 Rear L, 3 Rear R, 4 Resample, 5 USB, 6 USB L, 7 USB R */
int rear_native_threshold_set(float db);     /* stock Input Config Threshold, -96 Off, otherwise clamped -60..0 dB */
void rear_native_stop(void);
unsigned rear_native_occupied(void);
unsigned rear_native_bank_occupied(unsigned bank);
unsigned rear_native_status(void);
const char *rear_native_message(void);
void rear_native_clear(void);
int rear_ui_install(uintptr_t base);
int rear_ui_tick(void);
int rear_ui_input_config_visible(void);
int rear_ui_owns(unsigned kind, unsigned code);
int rear_ui_button(void *event);
int rear_ui_control(void *event);
int rear_ui_control_at(void *event,unsigned shift);
int rear_ui_reset_knob(unsigned column,unsigned shift);
void rear_ui_pad(unsigned pad, int down);
int rear_ui_pad_owns(void);
int rear_ui_waiting_for_play(void);
int rear_native_mic_waiting(void);
int rear_native_take_hit(int64_t *tick);       /* To Seq: sequence tick where the last take started (once per take) */
uintptr_t rear_native_current_sequence(void);  /* compare only */
int rear_native_threshold_raw(float *db);       /* stock Threshold as stored, no range check */
int rear_native_threshold_restore(float db);    /* write back a value read with rear_native_threshold_raw */
int rear_ui_light(unsigned pad, uint64_t *colour);
void rear_ui_fault(void);
#ifdef __cplusplus
}
#endif
#endif

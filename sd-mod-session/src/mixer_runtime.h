#ifndef AM_MIXER_RUNTIME_H
#define AM_MIXER_RUNTIME_H
#include "synth_channel.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The phone UI Timer owns discovery, preparation, edits and retirement.
 * The native render publishes opaque identities and owns Engine/Program/clock
 * reads. Application FX formats are borrowed on the UI owner while alive. */
void mixer_runtime_ui_tick(void);
int mixer_runtime_synth_channel_set(const struct am_synth_channel*,uint64_t epoch,uint64_t receipt);
int mixer_runtime_synth_channels_ready(void);
int mixer_runtime_synth_peak(uint64_t id,uint64_t epoch,float*);
int mixer_runtime_synth_parameter_set(uint64_t id,unsigned parameter,unsigned value,uint64_t epoch,uint64_t receipt);
int mixer_runtime_synth_prepare(void); /* UI owner, prepare channel FX before the first note. */
void mixer_runtime_ui_stop(void);
#ifdef __cplusplus
}
#endif
#endif

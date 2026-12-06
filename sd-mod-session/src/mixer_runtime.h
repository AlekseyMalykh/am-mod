#ifndef AM_MIXER_RUNTIME_H
#define AM_MIXER_RUNTIME_H
#ifdef __cplusplus
extern "C" {
#endif
/* The phone UI Timer owns discovery, preparation, edits and retirement.
 * The native render publishes opaque identities and owns Engine/Program/clock
 * reads. Application FX formats are borrowed on the UI owner while alive. */
void mixer_runtime_ui_tick(void);
int mixer_runtime_synth_prepare(void); /* UI owner, prepare channel FX before the first note. */
void mixer_runtime_ui_stop(void);
#ifdef __cplusplus
}
#endif
#endif

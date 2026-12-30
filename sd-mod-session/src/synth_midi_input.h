#ifndef AM_SYNTH_MIDI_INPUT_H
#define AM_SYNTH_MIDI_INPUT_H
#include "mixer_model.h"
#ifdef __cplusplus
extern "C" {
#endif
/* UI owner publishes only confirmed assignments. The ALSA callback resolves
 * stable instrument IDs to runtime voices when the corresponding note starts. */
void am_synth_midi_configure(uint64_t generation,uint64_t epoch,
                           const struct mixer_synth_shortcut*,const uint8_t*channel);
/* UI-owned capture session. MIDI callbacks only enqueue copied values; no
 * native project or Pattern Store operation runs on an ALSA callback. */
struct am_synth_midi_record_event {
    uint64_t id,at;
    unsigned note,velocity,down;
};
void am_synth_midi_record_begin(uint64_t generation,uint64_t epoch,uint64_t instrument);
void am_synth_midi_record_end(void);
int am_synth_midi_record_pop(struct am_synth_midi_record_event*); /* -1 = overflow */
uint64_t am_synth_midi_record_begin_owned(uint64_t generation,uint64_t epoch,uint64_t instrument);
int am_synth_midi_record_pop_owned(uint64_t session,struct am_synth_midi_record_event*); /* -2 = new owner */
void am_synth_midi_record_end_owned(uint64_t session);
#ifdef __cplusplus
}
#endif
#endif

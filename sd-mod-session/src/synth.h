#ifndef AM_SYNTH_H
#define AM_SYNTH_H
#define AM_SYNTH_INSTANCES 9u /* legacy Synth plus eight independent instruments */
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Legacy project Synth plus explicit isolated instrument contexts (trial). Notes on the synth MIDI channel (default 16) play it; the output is added to the
 * shared input chain so Input FX, monitoring and recording treat it as an input source.
 * CC on channel 16: 70 wave (0 sine, 1 saw, 2 square, 3 triangle), 71 cutoff, 72 release,
 * 73 attack, 75 decay, 76 sustain, 7 level. */
void am_synth_note(unsigned note,unsigned velocity,int on);
/* One instrument Hold voice, independent of pad/MIDI Note Off at its pitch.
 * UI publishes desired note 0..127 or -1; the audio owner performs the change. */
void am_synth_hold_set(int note);
int am_synth_hold_get(void);
/* Trial music-owner handoff. Nonzero means accepted by the bounded queue.
 * On reserves 16 command slots for matching releases. Trial builds use a
 * bounded multiple-producer queue; the audio consumer never blocks. */
int am_synth_try_note(unsigned note,unsigned velocity,int on);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
void am_synth_force_note_off(unsigned note); /* overflow/rollback safety for legacy voices at this pitch */
/* Sequencer ownership primitive, not a project/event ID. Accepted On changes
 * *out only on success. Retry an unaccepted Off; reset invalidates all owned
 * handles and pending Ons on the next audio buffer, without stopping legacy
 * pad/MIDI voices. Never persist these runtime handles in XPJ. */
struct am_synth_handle {uint64_t id;unsigned epoch;};
int am_synth_owned_on(unsigned note,unsigned velocity,struct am_synth_handle*out);
int am_synth_owned_off(struct am_synth_handle handle);
int am_synth_owned_reset(void);
#endif
void am_synth_cc(unsigned cc,unsigned value);
void am_synth_midi(const unsigned char *data,unsigned size); /* raw message, channel 16 only */
int am_synth_active(void);
uint64_t am_synth_pad_info(unsigned pad,unsigned*note); /* 16 Levels pad -> project light value (0 none) and MIDI note */
void am_synth_key(const unsigned char *data,unsigned size); /* note on/off from any channel (MIDI Input mode: Instrument) */
/* Parameters 0..6: Wave, Cutoff, Attack, Decay, Sustain, Release, Level (0..127; Wave 0..3), MIDI channel (0..15 = channel 1..16). */
#define AM_SYNTH_PARAMS 36u /* 22..35: Osc2 wave, Osc2 mix, Osc2 semitone, Sub, Noise, Drive, Osc2 fine, Bend range, Filter env A/D/S/R, Key track, LFO shape; 11..21: 11..21: Filter type, Resonance, Env>Cutoff, LFO rate, LFO depth, LFO target (Pitch/Filter/Amp), Unison (1-4), Detune, Spread, Glide, Velocity sens */
int am_synth_direct_out(void); /* synth is heard on the output even when the Input monitor is off */
void am_synth_fader(unsigned value);
void am_synth_keys_cfg(unsigned layout,unsigned root_raw,unsigned scale_raw,unsigned octave,unsigned transpose,const unsigned char*cols6);
void am_synth_keys_get_cfg(unsigned*layout,unsigned*root_raw,unsigned*scale_raw,unsigned*octave,unsigned*transpose,unsigned char*cols16);
/* Key menu values -> semitone root (with transpose 0..48 = -24..+24) and scale table index; raw 0 = project tonic / scale */
int am_synth_keys_get(void);
void am_synth_keys_set(int on); /* pads on the Sample Record screen play the synth */
void am_synth_pad(unsigned pad,int down);
struct am_synth_state{float peak,env_level,bend,mod;unsigned env_stage,voices;unsigned notes[4];}; /* env_stage: 1 attack 2 decay 3 sustain 4 release */
#define AM_SYNTH_SCOPE_POINTS 128u
struct am_synth_scope {unsigned count;float sample[AM_SYNTH_SCOPE_POINTS];};
/* Bounded audio snapshot of this instance's own PCM, before channel FX.
 * UI reader never waits for audio; failure leaves the caller's output intact. */
int am_synth_scope_read(unsigned slot,struct am_synth_scope*out);
int am_synth_peek(struct am_synth_state*out); /* live state for the Mixer illustration; 0 when the synth is idle */
int am_synth_mic_muted(void); /* synth in use and Mic param Off: the input callback silences the microphone */
unsigned am_synth_param_get(unsigned index);
int am_synth_param_value_valid(unsigned index,unsigned value);
void am_synth_param_set(unsigned index,unsigned value);
void am_synth_render_add(float *left,float *right,unsigned frames);
unsigned am_synth_instance_param_get(unsigned slot,unsigned index);
int am_synth_instance_param_set(unsigned slot,unsigned index,unsigned value);
void am_synth_instance_render(unsigned slot,float*,float*,unsigned);
int am_synth_instance_active(unsigned slot);
int am_synth_instance_peek(unsigned slot,struct am_synth_state*);
/* Independent control/worker-owned builtin renderer. Never borrows a live slot. */
void*am_synth_offline_create(const unsigned char parameters[AM_SYNTH_PARAMS]);
void am_synth_offline_destroy(void*);
int am_synth_offline_note(void*,uint64_t token,unsigned pitch,unsigned velocity,int on);
void am_synth_offline_render(void*,float*,float*,unsigned);
/* Audio owner only: queues/hold/voices, without external-plugin idle activity. */
int am_synth_instance_has_notes(unsigned slot);
int am_synth_instance_ready(unsigned slot);
void am_synth_instance_render_offline(unsigned slot,float*,float*,unsigned);
unsigned am_synth_instance_activity(unsigned slot);
/* Audio owner: no note was played since slot replacement/project load. */
int am_synth_instance_unplayed(unsigned slot);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
int am_synth_instance_owned_on(unsigned,unsigned,unsigned,struct am_synth_handle*);
/* Thread-local scope for Arrange-owned On commands; returns previous clip. */
uint64_t am_synth_arrange_clip_scope(uint64_t);
/* Serialized DSP owner only; kills matching Arrange voices including tails. */
void am_synth_instance_arrange_gate(unsigned,int(*audible)(void*,uint64_t),void*);
int am_synth_instance_preview_on(unsigned,unsigned,unsigned,struct am_synth_handle*);
int am_synth_instance_preview_reset(unsigned);
int am_synth_instance_owned_off(unsigned,struct am_synth_handle);
int am_synth_instance_owned_reset(unsigned);
int am_synth_instance_clear(unsigned);
int am_synth_project_clear(void);
#endif
#ifdef __cplusplus
}
#endif
#endif

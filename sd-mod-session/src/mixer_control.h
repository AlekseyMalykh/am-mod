#ifndef AM_MIXER_CONTROL_H
#define AM_MIXER_CONTROL_H
#include "mixer_view.h"
#ifdef __cplusplus
extern "C" {
#endif
enum mixer_action {MIXER_B1,MIXER_B2,MIXER_B3,MIXER_PAD_FX,MIXER_KNOB,
    MIXER_SELECT,MIXER_NATIVE_MODE,MIXER_SHIFT,MIXER_BANK,MIXER_BANK_NEXT,MIXER_BANK_PREVIOUS,MIXER_ERASE,MIXER_MUTE,MIXER_LEVELS,MIXER_LOOP,MIXER_RECORD,MIXER_CHORDS,MIXER_STOP,MIXER_SAMPLE_RECORD};
struct mixer_control;
/* Transient state belongs exclusively to the UI owner. Input producers must
 * enqueue numeric events/tickets; they must never call this API concurrently.
 * Confirmed model and live audio lifetime are owned separately by session. */
struct mixer_control_ops {
    void*user;
    /* Complete desired snapshot. Nonzero means queued; revision must increase.
     * Submit runs only on control owner, never audio or input producer. */
    int(*submit)(void*,const struct mixer_project*,uint64_t expected,uint64_t*revision);
};
/* Optional: the Sample-mode master compressor, shown as a pinned row on Master FX.
 * All calls run on the UI owner. state() returns 1 once the stock compressor is bound. */
struct mixer_comp_ops {
    int(*state)(struct mixer_sample_comp*);
    void(*knob)(unsigned shifted,unsigned knob,unsigned value);
    void(*reset)(unsigned shifted,unsigned knob);
    void(*bypass)(void);
    void(*type)(void);
    void(*warm)(void);
};
void mixer_control_set_comp_ops(const struct mixer_comp_ops*);
/* Track-name editor opens in Pads (1) or Encoder (0) mode. */
void mixer_control_set_name_pads_default(unsigned pads);
int mixer_control_synth_source(const struct mixer_control*);
int mixer_control_synth_state(const struct mixer_control*,unsigned*keys,unsigned*pick); /* 1 while the Synth page is open */
struct mixer_control*mixer_control_create(const struct mixer_control_ops*,double rate);
void mixer_control_destroy(struct mixer_control*);
/* Confirmed snapshot from the project/audio owner. Load/New/source epoch change
 * invalidates input ticket and pickup; stale acknowledgements are ignored. */
int mixer_control_confirm(struct mixer_control*,const struct mixer_project*,uint64_t revision,uint64_t source_epoch);
/* UI owner: failed preparation never replaces the confirmed mix or closes UI.
 * Only a matching submitted revision may discard its unconfirmed desired copy.
 * reason is borrowed and must outlive the controller's displayed message. */
int mixer_control_reject(struct mixer_control*,uint64_t revision,const char *reason);
int mixer_control_open(struct mixer_control*,int audio_ready,int modal_blocked);
void mixer_control_close(struct mixer_control*);
int mixer_control_active(const struct mixer_control*);
uint64_t mixer_control_ticket(const struct mixer_control*);
/* 1 consumed,0 forward native. Late ups for owned downs are consumed even
 * after close/ticket change. Native mode closes before returning0. Shift is
 * observed but always forwarded as the native modifier. */
int mixer_control_button(struct mixer_control*,enum mixer_action,int down,uint64_t ticket);
int mixer_control_pad(struct mixer_control*,unsigned pad,int down,uint64_t ticket);
int mixer_control_pad_velocity(struct mixer_control*,unsigned pad,int down,unsigned velocity,uint64_t ticket);
int mixer_control_focus_sound_fx(struct mixer_control*,unsigned sound);
int mixer_control_focus_synth_fx(struct mixer_control*,uint64_t instrument);
int mixer_control_quick_open(struct mixer_control*,int exit_on_close);
/* In-place drawer: retains the underlying Synth keyboard and recording owner. */
int mixer_control_quick_overlay_open(struct mixer_control*,int ready);
int mixer_control_show_input(struct mixer_control*,unsigned tab); /* 1 FX, 2 ROUTE */
int mixer_control_synth_input(void); /* 1 while Synth is the Input track's source */
const char*mixer_input_row_apply(unsigned row,int delta,int mode,unsigned value); /* ROUTE row ids as mixer_view; returns a hint or NULL */
/* Native settings: 0 Pickup, 1 Scaled, 2 Jump. */
void mixer_control_takeover(struct mixer_control*,unsigned parameter,unsigned fx,unsigned fader);
int mixer_control_cc(struct mixer_control*,unsigned cc,unsigned value,uint64_t ticket);
/* Pad Bank held + Fader/K1/K3: default Level/Pan/Colour for the selection. */
int mixer_control_reset(struct mixer_control*,unsigned cc,int shift,uint64_t ticket);
int mixer_control_automation_reset(struct mixer_control*,unsigned lane,const struct am_auto_plugin_target*);
/* B1 on the Mixer page closed it; the owner then opens native Sample (once). */
int mixer_control_exit_requested(struct mixer_control*);
/* Track FX editor behind KNOB FX. */
void mixer_control_set_fx_editing(struct mixer_control*,int on);
void mixer_control_tick(struct mixer_control*);
/* Automatic runtime's project owner enables permanent slot migration. */
void mixer_control_project_slots_enable(struct mixer_control*);
int mixer_control_plugin_editor(const struct mixer_control*);
/* Native owner supplies actual occupied sounds, not table assignments. */
void mixer_control_presence(struct mixer_control*,uint64_t low,uint64_t high,unsigned bank);
int mixer_control_led(const struct mixer_control*,unsigned pad,uint32_t*rgb);
/* Assign/Inspect pad cursor: -1 not shown, 0 empty, 1 other sound, 2 on selected Track. */
int mixer_control_cursor(const struct mixer_control*,unsigned pad);
/* Desired Output of an absolute sound 0..127: 0 Master, 1..8 Track A-H.
 * set_output queues a normal confirmed edit (UI owner only, Mixer open or not). */
int mixer_control_output(const struct mixer_control*,unsigned sound);
int mixer_control_set_output(struct mixer_control*,unsigned sound,unsigned output);
int mixer_control_synth_midi_snapshot(const struct mixer_control*,
                                      struct mixer_synth_shortcut[MIXER_SYNTH_SHORTCUTS],
                                      uint8_t channel[MIXER_SYNTH_SHORTCUTS]);
int mixer_control_source_snapshot(const struct mixer_control*,struct mixer_project*,int*pending);
/* UI owner: copy the played plugin into a newly recorded Arrange instrument. */
int mixer_control_instrument_snapshot(struct mixer_control*,unsigned slot,uint64_t*);
int mixer_control_instrument_bind(struct mixer_control*,uint64_t id,uint64_t state);
int mixer_control_source_set(struct mixer_control*,unsigned source,unsigned field,float value);
void mixer_control_fx_monitor(struct mixer_control*,const struct mixer_fx_monitor*,uint64_t now_ms);
void mixer_control_meter(struct mixer_control*,const struct mixer_meter_snapshot*,uint64_t now_ms);
void mixer_control_view(struct mixer_control*,uint64_t now_ms,struct mixer_view_state*);
const char*mixer_control_message(const struct mixer_control*);
uint64_t mixer_control_name_light(const struct mixer_control*,unsigned pad);
float mixer_fader_db(unsigned value);
#ifdef __cplusplus
}
#endif
#endif

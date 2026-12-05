#ifndef MPC_MUSIC_UI_H
#define MPC_MUSIC_UI_H
int music_ui_exit_saving(void);
int music_ui_take_stop(void); /* USB Drive confirmation: native Stop before save */
#include <stdint.h>
void music_ui_init(uintptr_t base);
void music_ui_requested(unsigned code,unsigned down);
int music_ui_sequence_visible(void);
void music_ui_sequence_repaint(void); /* Redraw the Sequence window (resample dialog overlay). */
int music_ui_knob_fx_active(void); /* UI-published actual overlay visibility, not Shift LED cues. */
int music_ui_chords_available(void);
/* Last native Note Repeat rate seen, as a Chords rate index, or -1. */
int music_ui_repeat_rate(void);
/* Selected native division at 960 PPQ, including Shift 1/32T. */
unsigned music_ui_repeat_ticks(void);
/* Arrange picker: native divisions 1/8,1/8T,1/16,1/16T,1/32,1/32T. */
int music_ui_repeat_select(unsigned division);
int music_ui_shift_active(void);
int music_ui_repeat_active(void);
int music_ui_repeat_held(void);
int music_ui_filter_spectrum_visible(void *sample);
int music_ui_waveform_tint(uint32_t *rgb);
/* UI thread only; actual event containers, including automation/muted events. */
unsigned music_ui_sequence_presence(unsigned bank);
int music_ui_sequence_selected(void);
void music_ui_transport_tick(void); /* UI: invalidate only the shared transport strip. */
int music_ui_install(void (*sample_paint)(void*,void*),void (*project_paint)(void*,void*),void (*tab_paint)(void*,void*));
void music_ui_tab(void *button,void *graphics);
void music_ui_sample(void *root,void *graphics);
void music_ui_project(void *root,void *graphics);
void music_ui_destroyed(void *root);
void music_ui_request_project(void *root);
int music_ui_tick(void);
void music_ui_filter_spectrum_paint(void *view,void *graphics);
int music_ui_active(void);
int music_ui_pad_settings_visible(void);
int music_ui_owns(unsigned cc);
int music_ui_button_owns(unsigned code);
int music_ui_control(void *event);
/* FIFO consumer: Shift as captured when this controller event arrived. */
int music_ui_control_at(void *event,unsigned event_shift);
int music_ui_reset_knob(unsigned column,unsigned shifted);
int music_ui_button(void *event);
uint64_t music_ui_palette_ticket(void);
int music_ui_palette_light(unsigned pad,uint64_t *out);
int music_ui_transfer_light(unsigned pad,uint64_t *out);
void music_ui_palette_pad(unsigned pad,int down,int shift,uint64_t when,uint64_t ticket);
#endif

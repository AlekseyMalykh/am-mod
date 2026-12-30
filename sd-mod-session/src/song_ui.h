#ifndef MPC_SONG_UI_H
#define MPC_SONG_UI_H
#include <stdint.h>
/* Song Mode additions over the stock SongScreen (pinned 1.3.0.12):
 * K1 repeats of the selected step, Shift+B3 replace its sequence with the
 * pad-selected one, Shift+B2 duplicate it, Shift+-/+ move it.
 * Every edit goes through the stock undoable Song step commands. */
void song_ui_init(uintptr_t base);
int song_ui_install(void);      /* SongScreen vtable slots; constructor time only */
void song_ui_memory_stop(void); /* UI: stop retained Arrange and finish capture normally. */
void song_ui_tick(void);        /* UI Timer */
void song_ui_freeze_paint(void*graphics); /* Global display overlay, UI owner. */
void song_ui_prepare_editor(void); /* UI: restore editor selection without changing Song playback. */
int song_ui_performance_history(int direction); /* Retained Arrange recorder, no screen change. */
int song_ui_arrange_playback(void); /* UI: retained Arrange owns the native Song playback. */
int song_ui_arrange_position(int *bar,int *beat); /* UI: zero-based song position, including seek/loop range. */
int song_ui_arrange_progress(int64_t *position,int64_t *duration);
int song_ui_arrange_retained(void); /* Producer: existing Arrange may be reattached while playing. */
int song_ui_active(void);       /* SongScreen visible */
int song_ui_quick_available(void); /* UI: plain Arrange timeline, no child editor/modal. */
void song_ui_repaint(void); /* UI: redraw retained visible Song/Arrange. */
int song_ui_pads_active(void);   /* Sequence pads: Song/Export, except the Pattern editor */
int song_ui_selected_sequence(void); /* pad-selected sequence on the Song page, -1 unknown */
/* Producer side (input thread). A claimed button down is remembered so its
 * up is claimed too, even if Shift was released first. */
int song_ui_owns(unsigned kind,unsigned code,int shift,int down);
/* Consumer side (UI thread): 1 = handled. */
int song_ui_control(void *event);
int song_ui_control_at(void *event,int shift);
/* Capture with producer ownership. Stale queued gestures are consumed after
 * a mode change, never replayed as native knob/button actions. */
uint64_t song_ui_ticket(void);
int song_ui_control_ticket(void *event,int shift,uint64_t ticket);
int song_ui_button_ticket(void *event,int shift,uint64_t ticket);
#ifdef MPC_PATTERN_TOOLS_TRIAL
struct step_event;
int song_ui_arrange_service_active(void); /* atomic playback ownership snapshot */
unsigned song_ui_arrange_midi_status(unsigned*notes);
int song_ui_arrange_recording(void); /* Audio-safe recording state for native metronome gating. */
int song_ui_arrange_pads_monitoring(void);
/* Physical input: plain Arrange pad hits, never Chop/16 Levels keys. */
void song_ui_arrange_pad_hit(unsigned absolute_pad);
void song_ui_arrange_layout_requested(void); /* Physical receiver: request only, UI owns the view. */
int song_ui_arrange_repeat_enabled(void); /* Numeric UI-published Recorder context. */
int64_t song_ui_arrange_repeat_clock(void);
int song_ui_arrange_midi_input_tick(unsigned,const struct step_event*,int64_t);
int song_ui_arrange_midi_input_at(unsigned,const struct step_event*,uint64_t);
int song_ui_arrange_midi_input(unsigned key,const struct step_event*on);
int song_ui_pattern_pads(void);
int song_ui_request_arrange_return(void); /* Producer: claim Shift+Pad12 only for a retained Arrange. */
void song_ui_toast(const char*); /* UI owner: short message on the Song screen */
int song_ui_name_light(unsigned pad,uint64_t*light); /* RGB thread: Arrange rename pad colours */
int song_ui_arrange_lane(void); /* numeric producer snapshot, no GUI access */
void song_ui_pattern_pad_velocity(unsigned pad,int shift,unsigned velocity,uint64_t ticket);
void song_ui_pattern_pad_release(unsigned pad,uint64_t ticket);
void song_ui_pattern_pad(unsigned pad,int shift,uint64_t ticket); /* UI owner */
#endif
int song_ui_button(void *event,int shift);
/* Native button sink for gestures that replay stock presses (Song Export Shift+B2 Stems). */
void song_ui_set_forward(void(*forward)(void*));
/* Hardware Shift edge, delivered by the native button hook. No JUCE access
 * on the producer thread: the Song UI timer handles repainting. */
void song_ui_shift_event(int down);
/* Notify after the actual native Shift-UP has been processed, never before.
 * B2 replay is deferred to the subsequent UI tick. */
void song_ui_stems_shift_up_forwarded(void);
/* Native Song Export filename editor handoff, not the parent Export screen. */
int song_ui_stems_name_pending(void);
void *song_ui_stems_name_editor(void);
int song_ui_stems_name_active(void);
/* Stock-style footer on the full Song Export page while its name modal is open. */
int song_ui_stems_modal_visible(void);
void song_ui_stems_input_mode(int pads);
void song_ui_stems_name_opened(void);
/* Attach a guarded native modal paintOverChildren footer from TextEditor::paint. */
void song_ui_stems_name_modal_attach(void *editor);
void song_ui_stems_name_button(unsigned code,int down);
void song_ui_stems_name_closed(void);
#endif

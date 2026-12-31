#ifndef MPC_WORKFLOW_UI_H
#define MPC_WORKFLOW_UI_H
#include <stdint.h>
void workflow_tail_tick(int available);
void workflow_tail_preview(unsigned pad,int chop);
void workflow_init(uintptr_t base);
void workflow_registry_bind(void *services);
void workflow_files_constructed(void *files);
void *workflow_project_services(void);
int workflow_jobs_busy(void); /* UI thread; protects an in-flight copy/mono job. */
void workflow_master_volume_bind(void *parameter,void *control);
float workflow_main_output_gain(void);
int workflow_preview_prepare(void *browsing,int mode);
/* Native SampleFileAudition worker payload, before its own private-program
 * play routine. Returns0 to cancel a queued stale play; caller releases
 * the native lifetime reference instead of entering that worker. */
int workflow_preview_worker(void *payload);
void workflow_preview_played(void *payload);
int workflow_install(void (*files)(void*,void*),void (*copy)(void*,void*));
void workflow_files_paint(void*,void*);
void workflow_copy_paint(void*,void*);
void workflow_sample_paint(void*,void*);
int workflow_mono_open(void *sample_root);
void workflow_destroyed(void*);
void workflow_copy_context(void*,void*);
void workflow_copy_context_dead(void*);
int workflow_event_preview(void *program,const void *event,unsigned key,unsigned mode);
void workflow_event_preview_stop(int cancel_pending);
unsigned workflow_event_preview_pending(void);
int workflow_piano_input(void *program,const void *event,unsigned key);
void workflow_piano_input_stop(void);
int workflow_arrange_reconcile(void*program,const void*events,unsigned count);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
int workflow_synth_record_toggle(void); /* legacy explicit arm; stable automatic empty carrier */
int workflow_synth_record_target(unsigned *pad); /* UI: actual carrier for visible MIDI location. */
int workflow_synth_record_ensure(void); /* MIDI mode: validate binding before native Seq Rec. */
int workflow_pads_mapping(char *key,unsigned capacity,int notes[128]); /* Read-only current Program map, UI owner. */
int workflow_pads_record_prepare(char *key,unsigned capacity,int notes[128]);
int workflow_pads_record_valid(void);
int workflow_pads_record_queue(unsigned key,unsigned pad,unsigned velocity,int down);
int workflow_pads_record_tuned_queue(unsigned key,unsigned pad,unsigned velocity,unsigned pitch,int down);
int workflow_pads_record_chopped_queue(unsigned key,unsigned pad,unsigned velocity,unsigned slice,int down);
int workflow_synth_pad_queue(unsigned key,unsigned pitch,unsigned velocity,int down);
int workflow_synth_audio_pad_queue(unsigned key,unsigned pitch,unsigned velocity,int down);
void workflow_synth_pad_queue_cancel(void); /* producer-safe Stop/context invalidation */
int workflow_synth_record_error(void); /* atomic status; no native access on producer. */
uint64_t workflow_synth_record_fault_serial(void); /* sticky evidence of dropped input; UI observer */
int workflow_synth_pad(unsigned key,unsigned pitch,unsigned velocity,int down);
void workflow_synth_chords_pad(unsigned,unsigned,unsigned,uint64_t);
int workflow_synth_input_midi(void); /* Same context policy for keys, Chords and arp. */
void workflow_synth_chords_cancel(void);
void workflow_synth_chords_tick(void);
int workflow_synth_chords_error(void);
int workflow_synth_chords_arp_notes(int*,unsigned,float*);
int workflow_synth_chords_arp_emit(int,int,float);
void workflow_synth_chords_arp_gate(int,int);
unsigned workflow_synth_live_slot(void); /* UI: last accepted live Synth voice owner, not a row ID. */
int workflow_synth_preview_target(uint64_t instrument,uint64_t epoch); /* UI-only editor audition, never redirects an armed recorder. */
void workflow_synth_record_stop(void);
void workflow_synth_record_tick(void);
int workflow_synth_seq_select(uint64_t instrument); /* UI: 0 Synth Input; freezes while recording. */
int workflow_synth_seq_target(unsigned *pad,uint64_t *instrument);
int workflow_synth_seq_recording(void); /* UI mode setter: prepared/recording Synth Seq take */
#endif
int workflow_tick(void);
#ifdef MPC_PAD_MIDI_RECORDING_TRIAL
void workflow_synth_record_disarm(void); /* UI owner: leave the instrument input context. */
#endif
int workflow_startup_loading(void); /* UI-only; false while a native modal is active. */
int workflow_active(void);
/* Atomic ownership:0 off,1 sample browser,2 native Copy Pad. RGB must not inspect Components. */
int workflow_native_pad_colours(void);
void workflow_want_occupancy(void); /* Compute occupancy of the browser bank on the next tick. */
int workflow_native_occupied(void); /* atomic16-bit mask, -1 unavailable */
int workflow_native_selected(void); /* UI-published absolute browser destination, -1 unavailable */
int workflow_replacement_active(void); /* numeric producer-safe replacement state */
/* UI thread: actual browser/Copy/Batch/Mono ownership, excluding the
 * ordinary Sample host observed for the optional Chop actions. */
int workflow_blocks_sample_controls(void);
int workflow_owns(unsigned kind,unsigned code);
uint64_t workflow_ticket(void);
int workflow_control(void*,uint64_t);
int workflow_button(void*,uint64_t);
void workflow_pad(unsigned,int,uint64_t,uint64_t);
int workflow_light(unsigned,uint64_t*);
/* Files screen B2 storage tab: "Internal"/"External" for the open folder
 * (NULL if unknown). The header painter marks that it drew the tab. */
const char*workflow_storage_tab(void*files_root);
int workflow_copy_mode_id(void);
int workflow_reset_knob(unsigned column,unsigned shift);
int workflow_browser_shown(void);
unsigned workflow_native_muted(void); /* muted loaded pads of the shown bank (browser/Copy) */
void workflow_storage_tab_painted(void);
uint64_t workflow_palette_generation(void);
void workflow_fault(void);
#endif

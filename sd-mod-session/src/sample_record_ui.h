#ifndef AM_SAMPLE_RECORD_UI_H
#define AM_SAMPLE_RECORD_UI_H
#include "resample_view.h"
#include "sample_record.h"
#ifdef __cplusplus
extern "C" {
#endif
void sample_record_ui_tick(int visible);
unsigned sample_record_ui_record_tap(void);
int sample_record_ui_record_tap_set(unsigned);
int sample_record_ui_sample_open(void); /* Native Sample/Seq entry; a running Arrange take retains ownership. */
int sample_record_ui_input_source(unsigned synth); /* UI: exclusive Sample input choice; 0 physical, 1 Synth Audio. */
int sample_record_ui_keys_mode(void);
void sample_record_ui_arrange_visible(int visible); /* UI owner: hidden Arrange keeps capture, releases controls. */
void sample_record_ui_arrange(int enabled,unsigned first_track,unsigned track_count);
int sample_record_ui_arranging(void);
unsigned sample_record_ui_pad_layout_mode(void); /* numeric publication, RGB/button consumers */
void sample_record_ui_performance_refresh(void); /* UI owner: refresh only Pads lights */
unsigned sample_record_ui_loop_once(void); /* Loop record: 0 Cycle, 1 One pass. */
int sample_record_ui_minimized(void);
int sample_record_ui_armed(void);
void sample_record_ui_arm(int);
int sample_record_ui_exit_requested(void);
int sample_record_ui_start_take(void);
void sample_record_ui_arrange_synth(unsigned shortcut,uint64_t instrument);
unsigned sample_record_ui_synth_audio_slot(void); /* UI owner: preview destination for the selected or armed Synth. */
int sample_record_ui_mixer_record(int stop_only); /* UI: Synth Audio -> first free pad + current Seq. */
int sample_record_ui_mixer_capturing(void);
const char*sample_record_ui_notice(void);
void sample_record_ui_arrange_avoid(uint32_t busy,unsigned existing);
void sample_record_ui_minimize(int);
/* UI owner: value snapshot; the recorder lifetime continues while minimized. */
struct sample_record_arrange_preview {unsigned count,state;int64_t start,end;uint64_t frames;struct {unsigned track,sources;float peak[2];}group[3];};
void sample_record_ui_preview(struct sample_record_arrange_preview*);
void sample_record_ui_arrange_track_count(unsigned);
void sample_record_ui_arrange_committed(const unsigned tracks[3],unsigned count);
int sample_record_ui_active(void);
int sample_record_ui_pad_owns(void);
int sample_record_ui_reserved(uint64_t mask[2]); /* UI-only: planned/active WAV destinations */
unsigned sample_record_ui_to_seq(void);
unsigned sample_record_ui_synth_enabled(void);
int sample_record_ui_midi_requested(void);
int sample_record_ui_pads_requested(void);
int sample_record_ui_pads_source(void); /* Selected source, independent of its row's enabled state. */
int sample_record_ui_pad_keys_mode(void);
unsigned sample_record_ui_midi_mode(void); /* 0 new, 1 overdub, 2 replace, 3 loop overdub */
void sample_record_ui_midi_overdub(void); /* UI: Record in the open MIDI block. */
int sample_record_ui_midi_only(void);
int sample_record_ui_audio_requested(void);
int sample_record_ui_joint_routes(void);
int sample_record_ui_start_joint(void);
unsigned sample_record_ui_midi_lane(void);
void sample_record_ui_midi_destination(unsigned lane);
/* UI owner, idle Arrange only. source: 0 Pads, 1 Synth, 2 no MIDI;
 * lane 32 disables that destination. Physical input selection/tap stay intact. */
int sample_record_ui_track_setup(unsigned source,unsigned midi_lane,unsigned audio_lane);
/* Explicit per-source destinations: Synth Audio, Rear L/ST, Rear R.
 * Returns 1 ready, 0 waiting for mixer split acknowledgement, -1 refused. */
int sample_record_ui_track_routes(unsigned source,unsigned midi_lane,const unsigned audio_lanes[3],int input_source);
void sample_record_ui_performance_show(void); /* Reveal layout knobs; keep capture/minimize state. */
int64_t sample_record_ui_midi_grid(void); /* UI owner: Off = 0; captured at take start. */
void sample_record_ui_paint(const struct resample_painter*);
int sample_record_ui_owns(unsigned kind,unsigned code);
int sample_record_ui_button(unsigned code,int down);
int sample_record_ui_button_at(unsigned code,int down,unsigned shift);
int sample_record_ui_control(unsigned cc,unsigned value,unsigned shift);
int sample_record_ui_reset(unsigned column,unsigned shift);
void sample_record_ui_pad(unsigned pad,int down);
int sample_record_ui_light(unsigned pad,uint64_t*);
#ifdef __cplusplus
}
#endif
#endif

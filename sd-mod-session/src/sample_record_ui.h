#ifndef AM_SAMPLE_RECORD_UI_H
#define AM_SAMPLE_RECORD_UI_H
#include "resample_view.h"
#include "sample_record.h"
#ifdef __cplusplus
extern "C" {
#endif
void sample_record_ui_tick(int visible);
void sample_record_ui_arrange_visible(int visible); /* UI owner: hidden Arrange keeps capture, releases controls. */
void sample_record_ui_arrange(int enabled,unsigned first_track,unsigned track_count);
int sample_record_ui_arranging(void);
int sample_record_ui_minimized(void);
int sample_record_ui_armed(void);
void sample_record_ui_arm(int);
int sample_record_ui_exit_requested(void);
int sample_record_ui_start_take(void);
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
unsigned sample_record_ui_to_seq(void);
unsigned sample_record_ui_synth_enabled(void);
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

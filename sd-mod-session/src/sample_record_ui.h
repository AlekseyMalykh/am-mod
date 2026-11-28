#ifndef AM_SAMPLE_RECORD_UI_H
#define AM_SAMPLE_RECORD_UI_H
#include "resample_view.h"
#include "sample_record.h"
#ifdef __cplusplus
extern "C" {
#endif
void sample_record_ui_tick(int visible);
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

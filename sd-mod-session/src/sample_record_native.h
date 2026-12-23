#ifndef AM_SAMPLE_RECORD_NATIVE_H
#define AM_SAMPLE_RECORD_NATIVE_H
#include "sample_record.h"
#include "mixer_model.h"
#ifdef __cplusplus
extern "C" {
#endif
int sample_record_native_start_independent(const struct sample_record_config*,unsigned overwrite);
unsigned sample_record_native_group_count(void);
unsigned sample_record_native_group_pad(unsigned);
unsigned sample_record_native_group_rows(unsigned);
unsigned sample_record_native_group_state(unsigned);
int sample_record_native_stop_group(unsigned);
int sample_record_native_resume_group(unsigned,unsigned pad,float threshold);
unsigned sample_record_native_state(void);
uint64_t sample_record_native_frames(void);
int sample_record_native_start(const struct sample_record_config*,unsigned overwrite);
struct sample_record_take_info {unsigned count,pads[3],sources[3],tap,rate;uint64_t frames;int64_t start,end;char assets[3][128];unsigned loop_pass;};
/* UI owner, immediately after consuming a successful result, before next start. */
int sample_record_native_take_info(struct sample_record_take_info*);
void sample_record_native_cancel(void);
int sample_record_native_result(unsigned pads[3],unsigned*count,int64_t*tick,uintptr_t*sequence,unsigned*to_seq);
/* UI owner; use the same confirmed mixer publication/history path as Mixer. */
int sample_record_mix_snapshot(struct mixer_project*,int*pending);
uint64_t sample_record_mix_generation(void);
int sample_record_mix_set(unsigned source,unsigned field,float value); /* 0 Level dB, 1 Pan, 2 Output, 3 Split */
#ifdef __cplusplus
}
#endif
#endif

#ifndef AM_SAMPLE_RECORD_H
#define AM_SAMPLE_RECORD_H
#include <stdint.h>
#include "arrange_capture_clock.h"
#ifdef __cplusplus
extern "C" {
#endif
#define SAMPLE_RECORD_ROWS 3u
#define SAMPLE_RECORD_LOOP_PASSES 16u
enum {SAMPLE_RECORD_DRY,SAMPLE_RECORD_SOURCE_FX,SAMPLE_RECORD_TRACK_FX};
enum {SAMPLE_RECORD_IDLE,SAMPLE_RECORD_PREPARING,SAMPLE_RECORD_WAITING,SAMPLE_RECORD_RUNNING,SAMPLE_RECORD_FINISHING,SAMPLE_RECORD_READY,SAMPLE_RECORD_ERROR};
struct sample_record_row {unsigned enabled,source,output,pad;};
struct sample_record_config {
 struct sample_record_row row[SAMPLE_RECORD_ROWS];
 unsigned tap,rate,to_seq;
 float threshold;
 uint64_t limit;
 uintptr_t sequence;
 unsigned to_arrange;
 unsigned arrange_punch; /* Use the running song clock, not the input recorder PPQ. */
 unsigned arrange_count_in_ticks,arrange_count_in_unit;
 unsigned loop_count,loop_wait_wrap;
 int64_t loop_ticks;double loop_bpm;
 unsigned loop_pads[SAMPLE_RECORD_LOOP_PASSES][3];
 uint64_t synth_id,synth_epoch; /* Optional isolated instrument on the Synth source row. */
};
struct sample_record_segment {unsigned pass,count,pads[3];uint64_t frames;int64_t ticks;char paths[3][1100];};
/* UI/worker owner: immutable, closed and durable full-loop WAVs. */
int sample_record_loop_take(struct sample_record_segment*);
void sample_record_loop_ack(void);
unsigned sample_record_loop_pass(void);
/* Pure grouping: one stereo file per unique pad. Duplicate source rows are
 * invalid; shared destinations are valid. Inactive Stereo/Split siblings
 * must not be armed together. Return 0 for invalid/empty configurations. */
/* Control owner only: select legacy context 0 or independent Sample group 1..3; returns prior. */
unsigned sample_record_context(unsigned);
unsigned sample_record_groups(const struct sample_record_config*,unsigned pads[3]);
/* Control/worker owner only. Paths remain owned by this take until release.
 * keep=1 retains files (assigned samples or explicit recovery); keep=0
 * removes only this take's own files and private temporary directory. */
int sample_record_begin(const char*,const struct sample_record_config*);
void sample_record_stop(void);
void sample_record_cancel(void);
unsigned sample_record_state(void);
uint64_t sample_record_frames(void);
int64_t sample_record_start_tick(void);
int64_t sample_record_end_tick(void);
void sample_record_peaks(unsigned group,float peaks[2]);
const char*sample_record_error(void);
const char*sample_record_file(unsigned);
void sample_record_release(int keep);
/* One live render owner; no allocation, file I/O, waits, or native model
 * access. Offline renders must never enter this scope. Sources are tapped
 * after their own gain/pan but before Monitor/Mute/Solo; Track FX includes
 * the complete destination track. Shared track buses are added once/pad. */
int sample_record_audio_begin(unsigned frames,unsigned rate);
void sample_record_audio_bind(const void*destination);
int sample_record_audio_matches(const void*destination);
void sample_record_audio_source(unsigned source,unsigned tap,const float*l,const float*r,float gain_l,float gain_r);
void sample_record_audio_track(unsigned output,const float*l,const float*r);
unsigned sample_record_audio_synth_taps(uint64_t epoch,uint64_t id);
void sample_record_audio_synth(uint64_t epoch,uint64_t id,unsigned tap,const float*l,const float*r);
void sample_record_audio_timing(double bpm,double ppq);
/* Independent Arrange owns this block even while preparing/counting in.
 * An empty span must not fall through to a stopped native clock. */
void sample_record_audio_timeline(const struct am_arrange_capture_span*);
void sample_record_audio_commit(int good,int playing,int64_t tick);
#ifdef __cplusplus
}
#endif
#endif

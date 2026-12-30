#ifndef AM_SOURCE_CHANNEL_H
#define AM_SOURCE_CHANNEL_H
#ifdef __cplusplus
extern "C" {
#endif
enum {SOURCE_SYNTH,SOURCE_REAR_STEREO,SOURCE_REAR_L,SOURCE_REAR_R,SOURCE_CHANNELS};
enum {SOURCE_LEVEL,SOURCE_PAN,SOURCE_MUTE,SOURCE_MONITOR};
static inline unsigned source_channel_page(unsigned page,int split){return page==1?SOURCE_SYNTH:split?(page==3?SOURCE_REAR_R:SOURCE_REAR_L):SOURCE_REAR_STEREO;}
/* Session trial. UI publishes bounded numeric settings; render owns all DSP.
 * Level: 0..720 = -60..+12 dB (tenths). Pan/balance: 0..200 = L..R. */
unsigned source_channel_get(unsigned channel,unsigned field);
int source_channel_set(unsigned channel,unsigned field,unsigned value);
void source_channel_reset(void); /* control owner; DSP ramps to the defaults */
void source_channel_process(unsigned channel,const float*l,const float*r,
    float*out_l,float*out_r,unsigned frames,unsigned rate);
void source_channel_peaks(unsigned channel,float peaks[2]);
/* Scoped same-render-thread handoff, valid only around the native input render.
 * A matching live Mixer master consumes it once, BEFORE Master FX/fader. */
int source_monitor_begin(unsigned frames);
void source_monitor_accumulate(unsigned channel,const float*l,const float*r,unsigned frames,unsigned rate);
int source_monitor_mix(float*l,float*r,unsigned frames,int silent);
int source_monitor_end(void);
void source_monitor_diagnostics(unsigned out[3]); /* submitted, consumed, missed */
/* Stage 2: immutable raw source views for the current input/engine scope. */
int source_monitor_input(unsigned channel,unsigned frames,const float**left,const float**right);
int source_monitor_complete(unsigned frames);
void source_monitor_external_monitor(int audible);
int source_monitor_external_audible(void);
#ifdef __cplusplus
}
#endif
#endif

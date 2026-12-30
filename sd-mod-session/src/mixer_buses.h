#ifndef AM_MIXER_BUSES_H
#define AM_MIXER_BUSES_H
#include "mixer_model.h"
#include "mixer_meters.h"
#ifdef __cplusplus
extern "C" {
#endif
enum mixer_bus_result { MIXER_BUS_OK, MIXER_BUS_INVALID, MIXER_BUS_RESOURCE,
    MIXER_BUS_FX_ERROR, MIXER_BUS_UNSUPPORTED, MIXER_BUS_STATE, MIXER_BUS_AUDIO_ERROR };
struct mixer_buses;
struct am_auto_mix;
void mixer_buses_automation(struct mixer_buses*, const struct am_auto_mix*);
void mixer_buses_enable_fx_automation(struct mixer_buses*,int master);
struct mixer_bus_update;
#define MIXER_FX_MONITOR_FRAMES 4096u
struct mixer_fx_monitor {
    unsigned channel,slot;
    uint64_t synth_id,synth_epoch;
    unsigned stereo; /* mono trace retained; left = 2*mono-right for spectrum */
    float input_peak,output_peak,key_peak,gain_reduction_db;
    float input_pcm[MIXER_FX_MONITOR_FRAMES];
    float pcm[MIXER_FX_MONITOR_FRAMES];
    float input_right[MIXER_FX_MONITOR_FRAMES],output_right[MIXER_FX_MONITOR_FRAMES];
    uint32_t processor_id;
    float band_reduction_db[3]; /* actual DSP reduction, never UI simulation */
};
/* Audio owner only. The final Master graph may borrow the Track graph's
 * pre-FX detector levels for this block. */
void mixer_buses_key_source(struct mixer_buses*,const struct mixer_buses*);
/* Audio owner, during begin/accumulate: previous completed block's pre-FX
 * A-H keys. One block of latency breaks Synth/Track dependency cycles.
 * Returns no keys after faults, on first block, or a changed frame count. */
int mixer_buses_previous_keys(const struct mixer_buses*,unsigned frames,const float*keys[FX_SIDECHAIN_KEYS]);
void mixer_buses_monitor(struct mixer_buses*,unsigned channel,unsigned slot);
int mixer_buses_take_monitor(struct mixer_buses*,struct mixer_fx_monitor*);
struct mixer_pcm_view {const float *channel[2];unsigned frames;};
/* Prepare immutable routing/mix/FX snapshot off RT. part_id chooses an
 * optional Scene. No native source, project, sequencer or UI is changed.
 * Track sends feed the destination before its FX. Independent FX
 * instances belong to this graph; chain bypass leaves native config intact. */
struct mixer_buses *mixer_buses_prepare(const struct mixer_project*,uint64_t part_id,
    double rate,unsigned max_frames,const struct fx_backend*,enum mixer_bus_result*error);
/* Stop/join audio and readers before destroy. Backend destructors run here. */
void mixer_buses_destroy(struct mixer_buses*);
/* Single audio owner: begin -> any number of accumulate -> finish. Input
 * is post-individual-Pad-processing PCM; mono duplicates to L/R. Sources may
 * overlap, including several voices of one Pad. Inputs are never mutated.
 * Adapter must suppress the old summing path for exactly those sources. */
enum mixer_bus_result mixer_buses_begin(struct mixer_buses*,unsigned frames);
/* Audio owner, after native pad capture and BEFORE adding external sources.
 * Solo masks are destinations (bit0..7 A-H, bit8 Master Direct). The Synth
 * bank supplies its before/after masks and transition phase for this block. */
int mixer_buses_synth_solo(struct mixer_buses*,unsigned current,unsigned previous,unsigned position,unsigned total);
float mixer_buses_synth_gate(const struct mixer_buses*,unsigned solo,unsigned destination,unsigned frame,unsigned previous);
float mixer_buses_source_gate(const struct mixer_buses*,unsigned source,unsigned destination,unsigned frame);
enum mixer_bus_result mixer_buses_accumulate(struct mixer_buses*,unsigned pad,
    const float *left,const float *right,unsigned channels,unsigned clear);
enum mixer_bus_result mixer_buses_finish(struct mixer_buses*,struct mixer_meters*,uint64_t epoch);
/* Audio owner: add an already routed source before destination Track FX.
 * destination 0=Master Direct, 1..8=A..H; source owns route crossfading. */
enum mixer_bus_result mixer_buses_accumulate_destination(struct mixer_buses*,unsigned destination,const float*left,const float*right);
/* Read on the same owner before next begin/destroy. Index 0..7 Track,
 * 8 Master Direct (post Solo), 9 final Master. No unfinished/error output. */
int mixer_buses_view(const struct mixer_buses*,unsigned bus,struct mixer_pcm_view*);
uint32_t mixer_buses_return_peaks(const struct mixer_buses*,float out[MIXER_TRACKS]);
size_t mixer_buses_pcm_bytes(const struct mixer_buses*);
/* One control producer prepares complete updates off RT and publishes at most
 * one pending update. Ownership transfers only on OK. Revisions increase;
 * publish never changes audio immediately. No native/UI pointers in packets. */
struct mixer_bus_update *mixer_buses_update_prepare(const struct mixer_project*,uint64_t part_id,
    double rate,uint64_t revision,const struct fx_backend*,enum mixer_bus_result*);
/* Same single producer, using effective FX configs from its last successful
 * publication (or initial preparation). Unchanged chains need no new factory
 * instance. Publication order must remain the same as this configuration base. */
struct mixer_bus_update *mixer_buses_update_prepare_delta(const struct mixer_project*,uint64_t part_id,
    double rate,uint64_t revision,const struct fx_backend*,const struct fx_chain_config previous[9],enum mixer_bus_result*);
void mixer_buses_update_destroy(struct mixer_bus_update*);
/* Mark a prepare_delta(previous=NULL) update as a state reset: same revision, all FX programs replaced. */
void mixer_buses_update_flush(struct mixer_bus_update*);
enum mixer_bus_result mixer_buses_publish(struct mixer_buses*,struct mixer_bus_update*);
/* Control owner: frees retired packets/processors, never called from audio. */
void mixer_buses_collect(struct mixer_buses*);
uint64_t mixer_buses_applied_revision(const struct mixer_buses*);
int mixer_buses_ready_audio(const struct mixer_buses*);
/* Audio owner: an update starts only at begin(). Gains, pan, gates and source
 * routing ramp for5ms; changed FX crossfade for5ms. Unchanged FX retain state.
 * Applied revision advances only after a successful completed transition. */
#ifdef __cplusplus
}
#endif
#endif

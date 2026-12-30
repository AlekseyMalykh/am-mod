#include "mixer_live.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record.h"
#endif
#include "pad_freeze_native.h"
#pragma weak am_pad_freeze_native_active
#pragma weak am_pad_freeze_native_mix
#include "arrange_export_private.h"
#pragma weak am_arrange_export_private_mix
#ifdef MPC_PCM_CONTINUITY
#include "audio_continuity.h"
#endif
#include "audio_dsp_profile.h"
#ifdef MPC_MULTI_INPUT_STAGE2
#include "source_mixer.h"
#endif
#ifdef MPC_MULTI_INPUT_STAGE1
#include "source_channel.h"
#endif
#include <stdatomic.h>
#include <math.h>
#include <string.h>
#ifdef MPC_ARRANGE_PCM_TRIAL
#include "arrange_playback_live.h"
#pragma weak arrange_audio_player_render_at
#pragma weak arrange_audio_player_render_offline_at
#include "arrange_pcm_clock.h"
#include "synth_tracks.h"
#ifdef MPC_SYNTH_CHANNELS_TRIAL
#include "synth_mixer.h"
#include "pattern_tools.h"
#pragma weak pt_arr_synth_channels
#pragma weak pt_arr_set_synth_channel
#endif
#pragma weak am_synth_tracks_render_at
#ifdef MPC_SYNTH_CHANNELS_TRIAL
static float synth_solo_gate(void*bus,unsigned solo,unsigned out,unsigned frame,unsigned previous){return mixer_buses_synth_gate(bus,solo,out,frame,previous);}
#endif
static int synth_emit(void*bus,unsigned output,const float*l,const float*r,unsigned frames){(void)frames;return mixer_buses_accumulate_destination(bus,output,l,r)==MIXER_BUS_OK;}
static _Thread_local const void*arrange_offline_position;
extern int mixer_live_native_input_position(void*) __attribute__((weak));
/* Row Out: 255 = route of the source pad (legacy projects), 0 = Master Direct, 1..8 = Mixer A-H. */
static int arrange_emit(void*bus,unsigned pad,unsigned out,const float*l,const float*r,unsigned frames){(void)frames;return (out==255?mixer_buses_accumulate(bus,pad,l,r,2,0):mixer_buses_accumulate_destination(bus,out,l,r))==MIXER_BUS_OK;}
#endif
/* Arrange PCM clock diagnostics: written by the audio owner (relaxed), read by UI. */
static _Atomic uint64_t arrange_clock_anchors,arrange_clock_updates,arrange_clock_ratio_bits,arrange_clock_error_bits,arrange_clock_bpm_bits,arrange_clock_rate_bits;
void mixer_live_arrange_clock_diag(double out[6])
{
    uint64_t v[4]={atomic_load_explicit(&arrange_clock_ratio_bits,memory_order_relaxed),atomic_load_explicit(&arrange_clock_error_bits,memory_order_relaxed),
        atomic_load_explicit(&arrange_clock_bpm_bits,memory_order_relaxed),atomic_load_explicit(&arrange_clock_rate_bits,memory_order_relaxed)};
    out[0]=(double)atomic_load_explicit(&arrange_clock_anchors,memory_order_relaxed);
    out[1]=(double)atomic_load_explicit(&arrange_clock_updates,memory_order_relaxed);
    for(unsigned i=0;i<4;++i)memcpy(out+2+i,v+i,8);
}
#include <stdlib.h>
#include <string.h>
#if ATOMIC_POINTER_LOCK_FREE != 2
#error Live Mixer requires lock-free packet publication
#endif
struct live_update {struct mixer_bus_update*track,*master;
#ifdef MPC_MULTI_INPUT_STAGE2
    struct source_mixer_update*source;
#endif
};
struct mixer_live {
    struct mixer_route_native*track;
    struct mixer_buses*master;
    struct mixer_meters*meters;
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    struct am_synth_mixer*synth;unsigned synth_pending;
#endif
#ifdef MPC_MULTI_INPUT_STAGE2
    struct source_mixer*source;
    struct fx_chain_config source_fx[9];
    unsigned source_rendered;
#ifdef MPC_ARRANGE_PCM_TRIAL
    struct am_arrange_pcm_clock arrange_clock;
#endif
#endif
    struct mixer_live_ops ops;
    struct fx_backend backend;
    double rate;unsigned capacity;
    uint64_t epoch;
    uint64_t submitted_revision; /* single control producer only */
    struct fx_chain_config track_fx[9],master_fx[9]; /* control owner only */
    void*engine,*program;
    enum mixer_route_result block_result;
    unsigned matched_program;
    _Atomic(struct live_update*) pending,retired;
};
static _Thread_local struct mixer_live*live_scope;
#ifdef MPC_MULTI_INPUT_STAGE2
static _Thread_local struct mixer_live*shared_synth_scope;
int am_shared_synth_audio(uint64_t id,const float*l,const float*r,unsigned n){
#ifdef MPC_SYNTH_CHANNELS_TRIAL
 (void)id;
 if(!shared_synth_scope)return 0;
 return source_mixer_shared_add(shared_synth_scope->source,l,r,n)?1:-1;
#else
 (void)id;(void)l;(void)r;(void)n;return 0;
#endif
}
#endif

/* Lab/device diagnostic counters (relaxed, audio-safe). */
static _Atomic uint64_t diag_program_calls,diag_program_scoped,diag_program_matched,
    diag_program_other_thread,diag_program_other_object,diag_engine_blocks,diag_engine_matched;
static _Atomic unsigned diag_engine_active;
static _Atomic uintptr_t diag_seen[4];   /* distinct Program objects seen in scope */
void mixer_live_diag_objects(const struct mixer_live*s,uintptr_t out[5])
{
    out[0]=s?(uintptr_t)s->program:0;
    for(unsigned i=0;i<4;++i)out[1+i]=atomic_load_explicit(&diag_seen[i],memory_order_relaxed);
}
void mixer_live_diag(uint64_t out[7])
{
    out[0]=atomic_load_explicit(&diag_engine_blocks,memory_order_relaxed);
    out[1]=atomic_load_explicit(&diag_engine_matched,memory_order_relaxed);
    out[2]=atomic_load_explicit(&diag_program_calls,memory_order_relaxed);
    out[3]=atomic_load_explicit(&diag_program_scoped,memory_order_relaxed);
    out[4]=atomic_load_explicit(&diag_program_matched,memory_order_relaxed);
    out[5]=atomic_load_explicit(&diag_program_other_thread,memory_order_relaxed);
    out[6]=atomic_load_explicit(&diag_program_other_object,memory_order_relaxed);
}
static void split(const struct mixer_project*p,struct mixer_project*t,struct mixer_project*m)
{
    *t=*p;mixer_defaults(m);m->master=p->master;t->master=m->track[0];
    memcpy(t->master.name,"Master",7); /* master is applied once, after engine mix */
}
static void destroy_update(struct live_update*u)
{
    if(u){mixer_buses_update_destroy(u->track);mixer_buses_update_destroy(u->master);
#ifdef MPC_MULTI_INPUT_STAGE2
        source_mixer_update_destroy(u->source);
#endif
        free(u);}
}
static void fx_configs(const struct mixer_project*p,struct fx_chain_config out[9])
{
    for(unsigned i=0;i<9;++i){const struct mixer_channel*c=i<8?p->track+i:&p->master;
        out[i]=c->fx; /* bypass leaves the prepared program installed */}
}
static void commit(void*user)
{
    struct mixer_live*s=user;struct mixer_buses*t=mixer_route_buses(s->track);
    if(atomic_load_explicit(&s->retired,memory_order_acquire)||!mixer_buses_ready_audio(t)||!mixer_buses_ready_audio(s->master))return;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(!source_mixer_ready_audio(s->source))return;
#endif
    struct live_update*u=atomic_exchange_explicit(&s->pending,NULL,memory_order_acquire);if(!u)return;
    if(mixer_buses_publish(t,u->track)==MIXER_BUS_OK)u->track=NULL;
    if(mixer_buses_publish(s->master,u->master)==MIXER_BUS_OK)u->master=NULL;
#ifdef MPC_MULTI_INPUT_STAGE2
    if(source_mixer_publish(s->source,u->source)==MIXER_BUS_OK)u->source=NULL;
#endif
    atomic_store_explicit(&s->retired,u,memory_order_release);
}
#ifdef MPC_MULTI_INPUT_STAGE2
static _Thread_local uintptr_t offline_kit_vptr;
static int render_sources(void*user,struct mixer_buses*destination,unsigned frames){
    struct mixer_live*s=user;
    if(offline_kit_vptr&&am_pad_freeze_native_active&&am_pad_freeze_native_active()){s->source_rendered=1;return 1;}
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    unsigned solo,previous,position,total;am_synth_mixer_begin(s->synth,offline_kit_vptr!=0,&solo,&previous,&position,&total);
#endif
#ifdef MPC_ARRANGE_PCM_TRIAL
    {int own=0;
        if(!offline_kit_vptr&&am_arrange_playback_audio){
            uint64_t start=am_dsp_begin();
            own=am_arrange_playback_audio(frames,(unsigned)s->rate,arrange_emit,destination);
            am_dsp_end(AM_DSP_ARRANGE_PCM,start);
            if(own<0){am_dsp_stage_failure(AM_DSP_ARRANGE_PCM);return 0;}
            struct am_auto_mix automation[AM_AUTO_TRACKS];
            if(own&&am_arrange_playback_mix_automation&&am_arrange_playback_mix_automation(automation))
                mixer_buses_automation(destination,automation);
        }
        if(!own){_Alignas(8) unsigned char position[88];int have=0;uint64_t block=0;
        if(offline_kit_vptr&&arrange_offline_position){memcpy(position,arrange_offline_position,88);have=1;}
        else if(!offline_kit_vptr)have=mixer_live_native_position(s->epoch,position,&block)&&position[56];
        if(have){double bpm,ppq;memcpy(&bpm,position,8);memcpy(&ppq,position+40,8);
            if(isfinite(bpm)&&bpm>0&&isfinite(ppq)&&ppq>=0){double step=bpm*960./(60.*s->rate),tick=ppq*960.;
                if(!offline_kit_vptr){int64_t frame;memcpy(&frame,position+16,8);double nominal=step;
                    tick=am_arrange_pcm_clock_tick(&s->arrange_clock,block,frame,tick,nominal,frames,s->rate,&step);
                    if(tick>=0){uint64_t bits;double v=s->arrange_clock.ratio;memcpy(&bits,&v,8);atomic_store_explicit(&arrange_clock_ratio_bits,bits,memory_order_relaxed);
                        v=s->arrange_clock.error/nominal;memcpy(&bits,&v,8);atomic_store_explicit(&arrange_clock_error_bits,bits,memory_order_relaxed);
                        memcpy(&bits,&bpm,8);atomic_store_explicit(&arrange_clock_bpm_bits,bits,memory_order_relaxed);
                        v=s->rate;memcpy(&bits,&v,8);atomic_store_explicit(&arrange_clock_rate_bits,bits,memory_order_relaxed);
                        atomic_store_explicit(&arrange_clock_anchors,s->arrange_clock.anchors,memory_order_relaxed);
                        atomic_store_explicit(&arrange_clock_updates,s->arrange_clock.updates,memory_order_relaxed);}}
                if(tick>=0){
                    uint64_t start=offline_kit_vptr?0:am_dsp_begin();

                    int64_t sample_frame;memcpy(&sample_frame,position+16,8);
                    int result=offline_kit_vptr&&arrange_audio_player_render_offline_at?
                        arrange_audio_player_render_offline_at(tick,step,frames,(unsigned)s->rate,sample_frame,arrange_emit,destination):arrange_audio_player_render_at?arrange_audio_player_render_at(
                        tick,step,frames,(unsigned)s->rate,sample_frame,arrange_emit,destination):arrange_audio_player_render(tick,step,frames,arrange_emit,destination);

                    am_dsp_end(AM_DSP_ARRANGE_PCM,start);

                    if(result<0){
                        if(!offline_kit_vptr)
                            am_dsp_stage_failure(AM_DSP_ARRANGE_PCM);
                        return 0;
                    }
                }}}
        else s->arrange_clock.valid=0;}else s->arrange_clock.valid=0;}
#endif
    /* Audio blocks belong to the same program content as captured pads.
     * Gate them BEFORE adding selected Sources/Synths, including explicit Out. */
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    /* Independent instrument Solo gates pads and Arrange in live and offline mixes. */
    if(!mixer_buses_synth_solo(destination,solo,previous,position,total))return 0;
#endif
    /* Mix the shared input sound and the independent instrument channels. */
    int recording=0;
#ifdef MPC_MULTI_INPUT_STAGE3
    if(!offline_kit_vptr){
        recording=sample_record_audio_begin(frames,(unsigned)s->rate);
        if(recording)sample_record_audio_bind(destination);
    }
#endif
    source_mixer_shared_begin(s->source,frames);shared_synth_scope=s;
#ifdef MPC_ARRANGE_PCM_TRIAL
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    const float*keys[FX_SIDECHAIN_KEYS]={0};mixer_buses_previous_keys(destination,frames,keys);
    if(!am_synth_mixer_render_gated_keyed(s->synth,frames,offline_kit_vptr!=0,synth_emit,destination,synth_solo_gate,destination,keys)){shared_synth_scope=NULL;return 0;}
#else
    if(am_synth_tracks_render_at&&!am_synth_tracks_render_at(frames,offline_kit_vptr!=0,synth_emit,destination))return 0;
#endif
#endif
    shared_synth_scope=NULL;
    uint64_t source_start=offline_kit_vptr?0:am_dsp_begin();

    s->source_rendered=(unsigned)source_mixer_render_recording(
        s->source,destination,frames,!offline_kit_vptr,recording);

    am_dsp_end(AM_DSP_SOURCE,source_start);

    if(!s->source_rendered&&!offline_kit_vptr)
        am_dsp_stage_failure(AM_DSP_SOURCE);
    return (int)s->source_rendered;
}
#endif
#ifdef MPC_SYNTH_CHANNELS_TRIAL
static int synth_refresh(struct mixer_live*s,int reset){
 if(am_pad_freeze_native_active&&am_pad_freeze_native_active())return am_synth_mixer_update(s->synth,NULL,0,s->epoch,reset);
 struct am_synth_channel channels[AM_SYNTH_CHANNELS];uint64_t epoch=0;
 int count=pt_arr_synth_channels?pt_arr_synth_channels(channels,AM_SYNTH_CHANNELS,&epoch):0;
 if(count<0)return 0;
 return am_synth_mixer_update(s->synth,channels,(unsigned)count,epoch?epoch:s->epoch,reset);
}
#endif
int mixer_live_synth_prepare(struct mixer_live*s){
#ifdef MPC_SYNTH_CHANNELS_TRIAL
 if(!s)return 0;
 am_synth_mixer_collect(s->synth);s->synth_pending=!synth_refresh(s,0);return !s->synth_pending;
#else
 (void)s;return 1;
#endif
}
#ifdef MPC_SYNTH_CHANNELS_TRIAL
struct synth_commit {const struct am_synth_channel*channel;uint64_t epoch,receipt;};
static int synth_commit(void*user){struct synth_commit*c=user;return pt_arr_set_synth_channel&&pt_arr_set_synth_channel(c->channel,c->epoch,c->receipt);}
#endif
int mixer_live_synth_channel_set(struct mixer_live*s,const struct am_synth_channel*in,uint64_t epoch,uint64_t receipt){
#ifdef MPC_SYNTH_CHANNELS_TRIAL
 if(!s||!in||!epoch||!receipt||!pt_arr_synth_channels||!pt_arr_set_synth_channel)return 0;
 struct am_synth_channel channels[AM_SYNTH_CHANNELS];uint64_t now=0;int n=pt_arr_synth_channels(channels,AM_SYNTH_CHANNELS,&now);if(n<0||now!=epoch)return 0;
 int found=0;for(int i=0;i<n;++i)if(channels[i].id==in->id){channels[i]=*in;found=1;}if(!found)return 0;
 struct synth_commit commit={in,epoch,receipt};am_synth_mixer_collect(s->synth);
 return am_synth_mixer_update_committed(s->synth,channels,(unsigned)n,epoch,synth_commit,&commit);
#else
 (void)s;(void)in;(void)epoch;(void)receipt;return 0;
#endif
}
int mixer_live_synth_channels_ready(const struct mixer_live*s){
#ifdef MPC_SYNTH_CHANNELS_TRIAL
 return s&&!s->synth_pending&&am_synth_mixer_ready(s->synth);
#else
 (void)s;return 1;
#endif
}
int mixer_live_synth_peak(const struct mixer_live*s,uint64_t id,uint64_t epoch,float*out){
#ifdef MPC_SYNTH_CHANNELS_TRIAL
 return s&&am_synth_mixer_peak(s->synth,id,epoch,out);
#else
 (void)s;(void)id;(void)epoch;(void)out;return 0;
#endif
}
struct mixer_live*mixer_live_prepare(const struct mixer_project*p,uint64_t part,double rate,unsigned capacity,uint64_t epoch,
    void*engine,void*program,const struct mixer_live_ops*ops,const struct fx_backend*backend,enum mixer_bus_result*error)
{
    if(error)*error=MIXER_BUS_INVALID;
    if(!p||!epoch||!engine||!program||!ops||!ops->engine||!ops->final_output||!mixer_project_valid(p))return NULL;
    struct mixer_live*s=calloc(1,sizeof(*s));if(!s){if(error)*error=MIXER_BUS_RESOURCE;return NULL;}
    atomic_init(&s->pending,NULL);atomic_init(&s->retired,NULL);
    struct mixer_project t,m;split(p,&t,&m);s->ops=*ops;s->rate=rate;s->capacity=capacity;s->epoch=epoch;
    s->engine=engine;s->program=program;if(backend)s->backend=*backend;
    s->track=mixer_route_prepare(&t,part,rate,capacity,backend,&ops->route,error);
    if(!s->track)goto fail;
    s->master=mixer_buses_prepare(&m,0,rate,capacity,backend,error);if(!s->master)goto fail;
    mixer_buses_enable_fx_automation(mixer_route_buses(s->track),0);
    mixer_buses_enable_fx_automation(s->master,1);
    s->meters=mixer_meters_create(rate);if(!s->meters){if(error)*error=MIXER_BUS_RESOURCE;goto fail;}
#ifdef MPC_MULTI_INPUT_STAGE2
    s->source=source_mixer_prepare(p,rate,capacity,backend,error);if(!s->source)goto fail;
    source_mixer_configs(p,s->source_fx);mixer_route_sources(s->track,render_sources,s);
#endif
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    s->synth=am_synth_mixer_create(rate,capacity,backend);if(!s->synth){if(error)*error=MIXER_BUS_RESOURCE;goto fail;}
    if(!synth_refresh(s,0)){if(error)*error=MIXER_BUS_FX_ERROR;goto fail;}
#endif
    fx_configs(&t,s->track_fx);fx_configs(&m,s->master_fx);
    mixer_route_before_block(s->track,commit,s);return s;
fail:mixer_live_destroy(s);return NULL;
}
void mixer_live_destroy(struct mixer_live*s)
{
    if(!s)return;
    destroy_update(atomic_load(&s->pending));destroy_update(atomic_load(&s->retired));
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    am_synth_mixer_destroy(s->synth);
#endif
#ifdef MPC_MULTI_INPUT_STAGE2
    source_mixer_destroy(s->source);
#endif
    mixer_route_destroy(s->track);mixer_buses_destroy(s->master);mixer_meters_destroy(s->meters);free(s);
}
enum mixer_bus_result mixer_live_publish(struct mixer_live*s,const struct mixer_project*p,uint64_t part,uint64_t revision)
{
    if(!s||!p||!revision||!mixer_project_valid(p)||revision<=s->submitted_revision)return MIXER_BUS_INVALID;
    if(atomic_load_explicit(&s->pending,memory_order_relaxed))return MIXER_BUS_STATE;
    struct mixer_project t,m;split(p,&t,&m);enum mixer_bus_result error;
    struct live_update*u=calloc(1,sizeof(*u));if(!u)return MIXER_BUS_RESOURCE;
    u->track=mixer_buses_update_prepare_delta(&t,part,s->rate,revision,&s->backend,s->track_fx,&error);if(!u->track)goto fail;
    u->master=mixer_buses_update_prepare_delta(&m,0,s->rate,revision,&s->backend,s->master_fx,&error);if(!u->master)goto fail;
#ifdef MPC_MULTI_INPUT_STAGE2
    u->source=source_mixer_update_prepare(p,s->rate,revision,&s->backend,s->source_fx,&error);if(!u->source)goto fail;
#endif
    struct live_update*expected=NULL;
    if(atomic_compare_exchange_strong_explicit(&s->pending,&expected,u,memory_order_release,memory_order_relaxed)){
#ifdef MPC_MULTI_INPUT_STAGE2
        source_mixer_configs(p,s->source_fx);
#endif
        fx_configs(&t,s->track_fx);fx_configs(&m,s->master_fx);s->submitted_revision=revision;return MIXER_BUS_OK;
    }
    error=MIXER_BUS_STATE;
fail:destroy_update(u);return error;
}
/* Double Stop (all sounds off): rebuild every FX program so feedback loops and tails restart from silence.
 * Control owner only; returns MIXER_BUS_STATE while another update is still pending (caller retries). */
enum mixer_bus_result mixer_live_flush_fx(struct mixer_live*s,const struct mixer_project*p,uint64_t part)
{
    if(!s||!p||!mixer_project_valid(p))return MIXER_BUS_INVALID;
    if(atomic_load_explicit(&s->pending,memory_order_relaxed))return MIXER_BUS_STATE;
#ifdef MPC_SYNTH_CHANNELS_TRIAL
    if(!synth_refresh(s,1)){s->synth_pending=1;return MIXER_BUS_STATE;}
#endif
    struct mixer_project t,m;split(p,&t,&m);enum mixer_bus_result error;
    struct live_update*u=calloc(1,sizeof(*u));if(!u)return MIXER_BUS_RESOURCE;
    uint64_t revision=s->submitted_revision?s->submitted_revision:1;
    u->track=mixer_buses_update_prepare_delta(&t,part,s->rate,revision,&s->backend,NULL,&error);if(!u->track)goto fail;
    u->master=mixer_buses_update_prepare_delta(&m,0,s->rate,revision,&s->backend,NULL,&error);if(!u->master)goto fail;
    mixer_buses_update_flush(u->track);mixer_buses_update_flush(u->master);
#ifdef MPC_MULTI_INPUT_STAGE2
    u->source=source_mixer_update_prepare(p,s->rate,revision,&s->backend,NULL,&error);if(!u->source)goto fail;source_mixer_update_flush(u->source);
#endif
    struct live_update*expected=NULL;
    if(atomic_compare_exchange_strong_explicit(&s->pending,&expected,u,memory_order_release,memory_order_relaxed))return MIXER_BUS_OK;
    error=MIXER_BUS_STATE;
fail:destroy_update(u);return error;
}
void mixer_live_collect(struct mixer_live*s)
{
    if(s){destroy_update(atomic_exchange_explicit(&s->retired,NULL,memory_order_acquire));
#ifdef MPC_SYNTH_CHANNELS_TRIAL
        am_synth_mixer_collect(s->synth);s->synth_pending=!synth_refresh(s,0);
#endif
#ifdef MPC_MULTI_INPUT_STAGE2
        source_mixer_collect(s->source);
#endif
        mixer_buses_collect(mixer_route_buses(s->track));mixer_buses_collect(s->master);}
}
uint64_t mixer_live_applied_revision(const struct mixer_live*s)
{
    if(!s)return 0;
    uint64_t t=mixer_buses_applied_revision(mixer_route_buses(s->track)),m=mixer_buses_applied_revision(s->master);
    uint64_t result=t<m?t:m;
#ifdef MPC_MULTI_INPUT_STAGE2
    uint64_t source=source_mixer_applied_revision(s->source);if(source<result)result=source;
#endif
    return result;
}
void mixer_live_rebind(struct mixer_live*s,void*engine,void*program){if(s){s->engine=engine;s->program=program;}}
int mixer_live_bus_view(const struct mixer_live*s,unsigned bus,struct mixer_pcm_view*out){return s&&mixer_route_view(s->track,bus,out);}
#ifdef MPC_SYNTH_CHANNELS_TRIAL
int mixer_live_synth_monitor(struct mixer_live*s,uint64_t id,uint64_t epoch,unsigned slot,struct mixer_fx_monitor*out){
    return am_synth_mixer_monitor(s->synth,id,epoch,slot,out);
}
#endif
int mixer_live_fx_monitor(struct mixer_live*s,unsigned channel,unsigned slot,struct mixer_fx_monitor*out)
{
#ifdef MPC_MULTI_INPUT_STAGE2
    struct mixer_fx_monitor source_packet;int got_source=source_mixer_fx_monitor(s->source,channel>=10&&channel<14?channel-10:9,slot,&source_packet);
    if(channel>=10&&channel<14&&got_source&&source_packet.channel==channel-10&&source_packet.slot==slot){*out=source_packet;out->channel=channel;return 1;}
#endif
    struct mixer_buses*track=mixer_route_buses(s->track);
    mixer_buses_monitor(track,channel<8?channel:9,slot);
    mixer_buses_monitor(s->master,channel==8?8:9,slot);
    struct mixer_fx_monitor track_packet,master_packet;
    int t=mixer_buses_take_monitor(track,&track_packet);
    int m=mixer_buses_take_monitor(s->master,&master_packet);
    if(channel<8&&t&&track_packet.channel==channel&&track_packet.slot==slot){*out=track_packet;return 1;}
    if(channel==8&&m&&master_packet.slot==slot){*out=master_packet;return 1;}
    return 0;
}
int mixer_live_take_meter(struct mixer_live*s,struct mixer_meter_snapshot*out){return s&&mixer_meters_take(s->meters,s->epoch,out);}
#ifndef MPC_MULTI_INPUT_STAGE2
static _Thread_local uintptr_t offline_kit_vptr;
#endif

/* AM_MIXER_ROUTE_DIAGNOSTICS */
static _Atomic uint64_t route_diag[6];

void mixer_live_route_diag_read(uint64_t out[6])
{
    if(!out)return;

    for(unsigned i=0;i<6;++i)
        out[i]=atomic_load_explicit(
            &route_diag[i],memory_order_relaxed);
}

static void route_diag_add(unsigned index)
{
    if(!offline_kit_vptr)
        atomic_fetch_add_explicit(
            &route_diag[index],1,memory_order_relaxed);
}

void mixer_live_program(const struct mixer_route_ops*ops,void*p,void*clock,unsigned frames)
{
    struct mixer_live*s=live_scope;
    atomic_fetch_add_explicit(&diag_program_calls,1,memory_order_relaxed);
    if(!s&&atomic_load_explicit(&diag_engine_active,memory_order_relaxed))
        atomic_fetch_add_explicit(&diag_program_other_thread,1,memory_order_relaxed);
    if(s&&offline_kit_vptr&&*(uintptr_t*)p==offline_kit_vptr)s->program=p;
    if(s){atomic_fetch_add_explicit(&diag_program_scoped,1,memory_order_relaxed);
        if(s->program!=p){atomic_fetch_add_explicit(&diag_program_other_object,1,memory_order_relaxed);
            for(unsigned i=0;i<4;++i){uintptr_t expected=0,v=(uintptr_t)p;
                uintptr_t now=atomic_load_explicit(&diag_seen[i],memory_order_relaxed);
                if(now==v)break;
                if(!now&&atomic_compare_exchange_strong_explicit(&diag_seen[i],&expected,v,memory_order_relaxed,memory_order_relaxed))break;}}}
    if(!s||s->program!=p){ops->render(p,clock,frames);return;}
    atomic_fetch_add_explicit(&diag_program_matched,1,memory_order_relaxed);
    s->matched_program=1;
    s->block_result=mixer_route_render(s->track,p,clock,frames);

    switch(s->block_result){
        case MIXER_ROUTE_APPLIED:
            route_diag_add(0);break;
        case MIXER_ROUTE_PASSTHROUGH:
            route_diag_add(1);break;
        case MIXER_ROUTE_RECOVERED:
            route_diag_add(2);break;
        default:
            route_diag_add(3);break;
    }
#ifdef MPC_MULTI_INPUT_STAGE2
    if(!offline_kit_vptr&&s->block_result==MIXER_ROUTE_APPLIED&&s->source_rendered)source_monitor_complete(frames);
#endif
}
static void*pointer(void*p,unsigned offset){void*v;memcpy(&v,(char*)p+offset,sizeof(v));return v;}
static unsigned integer(void*p,unsigned offset){unsigned v;memcpy(&v,(char*)p+offset,4);return v;}
/* Live ALSA and offline export render on different threads. The writer must
 * consume the output of its own callback, never the latest live callback. */
_Thread_local const float *mixer_live_out_l,*mixer_live_out_r;
_Thread_local unsigned mixer_live_out_frames;
extern void am_arrange_flex_music(float*,float*,unsigned,unsigned*) __attribute__((weak));
int mixer_live_render(struct mixer_live*s,void*engine,void*clock,unsigned frames)
{
    if(!s||!engine)return 0;
    if(!frames||frames>s->capacity||live_scope||s->engine!=engine){
        struct mixer_live*previous=live_scope;live_scope=NULL;
        s->ops.engine(engine,clock,frames);live_scope=previous;return 0;
    }
    mixer_live_out_frames=0;
    s->matched_program=0;
#ifdef MPC_MULTI_INPUT_STAGE2
    s->source_rendered=0;
#endif
    s->block_result=MIXER_ROUTE_PASSTHROUGH;live_scope=s;
    atomic_fetch_add_explicit(&diag_engine_blocks,1,memory_order_relaxed);
    atomic_fetch_add_explicit(&diag_engine_active,1,memory_order_relaxed);
    s->ops.engine(engine,clock,frames);
    atomic_fetch_sub_explicit(&diag_engine_active,1,memory_order_relaxed);
    live_scope=NULL;
    if(s->matched_program)atomic_fetch_add_explicit(&diag_engine_matched,1,memory_order_relaxed);
    struct mixer_meter_input taps[MIXER_METER_BUSES]={0};
    if (!s->matched_program) {
        if(offline_kit_vptr&&am_pad_freeze_native_mix)am_pad_freeze_native_mix(NULL,NULL,frames,1,0);
        if(offline_kit_vptr&&am_arrange_export_private_mix)am_arrange_export_private_mix(NULL,NULL,frames,1,0);
        route_diag_add(4);
        mixer_meters_push(s->meters,s->epoch,frames,taps);
        return 0;
    }
    if(s->block_result==MIXER_ROUTE_APPLIED)for(unsigned bus=0;bus<9;++bus){struct mixer_pcm_view v;
        if(mixer_route_view(s->track,bus,&v)&&v.frames==frames)taps[bus]=(struct mixer_meter_input){{v.channel[0],v.channel[1]},2,0};}
    void*out=s->ops.final_output(engine);int success=0;
    if(out&&integer(out,0)==2&&integer(out,4)>=frames){float**pcm=pointer(out,16);unsigned clear=*((unsigned char*)out+0x128);
        if(pcm&&pcm[0]&&pcm[1]&&clear<=1&&mixer_buses_begin(s->master,frames)==MIXER_BUS_OK){
#if defined(MPC_MULTI_INPUT_STAGE1) && !defined(MPC_MULTI_INPUT_STAGE2)
            if(!offline_kit_vptr&&source_monitor_mix(pcm[0],pcm[1],frames,(int)clear))clear=0;
#endif
            if(offline_kit_vptr&&am_pad_freeze_native_mix)am_pad_freeze_native_mix(pcm[0],pcm[1],frames,(int)clear,s->block_result==MIXER_ROUTE_APPLIED);
            if(offline_kit_vptr&&am_arrange_export_private_mix)am_arrange_export_private_mix(pcm[0],pcm[1],frames,(int)clear,s->block_result==MIXER_ROUTE_APPLIED);
            if(!offline_kit_vptr&&am_arrange_flex_music)am_arrange_flex_music(pcm[0],pcm[1],frames,&clear);
            mixer_buses_key_source(s->master,s->block_result==MIXER_ROUTE_APPLIED?mixer_route_buses(s->track):NULL);
#ifdef MPC_PCM_CONTINUITY
            if(!offline_kit_vptr)am_pcm_continuity_note(AM_PCM_PRE_MASTER,pcm[0],pcm[1],frames,clear);
#endif
            mixer_buses_accumulate(s->master,0,pcm[0],pcm[1],2,clear);
            uint64_t master_start=offline_kit_vptr?0:am_dsp_begin();

            enum mixer_bus_result master_result=
                mixer_buses_finish(s->master,NULL,0);

            am_dsp_end(AM_DSP_MASTER_MIX,master_start);

            if(master_result!=MIXER_BUS_OK&&!offline_kit_vptr)
                am_dsp_stage_failure(AM_DSP_MASTER_MIX);

            if(master_result==MIXER_BUS_OK){
                struct mixer_pcm_view v;if(mixer_buses_view(s->master,9,&v)){unsigned silent=1;
                    for(unsigned c=0;c<2;++c){memcpy(pcm[c],v.channel[c],frames*sizeof(float));
                        for(unsigned i=0;i<frames;++i)if(pcm[c][i]!=0)silent=0;}
#ifdef MPC_PCM_CONTINUITY
                    if(!offline_kit_vptr)am_pcm_continuity_note(AM_PCM_POST_MASTER,pcm[0],pcm[1],frames,silent);
#endif
                    *((unsigned char*)out+0x128)=(unsigned char)silent;
                    mixer_live_out_l=pcm[0];mixer_live_out_r=pcm[1];mixer_live_out_frames=frames;
                    
                    taps[9]=(struct mixer_meter_input){{pcm[0],pcm[1]},2,silent};success=1;
                }
            }
        }
    }
    float returns[MIXER_TRACKS]={0};
    uint32_t return_mask=s->block_result==MIXER_ROUTE_APPLIED?
        mixer_buses_return_peaks(mixer_route_buses(s->track),returns):0;
    mixer_meters_push_returns(
        s->meters,s->epoch,frames,taps,return_mask,returns);

    if(!success)route_diag_add(5);

    return success;
}

int mixer_live_render_offline_at(struct mixer_live *live,void *engine,void *clock,
                              unsigned frames,uintptr_t program_vptr,const void*position)
{
    uintptr_t previous=offline_kit_vptr;
#ifdef MPC_ARRANGE_PCM_TRIAL
    const void*previous_position=arrange_offline_position;arrange_offline_position=position;
#else
    (void)position;
#endif
    offline_kit_vptr=program_vptr;
    unsigned previous_profile=am_dsp_suspend();

    int applied=mixer_live_render(live,engine,clock,frames);

    am_dsp_restore(previous_profile);
    offline_kit_vptr=previous;
#ifdef MPC_ARRANGE_PCM_TRIAL
    arrange_offline_position=previous_position;
#endif
    return applied;
}

int mixer_live_render_offline(struct mixer_live*live,void*engine,void*clock,unsigned frames,uintptr_t program_vptr){return mixer_live_render_offline_at(live,engine,clock,frames,program_vptr,NULL);}

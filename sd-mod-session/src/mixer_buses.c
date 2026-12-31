#include "fx_capture.h"
#include "mixer_buses.h"
#include "arrange_automation.h"
#include "arrange_playback_live.h"
#pragma weak pt_arr_auto_target_values
#include "fx_slot_profile.h"
#include "fx_own.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#if ATOMIC_POINTER_LOCK_FREE != 2 || ATOMIC_LLONG_LOCK_FREE != 2
#error Mixer updates require lock-free pointer/revision publication
#endif

struct mixer_bus_update {
    unsigned chain_bypass[9];
    struct mixer_mix base_mix[MIXER_TRACKS];
    uint64_t revision;
    unsigned flush; /* rebuild every FX program in place (double Stop), same revision */
    double rate;
    unsigned char output[MIXER_PADS];
    unsigned solo,pad_mask,track_solos,source_solos,source_targets;
    float gain[9][2],output_gate[MIXER_TRACKS];
    unsigned char send_to[MIXER_TRACKS];
    unsigned order[MIXER_TRACKS];
    float send[MIXER_TRACKS];
    struct fx_chain_config config[9];
    struct fx_program *fx[9];
};

struct mixer_buses {
    unsigned chain_bypass[9],auto_busmask;
    struct mixer_mix base_mix[MIXER_TRACKS];
    unsigned automation, previous_automation;
    float auto_gain[MIXER_TRACKS][2], previous_auto_gain[MIXER_TRACKS][2];
    unsigned switch_active,auto_solos,previous_switch_active,previous_auto_solos;
    float auto_gate[MIXER_TRACKS],previous_auto_gate[MIXER_TRACKS];
    unsigned max_frames,frames,state,solo,pad_mask,previous_pad_mask;
    unsigned track_solos,source_solos,source_targets,previous_track_solos,previous_source_solos,previous_source_targets;
    unsigned synth_solo,synth_previous,synth_position,synth_total;
    enum mixer_bus_result fault;
    unsigned char output[MIXER_PADS];
    float gain[9][2],output_gate[MIXER_TRACKS];
    unsigned char send_to[MIXER_TRACKS];
    unsigned order[MIXER_TRACKS];
    float send[MIXER_TRACKS];
    uint32_t input_mask; /* Audio-owned; uses the pointer-alignment padding. */
    struct fx_exchange*fx[9];
    struct fx_chain_config config[9];
    unsigned char previous_output[MIXER_PADS];
    float previous_gain[9][2],previous_send[MIXER_TRACKS],previous_output_gate[MIXER_TRACKS];
    unsigned previous_solo,ramp_position,ramp_total,transition;
    uint64_t target_revision;
    double rate;
    _Atomic uint64_t applied_revision;
    _Atomic(struct mixer_bus_update*) pending,retired;
    float *pcm,*scratch,*keys,*returns;
    unsigned key_frames;
    uint32_t return_mask;
    float return_peak[MIXER_TRACKS];
    const struct mixer_buses*key_source;
    _Atomic unsigned monitor;
    unsigned monitor_key;
    struct fx_capture capture;
};
static void result(enum mixer_bus_result*out,enum mixer_bus_result value){if(out)*out=value;}
static float*channel(const struct mixer_buses*b,unsigned bus,unsigned ch){return b->pcm+(bus*2u+ch)*b->max_frames;}
static void gains(float out[2],const struct mixer_mix*mix,int audible)
{
    /* Stereo balance: centre is unity on both sides, extremes attenuate
     * only the opposite side. Existing per-Pad pan remains upstream. */
    float gain=audible&&isfinite(mix->level_db)?powf(10.f,mix->level_db/20.f):0;
    out[0]=gain*(mix->pan>0?1-mix->pan:1);out[1]=gain*(mix->pan<0?1+mix->pan:1);
}
static unsigned source_solo_destinations(const struct mixer_project*p){
    unsigned mask=0;
#ifdef MPC_MULTI_INPUT_STAGE2
    for(unsigned i=0;i<MIXER_SOURCES;++i)if((i==0||(p->source_split?i>=2:i==1))&&p->source[i].mix.solo)
        mask|=1u<<(p->source_output[i]?p->source_output[i]-1:8);
#else
    (void)p;
#endif
    return mask;
}
static unsigned source_solo_inputs(const struct mixer_project*p){
 unsigned mask=0;
#ifdef MPC_MULTI_INPUT_STAGE2
 for(unsigned i=0;i<MIXER_SOURCES;++i)if((i==0||(p->source_split?i>=2:i==1))&&p->source[i].mix.solo)mask|=1u<<i;
#else
 (void)p;
#endif
 return mask;
}
struct mixer_buses*mixer_buses_prepare(const struct mixer_project*p,uint64_t part_id,double rate,unsigned max_frames,
    const struct fx_backend*backend,enum mixer_bus_result*error)
{
    result(error,MIXER_BUS_INVALID);
    if(!mixer_project_valid(p)||!isfinite(rate)||rate<8000||rate>192000||!max_frames||max_frames>8192)return NULL;
    struct mixer_mix mix[MIXER_TRACKS];mixer_scene_resolve(p,part_id,mix);
    for(unsigned i=0;i<=MIXER_TRACKS;++i){
        const struct mixer_channel*c=i<MIXER_TRACKS?p->track+i:&p->master;
        if(i==MIXER_TRACKS&&p->master.mix.send!=0){result(error,MIXER_BUS_UNSUPPORTED);return NULL;}
        if(!fx_chain_valid(&c->fx,rate))return NULL;
    }
    struct mixer_buses*b=calloc(1,sizeof(*b));if(!b){result(error,MIXER_BUS_RESOURCE);return NULL;}
    b->max_frames=max_frames;b->rate=rate;
    atomic_init(&b->monitor,0);atomic_init(&b->capture.monitor_ready,0);
    atomic_init(&b->pending,NULL);atomic_init(&b->retired,NULL);atomic_init(&b->applied_revision,0);
    /* Ten stereo planar buses plus one shared stereo interleaved FX block. */
    b->pcm=calloc((size_t)max_frames*(22+FX_SIDECHAIN_KEYS+2*MIXER_TRACKS),sizeof(float));
    if(!b->pcm){free(b);result(error,MIXER_BUS_RESOURCE);return NULL;}
    b->scratch=b->pcm+(size_t)max_frames*20;
    b->keys=b->pcm+(size_t)max_frames*22;
    b->returns=b->keys+(size_t)max_frames*FX_SIDECHAIN_KEYS;
    memcpy(b->output,p->output,sizeof(b->output));
    memcpy(b->send_to,p->send_to,sizeof(b->send_to));
    mixer_send_order(b->send_to,b->order);
    memcpy(b->base_mix,mix,sizeof b->base_mix);
    for(unsigned i=0;i<MIXER_TRACKS;++i)b->send[i]=mix[i].send;
    for(unsigned i=0;i<MIXER_TRACKS;++i)if(mix[i].solo){b->solo=1;b->track_solos|=1u<<i;}
    unsigned source_solo=source_solo_destinations(p);b->source_targets=source_solo;b->source_solos=source_solo_inputs(p);
    b->pad_mask=source_solo?0:0x1ff;
    if(source_solo){for(unsigned i=0;i<8;++i)if(mix[i].solo)b->pad_mask|=1u<<i;b->solo=!(source_solo&(1u<<8));}
    for(unsigned i=0;i<=MIXER_TRACKS;++i){
        const struct mixer_channel*c=i<MIXER_TRACKS?p->track+i:&p->master;
        const struct mixer_mix*m=i<MIXER_TRACKS?mix+i:&p->master.mix;
        gains(b->gain[i],m,i==MIXER_TRACKS||!m->mute||m->solo); /* Solo overrides Mute */
        if(i<MIXER_TRACKS)b->output_gate[i]=source_solo?m->solo||(source_solo&(1u<<i)):!b->solo||m->solo;
        b->fx[i]=fx_exchange_create();if(!b->fx[i]){mixer_buses_destroy(b);result(error,MIXER_BUS_RESOURCE);return NULL;}
        b->chain_bypass[i]=c->fx_bypass;
        if(c->fx.count){
            b->config[i]=c->fx;
            struct fx_program *fx=fx_program_prepare(&c->fx,rate,backend);
            if(!fx){mixer_buses_destroy(b);result(error,MIXER_BUS_FX_ERROR);return NULL;}
            fx_exchange_seed(b->fx[i],fx);
        }
    }
    result(error,MIXER_BUS_OK);return b;
}
void mixer_buses_destroy(struct mixer_buses*b)
{
    if(!b)return;
    for(unsigned i=0;i<9;++i)fx_exchange_destroy(b->fx[i]);
    mixer_buses_update_destroy(atomic_load(&b->pending));mixer_buses_update_destroy(atomic_load(&b->retired));
    free(b->pcm);free(b);
}
static int same_fx(const struct fx_chain_config*a,const struct fx_chain_config*c)
{
    if(a->count!=c->count)return 0;
    for(unsigned i=0;i<a->count;++i){const struct fx_stage*x=a->stage+i,*y=c->stage+i;
        if(x->kind!=y->kind||x->bypass!=y->bypass)return 0;
        if(x->kind==FX_STAGE_EXTERNAL&&x->external_state!=y->external_state)return 0;
        if(x->kind!=FX_STAGE_EQ){if(x->native_id!=y->native_id)return 0;
            for(unsigned p=0;p<FX_CHAIN_PARAMETERS;++p)if(x->parameter[p]!=y->parameter[p])return 0;
        }else{if(x->eq.count!=y->eq.count||x->eq.bypass!=y->eq.bypass||x->eq.output_db!=y->eq.output_db)return 0;
            for(unsigned j=0;j<x->eq.count;++j){const struct fx_eq_band*u=x->eq.band+j,*v=y->eq.band+j;
                if(u->hz!=v->hz||u->gain_db!=v->gain_db||u->q!=v->q||u->type!=v->type||u->enabled!=v->enabled)return 0;}}
    }
    return 1;
}
static void accept_update(struct mixer_buses*b)
{
    if(b->transition||atomic_load_explicit(&b->retired,memory_order_acquire))return;
    for(unsigned i=0;i<9;++i)if(!fx_exchange_ready_audio(b->fx[i]))return;
    struct mixer_bus_update*u=atomic_load_explicit(&b->pending,memory_order_acquire);
    if(u)for(unsigned i=0;i<9;++i)if(!same_fx(b->config+i,u->config+i)&&!u->fx[i])return;
    u=atomic_exchange_explicit(&b->pending,NULL,memory_order_acquire);
    if(!u)return;
    if(u->flush||u->revision>b->target_revision){
        memcpy(b->chain_bypass,u->chain_bypass,sizeof b->chain_bypass);
        memcpy(b->base_mix,u->base_mix,sizeof b->base_mix);
        memcpy(b->previous_output,b->output,sizeof(b->output));memcpy(b->output,u->output,sizeof(b->output));
        memcpy(b->previous_gain,b->gain,sizeof(b->gain));memcpy(b->gain,u->gain,sizeof(b->gain));
        for(unsigned i=0;i<MIXER_TRACKS;++i)
            b->previous_send[i]=b->send_to[i]==u->send_to[i]?b->send[i]:0;
        memcpy(b->send,u->send,sizeof(b->send));
        memcpy(b->send_to,u->send_to,sizeof(b->send_to));
        memcpy(b->order,u->order,sizeof(b->order));
        memcpy(b->previous_output_gate,b->output_gate,sizeof(b->output_gate));
        memcpy(b->output_gate,u->output_gate,sizeof(b->output_gate));
        b->previous_track_solos=b->track_solos;b->previous_source_solos=b->source_solos;b->previous_source_targets=b->source_targets;
        b->track_solos=u->track_solos;b->source_solos=u->source_solos;b->source_targets=u->source_targets;
        b->previous_solo=b->solo;b->solo=u->solo;if(!u->flush)b->target_revision=u->revision;
        b->previous_pad_mask=b->pad_mask;b->pad_mask=u->pad_mask;
        b->ramp_position=0;b->ramp_total=(unsigned)(b->rate*.005);if(!b->ramp_total)b->ramp_total=1;
        b->transition=1;
        for(unsigned i=0;i<9;++i)if((u->flush&&u->fx[i])||!same_fx(b->config+i,u->config+i)){
            /* All slots were checked before consuming the packet. Only this
             * audio owner publishes here, so the nine-slot commit cannot fail. */
            if(fx_exchange_publish(b->fx[i],u->fx[i])==FX_OK)u->fx[i]=NULL;
            b->config[i]=u->config[i];
        }
    }
    atomic_store_explicit(&b->retired,u,memory_order_release);
}
static float blend(const struct mixer_buses*b,unsigned sample)
{
    if(!b->transition)return 1;
    unsigned position=b->ramp_position+sample+1;
    return position>=b->ramp_total?1.f:(float)position/b->ramp_total;
}
enum mixer_bus_result mixer_buses_begin(struct mixer_buses*b,unsigned frames)
{
    if(!b||!frames||frames>b->max_frames)return MIXER_BUS_INVALID;
    if(b->state==1)return MIXER_BUS_STATE;
    if(b->frames!=frames||b->state!=2)b->key_frames=0;
    accept_update(b);
    b->previous_automation=b->automation;
    b->previous_switch_active=b->switch_active;b->previous_auto_solos=b->auto_solos;
    memcpy(b->previous_auto_gate,b->auto_gate,sizeof b->auto_gate);b->switch_active=0;
    memcpy(b->previous_auto_gain,b->auto_gain,sizeof b->auto_gain);
    b->automation=0;
    b->frames=frames;b->state=1;b->fault=MIXER_BUS_OK;b->synth_solo=b->synth_previous=0;b->input_mask=0;
    /* MIX-OPT1: clear only the current frame span of each plane. */
    if(frames==b->max_frames){
        memset(b->pcm,0,(size_t)b->max_frames*20*sizeof(float));
    }else{
        for(unsigned plane=0;plane<20;++plane)
            memset(b->pcm+(size_t)plane*b->max_frames,0,
                   (size_t)frames*sizeof(float));
    }
    return MIXER_BUS_OK;
}
int mixer_buses_previous_keys(const struct mixer_buses*b,unsigned frames,const float*keys[FX_SIDECHAIN_KEYS]){
    if(!keys)return 0;
    for(unsigned i=0;i<FX_SIDECHAIN_KEYS;++i)keys[i]=NULL;
    if(!b||b->state!=1||b->fault!=MIXER_BUS_OK||b->key_frames!=frames||!frames)return 0;
    for(unsigned i=0;i<FX_SIDECHAIN_KEYS;++i)keys[i]=b->keys+(size_t)i*b->max_frames;
    return 1;
}
#if defined(__aarch64__) || defined(__SSE2__)
typedef float f4 __attribute__((vector_size(16)));
typedef uint32_t u4 __attribute__((vector_size(16)));
static inline u4 invalid_lanes(u4 bits)
{
    return (u4)((bits&0x7f800000u)==0x7f800000u);
}
#endif

/* Input sums have already passed the finite check. For finite IEEE floats
 * the unsigned magnitude bits have the same ordering as fabsf(). */
static void snapshot_key(float *key,const float *l,const float *r,unsigned frames)
{
    unsigned i=0;
#if defined(__aarch64__) || defined(__SSE2__)
    for(;i+4<=frames;i+=4){
        u4 a,b;
        memcpy(&a,l+i,sizeof a);
        memcpy(&b,r+i,sizeof b);
        a&=0x7fffffffu;
        b&=0x7fffffffu;
        u4 select=(u4)(a>b);
        u4 peak=(select&a)|(~select&b);
        memcpy(key+i,&peak,sizeof peak);
    }
#endif
    for(;i<frames;++i)key[i]=fmaxf(fabsf(l[i]),fabsf(r[i]));
}

/* Unity gain still needs to reject nonfinite output from processors. */
static int finite_stereo(const float *l,const float *r,unsigned frames)
{
    unsigned i=0;
#if defined(__aarch64__) || defined(__SSE2__)
    u4 invalid={0};
    for(;i+4<=frames;i+=4){
        u4 a,b;
        memcpy(&a,l+i,sizeof a);
        memcpy(&b,r+i,sizeof b);
        invalid|=invalid_lanes(a)|invalid_lanes(b);
    }
    if(invalid[0]|invalid[1]|invalid[2]|invalid[3])return 0;
#endif
    for(;i<frames;++i)if(!isfinite(l[i])||!isfinite(r[i]))return 0;
    return 1;
}
/* Stable unity routes need one sum per sample. A nonfinite operand or
 * overflow always yields a nonfinite sum. finish discards the entire faulty
 * block. PCM planes are not necessarily aligned to a SIMD boundary. */
static int add_plane(float *dst,const float *src,unsigned frames)
{
    unsigned i=0;
#if defined(__aarch64__) || defined(__SSE2__)
    u4 invalid={0};
    for(;i+4<=frames;i+=4){
        f4 x,y;
        memcpy(&x,dst+i,sizeof x);
        memcpy(&y,src+i,sizeof y);
        x+=y;
        memcpy(dst+i,&x,sizeof x);
        u4 bits;
        memcpy(&bits,&x,sizeof bits);
        invalid|=invalid_lanes(bits);
    }
    if(invalid[0]|invalid[1]|invalid[2]|invalid[3])return 0;
#endif
    for(;i<frames;++i){
        dst[i]+=src[i];
        if(!isfinite(dst[i]))return 0;
    }
    return 1;
}
enum mixer_bus_result mixer_buses_accumulate(struct mixer_buses*b,unsigned pad,const float*left,const float*right,unsigned channels,unsigned clear)
{
    if(!b||b->state!=1)return MIXER_BUS_STATE;
    if(b->fault!=MIXER_BUS_OK)return b->fault;
    if(pad>=MIXER_PADS||(channels!=1&&channels!=2)||clear>1||(!clear&&(!left||(channels==2&&!right))))return b->fault=MIXER_BUS_INVALID;
    if(clear)return MIXER_BUS_OK;
    unsigned bus=b->output[pad]?(unsigned)b->output[pad]-1u:MIXER_METER_DIRECT;
    unsigned old=b->transition?(b->previous_output[pad]?(unsigned)b->previous_output[pad]-1u:MIXER_METER_DIRECT):bus;
    float*l=channel(b,bus,0),*r=channel(b,bus,1),*old_l=channel(b,old,0),*old_r=channel(b,old,1);
    b->input_mask|=(1u<<bus)|(1u<<old);
    if(channels==1)right=left;
    unsigned pad_mask=b->switch_active&&b->source_solos?b->auto_solos:b->pad_mask;
    if(!b->transition && (pad_mask&(1u<<bus))){
        if(!add_plane(l,left,b->frames)||!add_plane(r,right,b->frames))
            return b->fault=MIXER_BUS_AUDIO_ERROR;
        return MIXER_BUS_OK;
    }
    for(unsigned i=0;i<b->frames;++i){
        float gate=(pad_mask&(1u<<bus))?1:0;
        if(b->transition){float before=(b->previous_pad_mask&(1u<<old))?1:0;gate=before+blend(b,i)*(gate-before);}
        float a=left[i]*gate,c=right[i]*gate;
        float wet=old==bus?1:blend(b,i),dry=1-wet;
        if(!isfinite(a)||!isfinite(c)||!isfinite(l[i]+a*wet)||!isfinite(r[i]+c*wet)||
           !isfinite(old_l[i]+a*dry)||!isfinite(old_r[i]+c*dry))return b->fault=MIXER_BUS_AUDIO_ERROR;
        l[i]+=a*wet;r[i]+=c*wet;
        if(old!=bus){old_l[i]+=a*dry;old_r[i]+=c*dry;}
    }
    return MIXER_BUS_OK;
}
static float synth_blend(const struct mixer_buses*b,unsigned frame){return b->synth_total?fminf(1.f,(float)(b->synth_position+frame+1)/b->synth_total):1;}
static unsigned track_solos(const struct mixer_buses*b){return b->switch_active?b->auto_solos:b->track_solos;}
static float solo_policy(unsigned tracks,unsigned sources,unsigned targets,unsigned synth,unsigned bit,unsigned kind,unsigned own){
 if(kind==0){unsigned all=targets|synth;return all?!!((tracks|all)&bit):tracks?!!(tracks&bit):1;}
 if(kind==1)return sources||synth?(own||!!(tracks&bit)):1; /* independent Synth */
 return synth?(own||!!(tracks&bit)):1; /* native sources retain their own prior gates */
}
static float common_gate(const struct mixer_buses*b,unsigned kind,unsigned own,unsigned destination,unsigned frame){
 if(!b||destination>8||frame>=b->frames)return 0;
 unsigned bit=1u<<(destination?destination-1:8);float t=synth_blend(b,frame),native=b->transition?blend(b,frame):1;
 float a=solo_policy(track_solos(b),b->source_solos,b->source_targets,b->synth_previous,bit,kind,own),
       z=solo_policy(track_solos(b),b->source_solos,b->source_targets,b->synth_solo,bit,kind,own);
 float now=a+t*(z-a);if(!b->transition)return now;
 a=solo_policy(b->previous_track_solos,b->previous_source_solos,b->previous_source_targets,b->synth_previous,bit,kind,own);
 z=solo_policy(b->previous_track_solos,b->previous_source_solos,b->previous_source_targets,b->synth_solo,bit,kind,own);
 float before=a+t*(z-a);return before+native*(now-before);
}
/* Synth renderer already crossfades old/new entries. Gate each endpoint
 * against its OWN Solo bank, otherwise engaging Solo also dips the selected
 * instrument by applying the same transition twice to its old entry. */
float mixer_buses_synth_gate(const struct mixer_buses*b,unsigned solo,unsigned destination,unsigned frame,unsigned previous){
 if(!b||destination>8||frame>=b->frames)return 0;
 unsigned bit=1u<<(destination?destination-1:8),mask=previous?b->synth_previous:b->synth_solo;
 float now=solo_policy(track_solos(b),b->source_solos,b->source_targets,mask,bit,1,solo!=0);
 if(!b->transition)return now;
 float old=solo_policy(b->previous_track_solos,b->previous_source_solos,b->previous_source_targets,mask,bit,1,solo!=0);
 return old+blend(b,frame)*(now-old);
}
float mixer_buses_source_gate(const struct mixer_buses*b,unsigned source,unsigned destination,unsigned frame){
 if(!b||source>=MIXER_SOURCES)return 0;
 if(!b->synth_solo&&!b->synth_previous)return 1;
 unsigned bit=1u<<source;float now=common_gate(b,2,!!(b->source_solos&bit),destination,frame);
 if(!b->transition||!!(b->source_solos&bit)==!!(b->previous_source_solos&bit))return now;
 /* The Source Solo flag itself is changing in the native transaction. */
 float old=common_gate(b,2,!!(b->previous_source_solos&bit),destination,frame);
 return old+blend(b,frame)*(now-old);
}
int mixer_buses_synth_solo(struct mixer_buses*b,unsigned current,unsigned previous,unsigned position,unsigned total){
 if(!b||b->state!=1||current>0x1ff||previous>0x1ff)return 0;
 b->synth_solo=current;b->synth_previous=previous;b->synth_position=position;b->synth_total=total;
 if(!current&&!previous)return 1;
 for(unsigned bus=0;bus<=MIXER_METER_DIRECT;++bus)for(unsigned frame=0;frame<b->frames;++frame){
  float t=synth_blend(b,frame);unsigned bit=1u<<bus;
  float now=previous?!!(track_solos(b)&bit):1,to=current?!!(track_solos(b)&bit):1;now+=t*(to-now);
  if(b->transition){float old=previous?!!(b->previous_track_solos&bit):1,end=current?!!(b->previous_track_solos&bit):1;old+=t*(end-old);now=old+blend(b,frame)*(now-old);}
  channel(b,bus,0)[frame]*=now;channel(b,bus,1)[frame]*=now;
 }
 return 1;
}
void mixer_buses_key_source(struct mixer_buses*b,const struct mixer_buses*source)
{b->key_source=source;}
enum mixer_bus_result mixer_buses_accumulate_destination(struct mixer_buses*b,unsigned destination,const float*left,const float*right){
    if(!b||b->state!=1)return MIXER_BUS_STATE;
    if(b->fault!=MIXER_BUS_OK)return b->fault;
    if(destination>MIXER_TRACKS||!left||!right)return b->fault=MIXER_BUS_INVALID;
    unsigned bus=destination?destination-1:MIXER_METER_DIRECT;float*l=channel(b,bus,0),*r=channel(b,bus,1);
    b->input_mask|=1u<<bus;
    if(!add_plane(l,left,b->frames)||!add_plane(r,right,b->frames))
        return b->fault=MIXER_BUS_AUDIO_ERROR;
    return MIXER_BUS_OK;
}
void mixer_buses_monitor(struct mixer_buses*b,unsigned channel,unsigned slot)
{
    unsigned key=channel<9&&slot<FX_CHAIN_MAX?1+channel*FX_CHAIN_MAX+slot:0;
    atomic_store_explicit(&b->monitor,key,memory_order_relaxed);
}
int mixer_buses_take_monitor(struct mixer_buses*b,struct mixer_fx_monitor*out)
{
    if(!atomic_load_explicit(&b->capture.monitor_ready,memory_order_acquire))return 0;
    *out=b->capture.monitor_packet;
    atomic_store_explicit(&b->capture.monitor_ready,0,memory_order_release);
    return 1;
}
void mixer_buses_enable_fx_automation(struct mixer_buses*b,int master)
{
    b->auto_busmask=master?1u<<8:255u;
    if(master)fx_exchange_set_automation_bus(b->fx[MIXER_TRACKS],9);
    else for(unsigned i=0;i<MIXER_TRACKS;++i)fx_exchange_set_automation_bus(b->fx[i],i+1);
}
void mixer_buses_automation(struct mixer_buses *b, const struct am_auto_mix *values)
{
    struct mixer_mix resolved[MIXER_TRACKS];unsigned solos=0;
    for(unsigned i=0;i<MIXER_TRACKS;++i){
        resolved[i]=b->base_mix[i];
        if(values[i].switch_mask&1u)resolved[i].mute=values[i].mute;
        if(values[i].switch_mask&2u)resolved[i].solo=values[i].solo;
        b->switch_active|=values[i].switch_mask!=0;
        if(resolved[i].solo)solos|=1u<<i;
    }
    b->auto_solos=solos;
    for (unsigned bus=0;bus<MIXER_TRACKS;++bus) {
        const unsigned mask=values[bus].mask;
        b->auto_gate[bus]=b->source_targets?resolved[bus].solo||!!(b->source_targets&(1u<<bus)):!solos||resolved[bus].solo;
        if (!mask&&!values[bus].switch_mask) continue;
        struct mixer_mix mix=resolved[bus];
        if (mask&(1u<<AM_AUTO_LEVEL)) mix.level_db=values[bus].value[AM_AUTO_LEVEL];
        if (mask&(1u<<AM_AUTO_PAN)) mix.pan=values[bus].value[AM_AUTO_PAN];
        gains(b->auto_gain[bus],&mix,!mix.mute||mix.solo);
        b->automation|=1u<<bus;
    }
}

static int process(struct mixer_buses*b,unsigned bus,unsigned fx)
{
    unsigned bypass=b->chain_bypass[fx];
    if((b->auto_busmask&(1u<<fx))&&pt_arr_auto_target_values&&am_arrange_playback_automation_position){
        uint64_t epoch;long double tick;struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
        if(am_arrange_playback_automation_position(&epoch,&tick)){
            unsigned n=pt_arr_auto_target_values(epoch,AM_AUTO_MIX_SWITCH,fx+1,tick,values);
            for(unsigned i=0;i<n;++i)if(values[i].parameter==2)bypass=values[i].value>=.5f;
        }
    }
    float*l=channel(b,bus,0),*r=channel(b,bus,1);
    /* MIX-OPT3: avoid PCM conversion for stable empty FX. */
    unsigned key=atomic_load_explicit(&b->monitor,memory_order_relaxed);
    int monitored=key&&((key-1)/FX_CHAIN_MAX)==fx;

    if(!key)b->monitor_key=0;

    if(bypass)fx_exchange_bypass_audio(b->fx[fx]);
    else if(b->fx[fx]&&
       (monitored||!fx_exchange_empty_audio(b->fx[fx]))){
        /* Even a zero input can produce tails or autonomous plugin output. */
        b->input_mask|=1u<<bus;
        for(unsigned i=0;i<b->frames;++i){b->scratch[i*2]=l[i];b->scratch[i*2+1]=r[i];}
        const struct mixer_buses*source=b->key_source?b->key_source:b;
        const float*keys[FX_SIDECHAIN_KEYS]={0};
        if(source->frames==b->frames&&(source==b||source->state==2))
            for(unsigned i=0;i<FX_SIDECHAIN_KEYS;++i)keys[i]=source->keys+(size_t)i*source->max_frames;
#ifdef MPC_AUDIO_DSP_PROFILE
        unsigned previous_fx_scope=am_fx_profile_scope?am_fx_profile_scope(fx+1):0;
#endif
        if(monitored){
            unsigned slot=(key-1)%FX_CHAIN_MAX;
            if(key!=b->monitor_key){
                b->monitor_key=key;b->capture.monitor_frames=0;
                b->capture.collecting.processor_id=0;memset(b->capture.collecting.band_reduction_db,0,sizeof b->capture.collecting.band_reduction_db);
                b->capture.collecting.input_peak=b->capture.collecting.output_peak=b->capture.collecting.key_peak=0;
                b->capture.collecting.gain_reduction_db=0;
                b->capture.collecting.channel=fx;b->capture.collecting.slot=slot;
            }
            b->capture.monitor_detector=NULL;
            b->capture.monitor_offset=0;
            if(slot<b->config[fx].count){
                const struct fx_stage*stage=b->config[fx].stage+slot;
                if(stage->kind==FX_STAGE_SIDECHAIN){
                    unsigned detector=(unsigned)fx_sidechain_value(0,stage->parameter[0]);
                    if(detector)b->capture.monitor_detector=keys[detector-1];
                }
            }
            if(slot>=b->config[fx].count){
                monitor_stage(&b->capture,b->scratch,b->frames,0,1);
                fx_exchange_process_keyed(b->fx[fx],b->scratch,b->frames,0,NULL,NULL,keys);
                monitor_stage(&b->capture,b->scratch,b->frames,1,1);
            }else fx_exchange_process_keyed(b->fx[fx],b->scratch,b->frames,slot,monitor_stage,&b->capture,keys);
        }else{
            if(!key)b->monitor_key=0;
            fx_exchange_process_keyed(b->fx[fx],b->scratch,b->frames,0,NULL,NULL,keys);
        }
#ifdef MPC_AUDIO_DSP_PROFILE
        if(am_fx_profile_scope)am_fx_profile_scope(previous_fx_scope);
#endif
        for(unsigned i=0;i<b->frames;++i){l[i]=b->scratch[i*2];r[i]=b->scratch[i*2+1];}
    }
    /* MIX-OPT4: begin cleared this bus and no producer or FX touched it.
     * Keep all FX/state transitions above; skip only proven zero PCM work. */
    if(bus<MIXER_TRACKS&&!(b->input_mask&(1u<<bus)))return 1;
    /* MIX-OPT5: fixed gains are a block property. Unity leaves PCM intact,
     * so one finite-input check suffices; ramps retain the original path. */
    if(fx<MIXER_TRACKS&&((b->automation|b->previous_automation)&(1u<<fx))){
        const unsigned bit=1u<<fx;
        const float *from=(b->previous_automation&bit)?b->previous_auto_gain[fx]:b->gain[fx];
        const float *to=(b->automation&bit)?b->auto_gain[fx]:b->gain[fx];
        for(unsigned i=0;i<b->frames;++i){
            const float t=(float)(i+1)/b->frames;
            l[i]*=from[0]+t*(to[0]-from[0]);
            r[i]*=from[1]+t*(to[1]-from[1]);
            if(!isfinite(l[i])||!isfinite(r[i]))return 0;
        }
        return 1;
    }
    if(!b->transition){
        const float gain_l=b->gain[fx][0],gain_r=b->gain[fx][1];
        if(gain_l==1.f&&gain_r==1.f)return finite_stereo(l,r,b->frames);
        for(unsigned i=0;i<b->frames;++i){
            if(!isfinite(l[i])||!isfinite(r[i]))return 0;
            l[i]*=gain_l;r[i]*=gain_r;
            if(!isfinite(l[i])||!isfinite(r[i]))return 0;
        }
        return 1;
    }
    for(unsigned i=0;i<b->frames;++i){
        if(!isfinite(l[i])||!isfinite(r[i]))return 0;
        float wet=blend(b,i);
        l[i]*=b->transition?b->previous_gain[fx][0]+wet*(b->gain[fx][0]-b->previous_gain[fx][0]):b->gain[fx][0];
        r[i]*=b->transition?b->previous_gain[fx][1]+wet*(b->gain[fx][1]-b->previous_gain[fx][1]):b->gain[fx][1];
        if(!isfinite(l[i])||!isfinite(r[i]))return 0;
    }
    return 1;
}
enum mixer_bus_result mixer_buses_finish(struct mixer_buses*b,struct mixer_meters*meters,uint64_t epoch)
{
    if(!b||b->state!=1)return MIXER_BUS_STATE;
    if(meters&&!epoch)b->fault=MIXER_BUS_INVALID;
    b->return_mask=0;
    if(b->fault==MIXER_BUS_OK){
        /* Snapshot the detector before any track FX, send, fader or gate.
         * All tracks can key each other without an audio dependency cycle. */
        for(unsigned i=0;i<FX_SIDECHAIN_KEYS;++i){
            float *key=b->keys+(size_t)i*b->max_frames;
            const float *l=channel(b,i,0),*r=channel(b,i,1);
            if(!(b->input_mask&(1u<<i)))memset(key,0,b->frames*sizeof(float));
            else snapshot_key(key,l,r,b->frames);
        }
        for(unsigned n=0;n<MIXER_TRACKS;++n){
            unsigned i=b->order[n];
            if(b->return_mask&(1u<<i)){
                b->input_mask|=1u<<i;
                float peak=0;
                for(unsigned ch=0;ch<2;++ch){
                    float*input=channel(b,i,ch);
                    const float*returns=b->returns+(size_t)(2*i+ch)*b->max_frames;
                    for(unsigned frame=0;frame<b->frames;++frame){
                        float value=returns[frame];
                        peak=fmaxf(peak,fabsf(value));
                        input[frame]+=value;
                    }
                }
                b->return_peak[i]=peak;
            }
            if(!process(b,i,i)){b->fault=MIXER_BUS_AUDIO_ERROR;break;}
            unsigned destination=b->send_to[i];
            if(destination&&(b->send[i]||(b->transition&&b->previous_send[i]))){
                unsigned bit=1u<<(destination-1);
                for(unsigned ch=0;ch<2;++ch){
                    const float*source=channel(b,i,ch);
                    float*target=b->returns+(size_t)(2*(destination-1)+ch)*b->max_frames;
                    if(!(b->return_mask&bit))memset(target,0,b->frames*sizeof(float));
                    for(unsigned frame=0;frame<b->frames;++frame){
                        float level=b->transition?b->previous_send[i]+blend(b,frame)*(b->send[i]-b->previous_send[i]):b->send[i];
                        target[frame]+=source[frame]*level;
                    }
                }
                b->return_mask|=bit;
            }
            /* A solo gates only the track output to Master. The post-fader
             * send stays available to a soloed destination, including through
             * intermediate tracks. Explicit Mute still cuts the send. */
            if(b->synth_solo||b->synth_previous){for(unsigned frame=0;frame<b->frames;++frame){float gate=common_gate(b,0,0,i+1,frame);channel(b,i,0)[frame]*=gate;channel(b,i,1)[frame]*=gate;}continue;}
            float gate=b->switch_active?b->auto_gate[i]:b->output_gate[i];
            float before=b->previous_switch_active?b->previous_auto_gate[i]:b->transition?b->previous_output_gate[i]:b->output_gate[i];
            if(gate==1&&before==1)continue;
            for(unsigned ch=0;ch<2;++ch){
                float *output=channel(b,i,ch);
                if(gate==0&&before==0)memset(output,0,b->frames*sizeof(float));
                else for(unsigned frame=0;frame<b->frames;++frame)
                    output[frame]*=before+(b->switch_active||b->previous_switch_active?(float)(frame+1)/b->frames:blend(b,frame))*(gate-before);
            }
        }
        /* Direct is already zero when no producer touched it. */
        if(b->input_mask&(1u<<MIXER_METER_DIRECT))
        for(unsigned ch=0;ch<2;++ch){float*direct=channel(b,MIXER_METER_DIRECT,ch);
            for(unsigned i=0;i<b->frames;++i){if(b->synth_solo||b->synth_previous){direct[i]*=common_gate(b,0,0,0,i);continue;}float gate=b->switch_active?(b->source_targets?!!(b->source_targets&(1u<<8)):!b->auto_solos):b->solo?0:1;
                if(b->transition){float before=b->previous_solo?0:1;gate=before+blend(b,i)*(gate-before);}
                direct[i]*=gate;}}
    }
    if(b->fault==MIXER_BUS_OK){
        for(unsigned ch=0;ch<2;++ch){float*out=channel(b,MIXER_METER_MASTER,ch);
            for(unsigned bus=0;bus<=MIXER_METER_DIRECT;++bus){const float*in=channel(b,bus,ch);
                if(!(b->input_mask&(1u<<bus)))continue;
                if(!add_plane(out,in,b->frames))b->fault=MIXER_BUS_AUDIO_ERROR;
            }
        }
        if(!process(b,MIXER_METER_MASTER,8))b->fault=MIXER_BUS_AUDIO_ERROR;
    }
    struct mixer_meter_input taps[MIXER_METER_BUSES]={0};
    if(b->fault==MIXER_BUS_OK){
        /* Keep valid silence and meter decay without scanning empty PCM.
         * process() marks FX (including autonomous output) and return paths
         * above. Master is summed directly, independently of input_mask. */
        for(unsigned bus=0;bus<MIXER_METER_BUSES;++bus){
            taps[bus].channels=2;
            taps[bus].clear=bus!=MIXER_METER_MASTER&&!(b->input_mask&(1u<<bus));
            taps[bus].channel[0]=channel(b,bus,0);
            taps[bus].channel[1]=channel(b,bus,1);
        }
        b->state=2;b->key_frames=b->frames;
        if(b->transition){
            b->ramp_position+=b->frames;
            if(b->ramp_position>=b->ramp_total){int ready=1;
                for(unsigned i=0;i<9;++i)if(fx_exchange_transitioning_audio(b->fx[i]))ready=0;
                if(ready){b->transition=0;atomic_store_explicit(&b->applied_revision,b->target_revision,memory_order_release);}}
        }
    }else {memset(b->pcm,0,(size_t)b->max_frames*20*sizeof(float));b->state=3;b->key_frames=0;}
    /* Failure publishes unavailable taps, not stale peaks from a former block.
     * A full queue is telemetry backpressure only, never an audio error. */
    if(meters&&epoch)mixer_meters_push_returns(meters,epoch,b->frames,taps,b->state==2?b->return_mask:0,b->return_peak);
    return b->fault;
}
int mixer_buses_view(const struct mixer_buses*b,unsigned bus,struct mixer_pcm_view*out)
{
    if(!b||!out||b->state!=2||bus>=MIXER_METER_BUSES)return 0;
    out->channel[0]=channel(b,bus,0);out->channel[1]=channel(b,bus,1);out->frames=b->frames;return 1;
}
uint32_t mixer_buses_return_peaks(const struct mixer_buses*b,float out[MIXER_TRACKS])
{
    if(!b||b->state!=2)return 0;
    memcpy(out,b->return_peak,sizeof(b->return_peak));
    return b->return_mask;
}
size_t mixer_buses_pcm_bytes(const struct mixer_buses*b){return b?(size_t)b->max_frames*(22+FX_SIDECHAIN_KEYS+2*MIXER_TRACKS)*sizeof(float):0;}
struct mixer_bus_update*mixer_buses_update_prepare_delta(const struct mixer_project*p,uint64_t part,double rate,
    uint64_t revision,const struct fx_backend*backend,const struct fx_chain_config previous[9],enum mixer_bus_result*error)
{
    result(error,MIXER_BUS_INVALID);
    if(!revision||!mixer_project_valid(p)||!isfinite(rate)||rate<8000||rate>192000)return NULL;
    struct mixer_mix mix[MIXER_TRACKS];mixer_scene_resolve(p,part,mix);
    struct mixer_bus_update*u=calloc(1,sizeof(*u));if(!u){result(error,MIXER_BUS_RESOURCE);return NULL;}
    u->revision=revision;u->rate=rate;memcpy(u->output,p->output,sizeof(u->output));
    memcpy(u->send_to,p->send_to,sizeof(u->send_to));
    mixer_send_order(u->send_to,u->order);
    for(unsigned i=0;i<MIXER_TRACKS;++i)u->send[i]=mix[i].send;
    for(unsigned i=0;i<8;++i)if(mix[i].solo){u->solo=1;u->track_solos|=1u<<i;}
    unsigned source_solo=source_solo_destinations(p);u->source_targets=source_solo;u->source_solos=source_solo_inputs(p);
    u->pad_mask=source_solo?0:0x1ff;
    if(source_solo){for(unsigned i=0;i<8;++i)if(mix[i].solo)u->pad_mask|=1u<<i;u->solo=!(source_solo&(1u<<8));}
    for(unsigned i=0;i<9;++i){const struct mixer_channel*c=i<8?p->track+i:&p->master;
        const struct mixer_mix*m=i<8?mix+i:&p->master.mix;
        if(i==8&&m->send){result(error,MIXER_BUS_UNSUPPORTED);goto fail;}
        if(!fx_chain_valid(&c->fx,rate))goto fail;
        if(i<MIXER_TRACKS)u->base_mix[i]=*m;
        gains(u->gain[i],m,i==MIXER_TRACKS||!m->mute||m->solo);
        if(i<MIXER_TRACKS)u->output_gate[i]=source_solo?m->solo||(source_solo&(1u<<i)):!u->solo||m->solo;
        u->chain_bypass[i]=c->fx_bypass;u->config[i]=c->fx;
        if(!previous||!same_fx(previous+i,u->config+i)){
            u->fx[i]=fx_program_prepare_delta(u->config+i,rate,backend,previous?previous+i:NULL);
            if(!u->fx[i]){result(error,MIXER_BUS_FX_ERROR);goto fail;}
        }
    }
    result(error,MIXER_BUS_OK);return u;
fail:mixer_buses_update_destroy(u);return NULL;
}
struct mixer_bus_update*mixer_buses_update_prepare(const struct mixer_project*p,uint64_t part,double rate,
    uint64_t revision,const struct fx_backend*backend,enum mixer_bus_result*error)
{return mixer_buses_update_prepare_delta(p,part,rate,revision,backend,NULL,error);}
void mixer_buses_update_flush(struct mixer_bus_update*u){if(u)u->flush=1;}
void mixer_buses_update_destroy(struct mixer_bus_update*u)
{
    if(u){for(unsigned i=0;i<9;++i)fx_program_destroy(u->fx[i]);free(u);}
}
enum mixer_bus_result mixer_buses_publish(struct mixer_buses*b,struct mixer_bus_update*u)
{
    if(!b||!u||u->rate!=b->rate||(!u->flush&&u->revision<=atomic_load_explicit(&b->applied_revision,memory_order_acquire)))return MIXER_BUS_INVALID;
    struct mixer_bus_update*expected=NULL;
    return atomic_compare_exchange_strong_explicit(&b->pending,&expected,u,memory_order_release,memory_order_relaxed)?MIXER_BUS_OK:MIXER_BUS_STATE;
}
void mixer_buses_collect(struct mixer_buses*b)
{
    if(!b)return;
    mixer_buses_update_destroy(atomic_exchange_explicit(&b->retired,NULL,memory_order_acquire));
    for(unsigned i=0;i<9;++i)fx_exchange_collect(b->fx[i]);
}
uint64_t mixer_buses_applied_revision(const struct mixer_buses*b)
{
    return b?atomic_load_explicit(&b->applied_revision,memory_order_acquire):0;
}
int mixer_buses_ready_audio(const struct mixer_buses*b)
{
    if(!b||b->transition||atomic_load_explicit(&b->pending,memory_order_acquire)||atomic_load_explicit(&b->retired,memory_order_acquire))return 0;
    for(unsigned i=0;i<9;++i)if(!fx_exchange_ready_audio(b->fx[i]))return 0;
    return 1;
}

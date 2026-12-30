#include "fx_chain.h"
#include "fx_slot_profile.h"
#include "fx_own.h"
#include "fx_addon.h"
#include "external_plugin_runtime.h"
#include "arrange_playback_live.h"
#include "fx_automation.h"
#include "synth_automation.h"
#include <limits.h>
#pragma weak pt_arr_auto_target_values
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct sidechain {
    unsigned source;
    float threshold,slope,attack,release,mix,gain;
};
struct fx_instance {
    unsigned kind,bypass;
    struct fx_eq eq;struct sidechain duck;
    void *native,*own,*external;const void *external_snapshot;
    unsigned automated_count;
    struct am_auto_plugin_value automated[AM_AUTO_PLUGIN_LANES];
};
struct fx_program { unsigned delta,reuse,automation_bus,automation_offline;uint64_t automation_synth; struct fx_chain_config config; unsigned count; double rate; struct fx_backend backend; struct fx_instance stage[FX_CHAIN_MAX]; };
struct fx_exchange {
    _Atomic(struct fx_program*) pending,retired;
    struct fx_program *active,*fading;
    unsigned fade_left,fade_total,stage_fade,automation_bus;
    float old_buffer[512];
};
float fx_sidechain_value(unsigned index,float value)
{
    switch(index){
    case 0:return fminf(8,floorf(value*9));
    case 1:return -60+60*value;
    case 2:return 1+19*value;
    case 3:return .2f*powf(500,value);
    case 4:return 10*powf(100,value);
    default:return 100*value;
    }
}
static void sidechain_init(struct sidechain*d,const float*p,double rate)
{
    d->source=(unsigned)fx_sidechain_value(0,p[0]);
    d->threshold=powf(10,fx_sidechain_value(1,p[1])*.05f);
    d->slope=1/fx_sidechain_value(2,p[2])-1;
    d->attack=expf(-1000.f/((float)rate*fx_sidechain_value(3,p[3])));
    d->release=expf(-1000.f/((float)rate*fx_sidechain_value(4,p[4])));
    d->mix=p[5];d->gain=1;
}
static float sidechain_process(struct sidechain*d,float*pcm,size_t frames,const float*key,int monitored)
{
    float minimum=1;
    for(size_t i=0;i<frames;++i){
        float desired=key&&key[i]>d->threshold?powf(key[i]/d->threshold,d->slope):1;
        float smoothing=desired<d->gain?d->attack:d->release;
        d->gain=desired+smoothing*(d->gain-desired);
        float gain=1+d->mix*(d->gain-1);
        pcm[i*2]*=gain;pcm[i*2+1]*=gain;
        if(monitored&&gain<minimum)minimum=gain;
    }
    return minimum;
}
static int stage_valid(const struct fx_stage *s,double rate)
{
    if(!s||s->bypass>1)return 0;
    if(s->kind==FX_STAGE_EMPTY)return !s->bypass&&!s->native_id&&!s->external_state;
    if(s->kind==FX_STAGE_EQ)return fx_eq_valid(&s->eq,rate);
    if(s->kind==FX_STAGE_EXTERNAL)return AM_EXTERNAL_ID(s->native_id)&&s->external_state&&
        (!am_external_snapshot_is_instrument||!am_external_snapshot_is_instrument(s->external_state))&&
        (!am_external_snapshot_valid||(am_external_snapshot_valid(s->external_state)&&
          am_external_snapshot_id(s->external_state)==s->native_id));
    if(s->kind!=FX_STAGE_NATIVE&&(s->kind!=FX_STAGE_SIDECHAIN||s->native_id!=FX_SIDECHAIN_ID))return 0;
    for(unsigned i=0;i<FX_CHAIN_PARAMETERS;++i)
        if(!isfinite(s->parameter[i])||s->parameter[i]<0||s->parameter[i]>1)return 0;
    return 1;
}
int fx_chain_valid(const struct fx_chain_config *c,double rate)
{
    if(!c||c->count>FX_CHAIN_MAX||!isfinite(rate)||rate<8000||rate>192000)return 0;
    for(unsigned i=0;i<c->count;++i)if(!stage_valid(&c->stage[i],rate))return 0;
    return 1;
}
enum fx_result fx_chain_add(struct fx_chain_config *c,const struct fx_stage *s,double rate)
{
    if(!fx_chain_valid(c,rate)||!stage_valid(s,rate))return FX_INVALID;
    if(c->count==FX_CHAIN_MAX)return FX_FULL;
    /* Copy first: s may alias a slot within c. */
    struct fx_stage copy=*s;c->stage[c->count++]=copy;return FX_OK;
}
enum fx_result fx_chain_replace(struct fx_chain_config *c,unsigned n,const struct fx_stage *s,double rate)
{
    if(!fx_chain_valid(c,rate)||n>=c->count||!stage_valid(s,rate))return FX_INVALID;
    c->stage[n]=*s;return FX_OK;
}
enum fx_result fx_chain_remove(struct fx_chain_config *c,unsigned n)
{
    if(!c||c->count>FX_CHAIN_MAX||n>=c->count)return FX_INVALID;
    memmove(c->stage+n,c->stage+n+1,(c->count-n-1)*sizeof(*c->stage));
    memset(&c->stage[--c->count],0,sizeof(*c->stage));return FX_OK;
}
enum fx_result fx_chain_move(struct fx_chain_config *c,unsigned from,unsigned to)
{
    if(!c||c->count>FX_CHAIN_MAX||from>=c->count||to>=c->count)return FX_INVALID;
    struct fx_stage copy=c->stage[from];
    if(from<to)memmove(c->stage+from,c->stage+from+1,(to-from)*sizeof(*c->stage));
    else if(from>to)memmove(c->stage+to+1,c->stage+to,(from-to)*sizeof(*c->stage));
    c->stage[to]=copy;return FX_OK;
}
struct fx_program *fx_program_prepare(const struct fx_chain_config *c,double rate,const struct fx_backend *backend)
{
    if(!fx_chain_valid(c,rate))return NULL;
    struct fx_program *p=calloc(1,sizeof(*p));if(!p)return NULL;
    p->config=*c;p->rate=rate;if(backend)p->backend=*backend;
    for(unsigned i=0;i<c->count;++i){const struct fx_stage *s=&c->stage[i];struct fx_instance *t=&p->stage[i];
        t->kind=s->kind;t->bypass=s->bypass;p->count=i+1;
        if(s->kind==FX_STAGE_EMPTY)continue;
        if(s->kind==FX_STAGE_EQ){struct fx_eq_config config=s->eq;config.bypass|=s->bypass;
            if(!fx_eq_init(&t->eq,rate,&config))goto fail;}
        else if(s->kind==FX_STAGE_SIDECHAIN)sidechain_init(&t->duck,s->parameter,rate);
        else if(s->kind==FX_STAGE_EXTERNAL){
            if(!am_external_fx_create||!am_external_snapshot_resolve)goto fail;
            t->external_snapshot=am_external_snapshot_resolve(s->external_state);
            t->external=am_external_fx_create(s->external_state,rate,backend);if(!t->external)goto fail;
        }
        else if(fx_own_is(s->native_id)&&fx_own_retired(s->native_id))t->kind=0; /* r32: removed effect, audio passes through */
        else if(fx_own_is(s->native_id)||FX_ADDON_ID(s->native_id)){t->own=fx_own_create(s->native_id,rate,s->parameter);if(!t->own)goto fail;}
        else {if(!backend||!backend->create||!backend->destroy||!backend->process)goto fail;
            t->native=backend->create(backend->user,s->native_id,rate,s->parameter);if(!t->native)goto fail;}
    }
    return p;
fail:fx_program_destroy(p);return NULL;
}
/* A parameter packet prepares only changed processors. Unchanged slots and
 * smoothly updated EQ/own DSP retain their live state on the audio owner. */
struct fx_program *fx_program_prepare_delta(const struct fx_chain_config*c,double rate,
    const struct fx_backend*backend,const struct fx_chain_config*previous)
{
    if(!previous||!fx_chain_valid(c,rate)||!fx_chain_valid(previous,rate)||c->count!=previous->count)
        return fx_program_prepare(c,rate,backend);
    for(unsigned i=0;i<c->count;++i)
        if(c->stage[i].kind!=previous->stage[i].kind||c->stage[i].native_id!=previous->stage[i].native_id)
            return fx_program_prepare(c,rate,backend);
    struct fx_program*p=calloc(1,sizeof(*p));if(!p)return NULL;
    p->delta=1;p->config=*c;p->rate=rate;p->count=c->count;if(backend)p->backend=*backend;
    for(unsigned i=0;i<c->count;++i){
        const struct fx_stage*a=previous->stage+i,*b=c->stage+i;
        if(b->kind==FX_STAGE_EXTERNAL&&am_external_snapshot_same_base&&
           am_external_snapshot_same_base(a->external_state,b->external_state)){
            p->reuse|=1u<<i;p->stage[i].external_snapshot=am_external_snapshot_resolve(b->external_state);
            continue;
        }
        if(b->kind==FX_STAGE_EQ||(b->kind!=FX_STAGE_EXTERNAL&&a->bypass==b->bypass&&
           (!memcmp(a->parameter,b->parameter,sizeof(a->parameter))||
            (b->kind==FX_STAGE_NATIVE&&fx_own_can_update(b->native_id,a->parameter,b->parameter))))){
            p->reuse|=1u<<i;
        }else{
            struct fx_chain_config one={.count=1,.stage={*b}};
            struct fx_program*prepared=fx_program_prepare(&one,rate,backend);
            if(!prepared){fx_program_destroy(p);return NULL;}
            p->stage[i]=prepared->stage[0];prepared->count=0;fx_program_destroy(prepared);
        }
    }
    return p;
}
static int adopt_delta(struct fx_program*p,struct fx_program*old)
{
    int fading=0;
    for(unsigned i=0;i<p->count;++i){
        if(!(p->reuse&(1u<<i))){fading=1;continue;}
        const void*external_snapshot=p->stage[i].external_snapshot;
        p->stage[i]=old->stage[i];memset(old->stage+i,0,sizeof(old->stage[i]));
        const struct fx_stage*s=p->config.stage+i;
        if(p->stage[i].automated_count)p->stage[i].automated_count=UINT_MAX;
        if(s->kind==FX_STAGE_EXTERNAL){p->stage[i].bypass=s->bypass;p->stage[i].external_snapshot=external_snapshot;
            if(am_external_fx_update_audio)am_external_fx_update_audio(p->stage[i].external,external_snapshot);}
        if(s->kind==FX_STAGE_EQ){struct fx_eq_config c=s->eq;c.bypass|=s->bypass;fx_eq_update(&p->stage[i].eq,&c);}
        else if(p->stage[i].own&&memcmp(s->parameter,old->config.stage[i].parameter,sizeof(s->parameter)))
            fx_own_update(p->stage[i].own,s->parameter);
    }
    p->delta=0;return fading;
}
void fx_program_destroy(struct fx_program *p)
{
    if(!p)return;
    for(unsigned i=0;i<p->count;++i){if(p->stage[i].external){if(am_external_fx_destroy)am_external_fx_destroy(p->stage[i].external);}else if(p->stage[i].own)fx_own_destroy(p->stage[i].own);else if(p->stage[i].native)p->backend.destroy(p->backend.user,p->stage[i].native);}
    free(p);
}
static void apply_automation(struct fx_program*p,struct fx_instance*s)
{
    if(!p->automation_bus&&!p->automation_synth)return;
    const unsigned slot=(unsigned)(s-p->stage);
    const struct fx_stage*base=p->config.stage+slot;
    struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
    uint64_t epoch;long double tick;
    unsigned count=0,bypass=base->bypass;
    if(!p->automation_offline&&pt_arr_auto_target_values&&am_arrange_playback_automation_position&&
       am_arrange_playback_automation_position(&epoch,&tick)){
        if(p->automation_bus){
            unsigned n=pt_arr_auto_target_values(epoch,AM_AUTO_FX_SWITCH,am_auto_fx_address(p->automation_bus,slot,fx_auto_effect(base)),tick,values);
            for(unsigned i=0;i<n;++i)if(values[i].parameter==0)bypass=values[i].value>=.5f;
        }
        unsigned found=pt_arr_auto_target_values(epoch,p->automation_synth?AM_AUTO_SYNTH_FX:AM_AUTO_BUILTIN_FX,
            p->automation_synth?p->automation_synth:am_auto_fx_address(p->automation_bus,slot,fx_auto_effect(base)),tick,values);
        for(unsigned i=0;i<found;++i){
            unsigned field=values[i].parameter;
            if(p->automation_synth&&!am_synth_fx_field(base,slot,values[i].parameter,&field))continue;
            if(fx_auto_parameter(base,field)){values[i].parameter=field;values[count++]=values[i];}
        }
    }
    unsigned bypass_changed=s->bypass!=bypass;s->bypass=bypass;
    if(!bypass_changed&&s->automated_count==count&&(!count||!memcmp(s->automated,values,count*sizeof *values)))return;
    if(s->kind==FX_STAGE_EQ){
        struct fx_eq_config eq=base->eq;eq.bypass|=bypass;
        for(unsigned i=0;i<count;++i)fx_auto_eq_set(&eq,values[i].parameter,values[i].value,p->rate);
        if(!fx_eq_update(&s->eq,&eq))return;
    }else if(s->own||s->kind==FX_STAGE_SIDECHAIN){
        float parameters[FX_CHAIN_PARAMETERS];
        memcpy(parameters,base->parameter,sizeof parameters);
        for(unsigned i=0;i<count;++i)parameters[values[i].parameter]=values[i].value;
        if(s->kind==FX_STAGE_SIDECHAIN){
            float gain=s->duck.gain;
            sidechain_init(&s->duck,parameters,p->rate);
            s->duck.gain=gain;
        }else fx_own_update(s->own,parameters);
    }
    if(count)memcpy(s->automated,values,count*sizeof *values);
    s->automated_count=count;
}
static float instance_process_impl(struct fx_program*p,struct fx_instance*s,float*samples,size_t frames,
                              const float*const*keys,size_t offset,int monitored)
{
    if(!s->kind)return 1;
    apply_automation(p,s);
    if(s->kind==FX_STAGE_EQ){fx_eq_process(&s->eq,samples,frames);return 1;}
    if(s->bypass){
        /* Author screens may queue audio-side changes even while bypassed. */
        if(s->external&&am_external_fx_process){float scratch[512];size_t at=0;
            while(at<frames){size_t n=frames-at;if(n>256)n=256;
                memcpy(scratch,samples+at*2,n*2*sizeof(float));am_external_fx_process(s->external,scratch,n);at+=n;}}
        return 1;
    }
    if(s->kind==FX_STAGE_SIDECHAIN){unsigned source=s->duck.source;
        const float*key=keys&&source?keys[source-1]:NULL;
        return sidechain_process(&s->duck,samples,frames,key?key+offset:NULL,monitored);
    }
    if(s->own)return fx_own_process(s->own,samples,frames);
    if(s->external){if(am_external_fx_process)am_external_fx_process(s->external,samples,frames);return 1;}
    p->backend.process(p->backend.user,s->native,samples,frames);return 1;
}
/* FX-OPT1: observation only. EQ bypass still advances filter state. */
static float instance_process(struct fx_program*p,struct fx_instance*s,float*samples,size_t frames,
                              const float*const*keys,size_t offset,int monitored)
{
#ifdef MPC_AUDIO_DSP_PROFILE
    unsigned silent=0;
    uint64_t start=0;
    if(s->kind&&(s->kind==FX_STAGE_EQ||!s->bypass||(s->external&&am_external_fx_process))&&am_fx_profile_begin&&am_fx_profile_end)
        start=am_fx_profile_begin(samples,frames,&silent);
#endif
    float gain=instance_process_impl(p,s,samples,frames,keys,offset,monitored);
#ifdef MPC_AUDIO_DSP_PROFILE
    if(start){
        unsigned slot=(unsigned)(s-p->stage);
        unsigned bypass=s->kind==FX_STAGE_EQ?(p->config.stage[slot].bypass||p->config.stage[slot].eq.bypass):s->bypass;
        am_fx_profile_end(slot,s->kind|(bypass?AM_FX_PROFILE_BYPASS:0),s->kind==FX_STAGE_EQ?0:p->config.stage[slot].native_id,
                          frames,silent,start);
    }
#endif
    return gain;
}
static void program_process(struct fx_program*p,float*samples,size_t frames,unsigned slot,fx_stage_tap tap,void*user,
                            const float*const*keys,size_t offset)
{
    if(!p||!samples)return;
    for(unsigned i=0;i<p->count;++i){int monitored=tap&&i==slot;
        if(monitored)tap(user,samples,frames,0,1);
        float gain=instance_process(p,p->stage+i,samples,frames,keys,offset,monitored);
        if(monitored)tap(user,samples,frames,1,gain);
    }
}
/* Crossfade the changed slot from the same input, then run downstream DSP
 * once. Delay tails/oscillator phases in every unaffected slot stay alive. */
static void transition_stages(struct fx_exchange*e,float*out,size_t n,unsigned slot,fx_stage_tap tap,void*user,
                              const float*const*keys,size_t offset)
{
    for(unsigned i=0;i<e->active->count;++i){int monitored=tap&&i==slot;
        if(monitored)tap(user,out,n,0,1);
        if(e->fading->stage[i].kind){
            memcpy(e->old_buffer,out,n*2*sizeof(float));
            instance_process(e->fading,e->fading->stage+i,e->old_buffer,n,keys,offset,0);
        }
        float gain=instance_process(e->active,e->active->stage+i,out,n,keys,offset,monitored);
        if(e->fading->stage[i].kind)for(size_t f=0;f<n;++f){
            float wet=1.f-(float)(e->fade_left-f-1)/e->fade_total;
            for(unsigned c=0;c<2;++c){size_t k=f*2+c;out[k]=e->old_buffer[k]+wet*(out[k]-e->old_buffer[k]);}
        }
        if(monitored)tap(user,out,n,1,gain);
    }
}
void fx_program_set_synth_automation(struct fx_program*p,uint64_t id){if(p)p->automation_synth=id;}
void fx_program_process_synth(struct fx_program*p,float*samples,size_t frames,int offline){
    fx_program_process_synth_keyed(p,samples,frames,offline,NULL);
}
void fx_program_process_synth_keyed(struct fx_program*p,float*samples,size_t frames,int offline,const float*const keys[FX_SIDECHAIN_KEYS]){
    if(!p)return;
    p->automation_offline=offline!=0;program_process(p,samples,frames,0,NULL,NULL,keys,0);p->automation_offline=0;
}
void fx_program_monitor_synth(struct fx_program*p,float*pcm,size_t n,const float*const*keys,unsigned slot,fx_stage_tap tap,void*user){
    program_process(p,pcm,n,slot,tap,user,keys,0);
}
void fx_program_process(struct fx_program *p,float *samples,size_t frames)
{
    program_process(p,samples,frames,0,NULL,NULL,NULL,0);
}
struct fx_exchange *fx_exchange_create(void)
{
    struct fx_exchange *e=calloc(1,sizeof(*e));if(!e)return NULL;
    atomic_init(&e->pending,NULL);atomic_init(&e->retired,NULL);
    if(!atomic_is_lock_free(&e->pending)||!atomic_is_lock_free(&e->retired)){free(e);return NULL;}
    return e;
}
void fx_exchange_set_automation_bus(struct fx_exchange*e,unsigned bus)
{
    if(e)e->automation_bus=bus;
}
enum fx_result fx_exchange_publish(struct fx_exchange *e,struct fx_program *p)
{
    if(!e||!p)return FX_INVALID;
    struct fx_program *expected=NULL;
    return atomic_compare_exchange_strong_explicit(&e->pending,&expected,p,memory_order_release,memory_order_relaxed)?FX_OK:FX_BUSY;
}
int fx_exchange_seed(struct fx_exchange*e,struct fx_program*p)
{
    if(!e||e->active||e->fading||e->fade_left||atomic_load(&e->pending)||atomic_load(&e->retired))return 0;
    e->active=p;return 1;
}
int fx_exchange_ready_audio(const struct fx_exchange*e)
{
    return e&&!e->fade_left&&!atomic_load_explicit(&e->pending,memory_order_acquire)&&
        !atomic_load_explicit(&e->retired,memory_order_acquire);
}
int fx_exchange_transitioning_audio(const struct fx_exchange*e)
{
    return e&&(e->fade_left||atomic_load_explicit(&e->pending,memory_order_acquire));
}
void fx_exchange_collect(struct fx_exchange *e)
{
    if(e)fx_program_destroy(atomic_exchange_explicit(&e->retired,NULL,memory_order_acquire));
}
/* A bypassed bus is dry, but its graph must still acknowledge updates.
 * No processing or destruction on this path. The retired slot is collected
 * by the control owner just like a completed crossfade. */
void fx_exchange_bypass_audio(struct fx_exchange *e)
{
    if(!e||atomic_load_explicit(&e->retired,memory_order_acquire))return;
    if(e->fade_left){
        e->fade_left=e->stage_fade=0;
        struct fx_program *old=e->fading;e->fading=NULL;
        atomic_store_explicit(&e->retired,old,memory_order_release);
        return;
    }
    if(!atomic_load_explicit(&e->pending,memory_order_acquire))return;
    struct fx_program *p=atomic_exchange_explicit(&e->pending,NULL,memory_order_acquire);
    if(!p)return;
    struct fx_program *old=e->active;
    if(p->delta&&old)adopt_delta(p,old);
    p->delta=0;p->automation_bus=e->automation_bus;e->active=p;
    atomic_store_explicit(&e->retired,old,memory_order_release);
}
void fx_exchange_process_keyed(struct fx_exchange *e,float *data,size_t frames,unsigned slot,fx_stage_tap tap,void *user,
                               const float *const keys[FX_SIDECHAIN_KEYS])
{
    if(!e||!data)return;
    /* A full retirement slot delays the next swap; it never blocks audio. */
    if(!e->fade_left&&!atomic_load_explicit(&e->retired,memory_order_acquire)){
        struct fx_program *p=atomic_exchange_explicit(&e->pending,NULL,memory_order_acquire);
        if(p&&p->delta&&e->active){
            struct fx_program*old=e->active;
            int fading=adopt_delta(p,old);e->active=p;
            if(fading){e->fading=old;e->stage_fade=1;e->fade_total=e->fade_left=(unsigned)(p->rate*.02);}
            else atomic_store_explicit(&e->retired,old,memory_order_release);
        }else if(p){p->delta=0;e->fading=e->active;e->active=p;e->stage_fade=0;
            e->fade_total=e->fade_left=(unsigned)(p->rate*.005);}
    }
    if(e->active)e->active->automation_bus=e->automation_bus;
    if(e->fading)e->fading->automation_bus=e->automation_bus;
    size_t position=0;
    while(position<frames){
        size_t n=frames-position;if(n>256)n=256;
        if(e->fade_left && n>e->fade_left)n=e->fade_left;
        float *out=data+position*2;
        if(e->fade_left&&e->stage_fade){
            transition_stages(e,out,n,slot,tap,user,keys,position);
            e->fade_left-=(unsigned)n;
            if(!e->fade_left){atomic_store_explicit(&e->retired,e->fading,memory_order_release);e->fading=NULL;}
        }else if(e->fade_left){
            memcpy(e->old_buffer,out,n*2*sizeof(float));
            program_process(e->fading,e->old_buffer,n,0,NULL,NULL,keys,position);
            program_process(e->active,out,n,slot,tap,user,keys,position);
            for(size_t i=0;i<n;++i){
                double wet=1.-(double)(e->fade_left-1)/e->fade_total;
                for(unsigned c=0;c<2;++c){size_t k=i*2+c;out[k]=(float)(e->old_buffer[k]+wet*(out[k]-e->old_buffer[k]));}
                --e->fade_left;
            }
            if(!e->fade_left){
                atomic_store_explicit(&e->retired,e->fading,memory_order_release);e->fading=NULL;
            }
        }else program_process(e->active,out,n,slot,tap,user,keys,position);
        position+=n;
    }
}
void fx_exchange_process_tapped(struct fx_exchange *e,float *data,size_t frames,unsigned slot,fx_stage_tap tap,void *user)
{
    fx_exchange_process_keyed(e,data,frames,slot,tap,user,NULL);
}
void fx_exchange_process(struct fx_exchange *e,float *data,size_t frames)
{
    fx_exchange_process_tapped(e,data,frames,0,NULL,NULL);
}
/* MIX-OPT3: no PCM processing or state advancement needed. */
int fx_exchange_empty_audio(const struct fx_exchange *e)
{
    if(!e)return 0;
    if(e->fade_left||e->fading)return 0;
    if(e->active&&e->active->count)return 0;
    if(atomic_load_explicit(&e->pending,memory_order_acquire))
        return 0;
    return 1;
}

void fx_exchange_destroy(struct fx_exchange *e)
{
    if(!e)return;
    fx_program_destroy(atomic_load_explicit(&e->pending,memory_order_relaxed));
    fx_program_destroy(atomic_load_explicit(&e->retired,memory_order_relaxed));
    fx_program_destroy(e->fading);fx_program_destroy(e->active);free(e);
}

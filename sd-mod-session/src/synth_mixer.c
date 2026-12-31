#include "synth_mixer.h"
#include "fx_capture.h"
#include "audio_dsp_profile.h"
#include "synth_automation.h"
#include "arrange_playback_live.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#pragma weak am_synth_track_sleeping
#pragma weak am_synth_track_quiet
#pragma weak am_synth_track_wake
#pragma weak pt_arr_auto_target_values
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record.h"
#pragma weak sample_record_audio_synth_taps
#pragma weak sample_record_audio_synth
#endif
#if ATOMIC_POINTER_LOCK_FREE != 2 || ATOMIC_LLONG_LOCK_FREE != 2
#error Synth Mixer requires lock-free packet publication
#endif
struct processor {unsigned refs;struct fx_chain_config config;struct fx_program*program;};
struct entry {uint64_t id;unsigned output,solo,shared_source,mute;int level,pan;float gain[2],capture_gain[2];struct processor*fx;};
struct gain_history {uint64_t id;float gain[4];unsigned automated;};
struct bank {unsigned refs,count,solo_outputs;uint64_t epoch,serial;struct entry entry[AM_SYNTH_CHANNELS];};
struct am_synth_mixer {
 double rate;unsigned capacity,fade,total,begun,committing,deferred;uint64_t serial;_Atomic uint64_t applied;
 struct fx_backend backend;
 struct bank*desired,*active,*old;
 _Atomic(struct bank*)pending,retired;
 atomic_flag rendering;
 float*scratch;
 struct fx_capture capture;
 _Atomic uint64_t watch_id;
 _Atomic unsigned watch_slot;
 _Atomic unsigned meter_sequence,meter_peak[AM_SYNTH_CHANNELS];
 _Atomic uint64_t meter_epoch,meter_id[AM_SYNTH_CHANNELS];
 uint64_t gain_epoch;unsigned gain_count;struct gain_history gain_history[AM_SYNTH_CHANNELS*2];
};
static void release(struct bank*b){
 if(!b||--b->refs)return;
 for(unsigned i=0;i<b->count;++i){struct processor*p=b->entry[i].fx;if(p&&!--p->refs){fx_program_destroy(p->program);free(p);}}
 free(b);
}
static struct entry*find(struct bank*b,uint64_t id){if(b)for(unsigned i=0;i<b->count;++i)if(b->entry[i].id==id)return b->entry+i;return NULL;}
static void effective(const struct am_synth_channel*c,struct fx_chain_config*out){memset(out,0,sizeof *out);if(!c->fx_bypass&&!c->shared_source)*out=c->fx;}
static void gains(const struct am_synth_channel*c,int capture,float out[2]){
 float gain=(capture||!c->mute||c->solo)&&c->level> -600?powf(10.f,c->level/200.f):0;
 float angle=(c->pan/50.f+1.f)*.7853981634f;
 out[0]=gain*cosf(angle)*1.4142135624f;out[1]=gain*sinf(angle)*1.4142135624f;
}
struct am_synth_mixer*am_synth_mixer_create(double rate,unsigned capacity,const struct fx_backend*backend){
 if(!isfinite(rate)||rate<8000||rate>192000||!capacity||capacity>8192)return NULL;
 struct am_synth_mixer*s=calloc(1,sizeof *s);if(!s)return NULL;
 atomic_init(&s->watch_id,0);atomic_init(&s->watch_slot,0);atomic_init(&s->capture.monitor_ready,0);
 s->scratch=calloc((size_t)capacity*6,sizeof(float));if(!s->scratch){free(s);return NULL;}
 s->rate=rate;s->capacity=capacity;s->total=(unsigned)(rate*.005);if(!s->total)s->total=1;if(backend)s->backend=*backend;
 atomic_init(&s->pending,NULL);atomic_init(&s->retired,NULL);atomic_init(&s->applied,0);atomic_flag_clear(&s->rendering);
 atomic_init(&s->meter_sequence,0);atomic_init(&s->meter_epoch,0);
 for(unsigned i=0;i<AM_SYNTH_CHANNELS;++i){atomic_init(s->meter_peak+i,0);atomic_init(s->meter_id+i,0);}
 return s;
}
int am_synth_mixer_peak(const struct am_synth_mixer*s,uint64_t id,uint64_t epoch,float*out){
 if(!s||!id||!epoch||!out)return 0;
 for(unsigned attempt=0;attempt<3;++attempt){
  unsigned begin=atomic_load_explicit(&s->meter_sequence,memory_order_acquire);if(begin&1u)continue;
  uint64_t current=atomic_load_explicit(&s->meter_epoch,memory_order_relaxed);unsigned bits=0;int found=0;
  for(unsigned i=0;i<AM_SYNTH_CHANNELS;++i)if(atomic_load_explicit(s->meter_id+i,memory_order_relaxed)==id){bits=atomic_load_explicit(s->meter_peak+i,memory_order_relaxed);found=1;break;}
  atomic_thread_fence(memory_order_acquire);
  if(begin!=atomic_load_explicit(&s->meter_sequence,memory_order_relaxed))continue;
  if(!found||current!=epoch)return 0;
  memcpy(out,&bits,sizeof *out);return 1;
 }
 return 0;
}
static int update(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned count,uint64_t epoch,int reset,am_synth_channel_commit commit,void*user){
 if(!s||s->committing||count>AM_SYNTH_CHANNELS||(!v&&count)||!epoch)return 0;
 for(unsigned i=0;i<count;++i){if(!am_synth_channel_valid(v+i)||!fx_chain_valid(&v[i].fx,s->rate))return 0;
  for(unsigned j=0;j<i;++j)if(v[j].id==v[i].id)return 0;}
 int same=!reset&&s->desired&&s->desired->epoch==epoch&&s->desired->count==count;
 for(unsigned i=0;same&&i<count;++i){struct entry*e=find(s->desired,v[i].id);struct fx_chain_config c;float gain[2],capture[2];effective(v+i,&c);gains(v+i,0,gain);gains(v+i,1,capture);
  same=e&&e->level==v[i].level&&e->pan==v[i].pan&&e->mute==v[i].mute&&e->solo==v[i].solo&&e->shared_source==v[i].shared_source&&e->output==v[i].output&&e->gain[0]==gain[0]&&e->gain[1]==gain[1]&&e->capture_gain[0]==capture[0]&&e->capture_gain[1]==capture[1]&&am_synth_fx_same(&e->fx->config,&c);}
 if(same){if(!commit)return 1;s->committing=1;int ok=commit(user);s->committing=0;return ok!=0;}
 /* The renderer also peeks at pending during a fade. Never replace or
  * release that packet here. Only coalesce control edits reusing all DSP. */
 int busy=atomic_load_explicit(&s->pending,memory_order_acquire)!=NULL;
 if(busy){
  if(!commit||reset||!s->desired||s->desired->epoch!=epoch||s->desired->count!=count)return 0;
  for(unsigned i=0;i<count;++i){
   struct entry*e=find(s->desired,v[i].id);struct fx_chain_config c;effective(v+i,&c);
   if(!e||e->shared_source!=v[i].shared_source||!am_synth_fx_same(&e->fx->config,&c))return 0;
  }
 }
 struct bank*b=calloc(1,sizeof *b);if(!b)return 0;b->refs=1;b->epoch=epoch;b->serial=s->serial+1;if(!b->serial){free(b);return 0;}
 for(unsigned i=0;i<count;++i){struct entry*e=b->entry+i;struct fx_chain_config c;effective(v+i,&c);e->id=v[i].id;e->output=v[i].output;e->solo=v[i].solo;e->shared_source=v[i].shared_source;e->level=v[i].level;e->pan=v[i].pan;e->mute=v[i].mute;if(e->solo&&!e->shared_source)b->solo_outputs|=1u<<(e->output?e->output-1:8);gains(v+i,0,e->gain);gains(v+i,1,e->capture_gain);
  struct entry*previous=!reset&&s->desired&&s->desired->epoch==epoch?find(s->desired,e->id):NULL;
  if(previous&&am_synth_fx_same(&previous->fx->config,&c)){e->fx=previous->fx;++e->fx->refs;}
  else {e->fx=calloc(1,sizeof *e->fx);if(!e->fx){release(b);return 0;}e->fx->refs=1;e->fx->config=c;
   if(c.count){e->fx->program=fx_program_prepare(&c,s->rate,&s->backend);if(!e->fx->program){free(e->fx);e->fx=NULL;release(b);return 0;}fx_program_set_synth_automation(e->fx->program,e->id);}
  }
  ++b->count;
 }
 if(commit){s->committing=1;int ok=commit(user);s->committing=0;if(!ok){release(b);return 0;}}
 /* One ref follows the audio packet, one retains the control-side reuse map. */
 s->deferred=busy;
 if(!busy){++b->refs;
  atomic_store_explicit(&s->pending,b,memory_order_release);}
 release(s->desired);s->desired=b;s->serial=b->serial;return 1;
}
int am_synth_mixer_update(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned n,uint64_t e,int reset){return update(s,v,n,e,reset,NULL,NULL);}
int am_synth_mixer_update_committed(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned n,uint64_t e,am_synth_channel_commit commit,void*u){return commit&&update(s,v,n,e,0,commit,u);}
int am_synth_mixer_ready(const struct am_synth_mixer*s){return s&&s->desired&&s->desired->serial==atomic_load_explicit(&s->applied,memory_order_acquire);}
void am_synth_mixer_collect(struct am_synth_mixer*s){
 if(!s)return;
 release(atomic_exchange_explicit(&s->retired,NULL,memory_order_acquire));
 if(s->deferred&&!atomic_load_explicit(&s->pending,memory_order_acquire)){
  ++s->desired->refs;s->deferred=0;
  atomic_store_explicit(&s->pending,s->desired,memory_order_release);
 }
}
void am_synth_mixer_destroy(struct am_synth_mixer*s){if(!s)return;release(s->desired);release(s->active);release(s->old);release(atomic_load(&s->pending));release(atomic_load(&s->retired));free(s->scratch);free(s);}
struct render {struct am_synth_mixer*s;unsigned frames;uint64_t epoch;am_synth_track_emit emit;void*user;unsigned seen,old_seen;am_synth_mixer_gate gate;void*gate_user;int offline;const float*const*keys;uint64_t meter_id[AM_SYNTH_CHANNELS];float meter_peak[AM_SYNTH_CHANNELS];unsigned gain_count;struct gain_history gain_history[AM_SYNTH_CHANNELS*2];};
static void render_gains(struct render*r,const struct entry*e,float from[4],float to[4]){
 memset(from,0,4*sizeof(float));memset(to,0,4*sizeof(float));if(!e)return;
 memcpy(to,e->gain,2*sizeof(float));memcpy(to+2,e->capture_gain,2*sizeof(float));
 unsigned automated=0;uint64_t epoch=0;long double tick=0;
 if(!r->offline&&pt_arr_auto_target_values&&am_arrange_playback_automation_position&&
    am_arrange_playback_automation_position(&epoch,&tick)&&epoch==r->epoch){
  struct am_auto_plugin_value values[AM_AUTO_PLUGIN_LANES];
  unsigned count=pt_arr_auto_target_values(epoch,AM_AUTO_SYNTH_MIX,e->id,tick,values);
  float level=e->level/10.f,pan=e->pan/50.f;
  for(unsigned i=0;i<count;++i)if(values[i].parameter<AM_AUTO_FIELDS){
   if(values[i].parameter==AM_AUTO_LEVEL)level=am_synth_mix_value(AM_AUTO_LEVEL,values[i].value);
   else pan=am_synth_mix_value(AM_AUTO_PAN,values[i].value);
   automated=1;
  }
  if(automated){float gain=level> -60?powf(10.f,level/20.f):0,angle=(pan+1)*.7853981634f;
   to[2]=gain*cosf(angle)*1.4142135624f;to[3]=gain*sinf(angle)*1.4142135624f;
   to[0]=!e->mute||e->solo?to[2]:0;to[1]=!e->mute||e->solo?to[3]:0;
  }
 }
 memcpy(from,to,4*sizeof(float));
 if(!r->offline&&r->s->gain_epoch==r->epoch)for(unsigned i=0;i<r->s->gain_count;++i){
  const struct gain_history*h=r->s->gain_history+i;
  if(h->id==e->id&&(automated||h->automated)){memcpy(from,h->gain,4*sizeof(float));break;}
 }
 if(!r->offline){unsigned i=0;while(i<r->gain_count&&r->gain_history[i].id!=e->id)++i;
  if(i<AM_SYNTH_CHANNELS*2){if(i==r->gain_count)++r->gain_count;r->gain_history[i].id=e->id;
   r->gain_history[i].automated=automated;memcpy(r->gain_history[i].gain,to,4*sizeof(float));}
 }
}
static float ramp_gain(const float from[4],const float to[4],unsigned c,unsigned i,unsigned frames){return from[c]+(to[c]-from[c])*(float)(i+1)/frames;}
static void meter_channel(struct render*r,const struct entry*e,const float*l,const float*right){
 if(r->offline||e->shared_source)return;
 unsigned slot=0;for(;slot<AM_SYNTH_CHANNELS&&r->meter_id[slot]&&r->meter_id[slot]!=e->id;++slot){}
 if(slot==AM_SYNTH_CHANNELS)return;
 r->meter_id[slot]=e->id;float peak=r->meter_peak[slot];
 for(unsigned i=0;i<r->frames;++i){float a=fabsf(l[i]),b=fabsf(right[i]);if(isfinite(a)&&a>peak)peak=a;if(isfinite(b)&&b>peak)peak=b;}
 r->meter_peak[slot]=peak;
}
extern int am_shared_synth_audio(uint64_t,const float*,const float*,unsigned) __attribute__((weak));
static int emit_channel(struct render*r,const struct entry*e,const float*l,const float*right){
 if(e->shared_source&&am_shared_synth_audio){
  int shared=am_shared_synth_audio(e->id,l,right,r->frames);
  if(shared)return shared>0;
 }
 return r->emit(r->user,e->output,l,right,r->frames);
}
int am_synth_mixer_monitor(struct am_synth_mixer*s,uint64_t id,uint64_t epoch,unsigned slot,struct mixer_fx_monitor*out){
 if(!s)return 0;
 atomic_store_explicit(&s->watch_slot,slot,memory_order_relaxed);
 atomic_store_explicit(&s->watch_id,id,memory_order_release);
 struct fx_capture*c=&s->capture;
 if(!atomic_load_explicit(&c->monitor_ready,memory_order_acquire))return 0;
 const struct mixer_fx_monitor*m=&c->monitor_packet;
 int match=id&&out&&m->synth_id==id&&m->synth_epoch==epoch&&m->slot==slot;
 if(match)*out=*m;
 atomic_store_explicit(&c->monitor_ready,0,memory_order_release);
 return match;
}
/* Compare against the actual audio bank, which can lag behind coalesced edits.
 * A new FX graph or changed route still gets the original wake and fade. */
static int unchanged_channel(const struct entry*a,const struct entry*b){
 return a&&b&&a->fx==b->fx&&a->output==b->output&&a->shared_source==b->shared_source&&
        a->mute==b->mute&&a->solo==b->solo&&a->level==b->level&&a->pan==b->pan&&
        a->gain[0]==b->gain[0]&&a->gain[1]==b->gain[1]&&
        a->capture_gain[0]==b->capture_gain[0]&&a->capture_gain[1]==b->capture_gain[1];
}
static int process(struct render*r,struct entry*a,struct entry*b,const float*l,const float*right){
 struct am_synth_mixer*s=r->s;unsigned n=r->frames;float*wet=s->scratch,*old=wet+2*s->capacity,*out_l=old+2*s->capacity,*out_r=out_l+s->capacity;
 if(!r->offline&&a&&(!b||unchanged_channel(a,b))&&am_synth_track_sleeping&&am_synth_track_sleeping(r->epoch,a->id))return 1;
 float af[4],at[4],bf[4],bt[4];render_gains(r,b,bf,bt);render_gains(r,a,af,at);
 /* MIX-OPT2: old PCM is needed only during a bank transition. */
 for(unsigned i=0;i<n;++i){wet[2*i]=l?l[i]:0;wet[2*i+1]=right?right[i]:0;}
 if(b&&(!a||b->fx!=a->fx))
     memcpy(old,wet,(size_t)n*2*sizeof(float));
 if(a&&a->fx->program){
    uint64_t dsp_start=r->offline?0:am_dsp_begin();
  unsigned slot=FX_CHAIN_MAX;
  if(!r->offline&&atomic_load_explicit(&s->watch_id,memory_order_acquire)==a->id)
      slot=atomic_load_explicit(&s->watch_slot,memory_order_relaxed);
  if(slot<a->fx->config.count){
    struct fx_capture*c=&s->capture;
    struct mixer_fx_monitor*m=&c->collecting;
    if(m->synth_id!=a->id||m->synth_epoch!=r->epoch||m->slot!=slot){
      c->monitor_frames=0;m->synth_id=a->id;m->synth_epoch=r->epoch;m->slot=slot;m->channel=14;
      m->input_peak=m->output_peak=m->key_peak=m->gain_reduction_db=0;
      memset(m->band_reduction_db,0,sizeof m->band_reduction_db);
    }
    const struct fx_stage*st=a->fx->config.stage+slot;
    unsigned key=st->kind==FX_STAGE_SIDECHAIN?(unsigned)fx_sidechain_value(0,st->parameter[0]):0;
    c->monitor_offset=0;c->monitor_detector=r->keys&&key&&key<=FX_SIDECHAIN_KEYS?r->keys[key-1]:NULL;
    fx_program_monitor_synth(a->fx->program,wet,n,r->keys,slot,monitor_stage,c);
  }else fx_program_process_synth_keyed(a->fx->program,wet,n,r->offline,r->keys);
    am_dsp_end(AM_DSP_SYNTH_FX,dsp_start);
 }
 if(b&&(!a||b->fx!=a->fx)&&b->fx->program){
    uint64_t dsp_start=r->offline?0:am_dsp_begin();
  fx_program_process_synth_keyed(b->fx->program,old,n,r->offline,r->keys);
    am_dsp_end(AM_DSP_SYNTH_FX,dsp_start);
 }
 if(b&&a&&b->fx==a->fx)memcpy(old,wet,(size_t)n*2*sizeof(float));
#ifdef MPC_MULTI_INPUT_STAGE3
 /* Capture the same processor output as playback, before destination solo
  * and without preparing another chain for the recorder. */
 if(!r->offline&&a&&sample_record_audio_synth_taps&&sample_record_audio_synth){
  unsigned taps=sample_record_audio_synth_taps(r->epoch,a->id);
  for(unsigned tap=0;tap<=SAMPLE_RECORD_SOURCE_FX;++tap)if(taps&(1u<<tap)){
   if(a->shared_source&&tap==SAMPLE_RECORD_SOURCE_FX)continue;
   for(unsigned i=0;i<n;++i){
    float t=b?fminf(1.f,(float)(s->fade+i+1)/s->total):1;
    float dry_l=l?l[i]:0,dry_r=right?right[i]:0;
    out_l[i]=(tap==SAMPLE_RECORD_DRY?dry_l:wet[2*i])*ramp_gain(af,at,2,i,n)*t;
    out_r[i]=(tap==SAMPLE_RECORD_DRY?dry_r:wet[2*i+1])*ramp_gain(af,at,3,i,n)*t;
    if(b&&(tap==SAMPLE_RECORD_DRY||!b->shared_source)){
     out_l[i]+=(tap==SAMPLE_RECORD_DRY?dry_l:old[2*i])*ramp_gain(bf,bt,2,i,n)*(1-t);
     out_r[i]+=(tap==SAMPLE_RECORD_DRY?dry_r:old[2*i+1])*ramp_gain(bf,bt,3,i,n)*(1-t);
    }
   }
   sample_record_audio_synth(r->epoch,a->id,tap,out_l,out_r);
  }
 }
#endif
 if(!r->offline&&a&&am_synth_track_quiet){int silent=!b||unchanged_channel(a,b);for(unsigned i=0;i<n*2&&silent;++i)if(!isfinite(wet[i])||fabsf(wet[i])>=1e-5f)silent=0;am_synth_track_quiet(r->epoch,a->id,n,silent);}
 int moved=a&&b&&(a->output!=b->output||a->shared_source!=b->shared_source);
 if(a){for(unsigned i=0;i<n;++i){float t=b&&s->old?fminf(1.f,(float)(s->fade+i+1)/s->total):1;
   float gate=a->shared_source?1:r->gate?r->gate(r->gate_user,a->solo,a->output,i,0):(!s->active||!s->active->solo_outputs||a->solo);
   out_l[i]=wet[2*i]*ramp_gain(af,at,0,i,n)*t*gate;out_r[i]=wet[2*i+1]*ramp_gain(af,at,1,i,n)*t*gate;
   if(b&&!moved){gate=b->shared_source?1:r->gate?r->gate(r->gate_user,b->solo,b->output,i,1):(!s->old||!s->old->solo_outputs||b->solo);out_l[i]+=old[2*i]*ramp_gain(bf,bt,0,i,n)*(1-t)*gate;out_r[i]+=old[2*i+1]*ramp_gain(bf,bt,1,i,n)*(1-t)*gate;}}
  meter_channel(r,a,out_l,out_r);if(!emit_channel(r,a,out_l,out_r))return 0;
 }
 if(b&&(!a||moved)){for(unsigned i=0;i<n;++i){float t=fminf(1.f,(float)(s->fade+i+1)/s->total);float gate=b->shared_source?1:r->gate?r->gate(r->gate_user,b->solo,b->output,i,1):(!s->old||!s->old->solo_outputs||b->solo);out_l[i]=old[2*i]*ramp_gain(bf,bt,0,i,n)*(1-t)*gate;out_r[i]=old[2*i+1]*ramp_gain(bf,bt,1,i,n)*(1-t)*gate;}
  meter_channel(r,b,out_l,out_r);if(!emit_channel(r,b,out_l,out_r))return 0;}
 return 1;
}
static int input(void*user,uint64_t epoch,uint64_t id,const float*l,const float*right,unsigned frames){
 struct render*r=user;if(epoch!=r->epoch||frames!=r->frames)return 1;
 struct bank*a=r->s->active,*b=r->s->old;struct entry*x=a&&a->epoch==epoch?find(a,id):NULL,*y=b&&b->epoch==epoch?find(b,id):NULL;
 /* A newly published voice can arrive while a previous bank is fading.
  * Its prepared processor is safe to use now; do not discard its first buffer
  * waiting for the UI collector to release the earlier bank. Existing IDs
  * continue through the active bank until the normal atomic transition. */
 if(!x){struct bank*next=atomic_load_explicit(&r->s->pending,memory_order_acquire);if(next&&next->epoch==epoch)x=find(next,id);}
 if(x&&a&&find(a,id)==x)r->seen|=1u<<(unsigned)(x-a->entry);
 if(y)r->old_seen|=1u<<(unsigned)(y-b->entry);
 return (!x&&!y)||process(r,x,y,l,right);
}
void am_synth_mixer_begin(struct am_synth_mixer*s,int offline,unsigned*current,unsigned*previous,unsigned*position,unsigned*total){
 if(!s)return;
 if(!s->old&&!atomic_load_explicit(&s->retired,memory_order_acquire)){
  struct bank*next=atomic_exchange_explicit(&s->pending,NULL,memory_order_acquire);if(next){s->old=s->active;s->active=next;s->fade=0;if(!offline&&am_synth_track_wake)for(unsigned i=0;i<next->count;++i){
   struct entry*x=next->entry+i;
   struct entry*old=s->old&&next->epoch==s->old->epoch?find(s->old,x->id):NULL;
   if(!unchanged_channel(x,old))am_synth_track_wake(next->epoch,x->id);
  }}
 }
 uint64_t epoch=am_synth_tracks_audio_epoch(offline);s->begun=1;
 *current=s->active&&s->active->epoch==epoch?s->active->solo_outputs:0;
 *previous=s->old&&s->old->epoch==epoch?s->old->solo_outputs:*current;
 *position=s->fade;*total=s->old?s->total:0;
}
int am_synth_mixer_render_gated(struct am_synth_mixer*s,unsigned frames,int offline,am_synth_track_emit emit,void*user,am_synth_mixer_gate gate,void*gate_user){
 return am_synth_mixer_render_gated_keyed(s,frames,offline,emit,user,gate,gate_user,NULL);
}
int am_synth_mixer_render_gated_keyed(struct am_synth_mixer*s,unsigned frames,int offline,am_synth_track_emit emit,void*user,am_synth_mixer_gate gate,void*gate_user,const float*const keys[FX_SIDECHAIN_KEYS]){
 if(!s||!frames||frames>s->capacity||!emit){
    if(!offline)am_dsp_failure();
    return 0;
 }
 if(atomic_flag_test_and_set_explicit(&s->rendering,memory_order_acquire)){
    if(!offline)am_dsp_failure();
    return 0;
 }
 if(!s->begun){unsigned a,b,c,d;am_synth_mixer_begin(s,offline,&a,&b,&c,&d);}s->begun=0;
 struct render r={.s=s,.frames=frames,.epoch=am_synth_tracks_audio_epoch(offline),.emit=emit,.user=user,.gate=gate,.gate_user=gate_user,.offline=offline,.keys=keys};
 int ok=am_synth_tracks_render_channels(frames,offline,input,&r);
 /* FX tails continue when the last voice of an extant instrument ends. Deleted
  * instruments may fade out only within the SAME project, never across Load. */
 if(ok&&r.epoch&&r.epoch==am_synth_tracks_audio_epoch(offline)){if(s->active&&s->active->epoch==r.epoch)for(unsigned i=0;i<s->active->count;++i)if(!(r.seen&(1u<<i))){struct entry*x=s->active->entry+i,*y=s->old&&s->old->epoch==r.epoch?find(s->old,x->id):NULL;if(y)r.old_seen|=1u<<(unsigned)(y-s->old->entry);if(!process(&r,x,y,NULL,NULL)){ok=0;break;}}
  if(ok&&s->old&&s->old->epoch==r.epoch)for(unsigned i=0;i<s->old->count;++i)if(!(r.old_seen&(1u<<i)))if(!process(&r,NULL,s->old->entry+i,NULL,NULL)){ok=0;break;}
 }
 if(ok&&s->old){s->fade+=frames;if(s->fade>=s->total){atomic_store_explicit(&s->retired,s->old,memory_order_release);s->old=NULL;}}
 if(ok&&!s->old&&s->active)atomic_store_explicit(&s->applied,s->active->serial,memory_order_release);
 if(!ok&&!offline)am_dsp_failure();
 if(!offline){
  s->gain_epoch=ok?r.epoch:0;s->gain_count=ok?r.gain_count:0;
  if(ok)memcpy(s->gain_history,r.gain_history,r.gain_count*sizeof *r.gain_history);
  atomic_fetch_add_explicit(&s->meter_sequence,1,memory_order_acq_rel);
  atomic_store_explicit(&s->meter_epoch,ok?r.epoch:0,memory_order_relaxed);
  for(unsigned i=0;i<AM_SYNTH_CHANNELS;++i){unsigned bits=0;memcpy(&bits,r.meter_peak+i,sizeof bits);
   atomic_store_explicit(s->meter_id+i,r.meter_id[i],memory_order_relaxed);atomic_store_explicit(s->meter_peak+i,bits,memory_order_relaxed);}
  atomic_fetch_add_explicit(&s->meter_sequence,1,memory_order_release);
 }
 atomic_flag_clear_explicit(&s->rendering,memory_order_release);return ok;
}

int am_synth_mixer_render(struct am_synth_mixer*s,unsigned n,int o,am_synth_track_emit e,void*u){return am_synth_mixer_render_gated(s,n,o,e,u,NULL,NULL);}

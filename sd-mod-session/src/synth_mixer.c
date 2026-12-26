#include "synth_mixer.h"
#include "audio_dsp_profile.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#pragma weak am_synth_track_sleeping
#pragma weak am_synth_track_quiet
#pragma weak am_synth_track_wake
#if ATOMIC_POINTER_LOCK_FREE != 2 || ATOMIC_LLONG_LOCK_FREE != 2
#error Synth Mixer requires lock-free packet publication
#endif
struct processor {unsigned refs;struct fx_chain_config config;struct fx_program*program;};
struct entry {uint64_t id;unsigned output,solo;float gain[2];struct processor*fx;};
struct bank {unsigned refs,count,solo_outputs;uint64_t epoch,serial;struct entry entry[AM_SYNTH_CHANNELS];};
struct am_synth_mixer {
 double rate;unsigned capacity,fade,total,begun,committing;uint64_t serial;_Atomic uint64_t applied;
 struct fx_backend backend;
 struct bank*desired,*active,*old;
 _Atomic(struct bank*)pending,retired;
 atomic_flag rendering;
 float*scratch;
};
static void release(struct bank*b){
 if(!b||--b->refs)return;
 for(unsigned i=0;i<b->count;++i){struct processor*p=b->entry[i].fx;if(p&&!--p->refs){fx_program_destroy(p->program);free(p);}}
 free(b);
}
static struct entry*find(struct bank*b,uint64_t id){if(b)for(unsigned i=0;i<b->count;++i)if(b->entry[i].id==id)return b->entry+i;return NULL;}
static void effective(const struct am_synth_channel*c,struct fx_chain_config*out){memset(out,0,sizeof *out);if(!c->fx_bypass)*out=c->fx;}
static void gains(const struct am_synth_channel*c,int solo,float out[2]){
 (void)solo;
 float gain=(!c->mute||c->solo)&&c->level> -600?powf(10.f,c->level/200.f):0;
 float angle=(c->pan/50.f+1.f)*.7853981634f;
 out[0]=gain*cosf(angle)*1.4142135624f;out[1]=gain*sinf(angle)*1.4142135624f;
}
struct am_synth_mixer*am_synth_mixer_create(double rate,unsigned capacity,const struct fx_backend*backend){
 if(!isfinite(rate)||rate<8000||rate>192000||!capacity||capacity>8192)return NULL;
 struct am_synth_mixer*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->scratch=calloc((size_t)capacity*6,sizeof(float));if(!s->scratch){free(s);return NULL;}
 s->rate=rate;s->capacity=capacity;s->total=(unsigned)(rate*.005);if(!s->total)s->total=1;if(backend)s->backend=*backend;
 atomic_init(&s->pending,NULL);atomic_init(&s->retired,NULL);atomic_init(&s->applied,0);atomic_flag_clear(&s->rendering);return s;
}
static int update(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned count,uint64_t epoch,int reset,am_synth_channel_commit commit,void*user){
 if(!s||s->committing||count>AM_SYNTH_CHANNELS||(!v&&count)||!epoch)return 0;
 int solo=0;for(unsigned i=0;i<count;++i){if(!am_synth_channel_valid(v+i)||!fx_chain_valid(&v[i].fx,s->rate))return 0;
  solo|=v[i].solo;for(unsigned j=0;j<i;++j)if(v[j].id==v[i].id)return 0;}
 int same=!reset&&s->desired&&s->desired->epoch==epoch&&s->desired->count==count;
 for(unsigned i=0;same&&i<count;++i){struct entry*e=find(s->desired,v[i].id);struct fx_chain_config c;float gain[2];effective(v+i,&c);gains(v+i,solo,gain);
  same=e&&e->solo==v[i].solo&&e->output==v[i].output&&e->gain[0]==gain[0]&&e->gain[1]==gain[1]&&am_synth_fx_same(&e->fx->config,&c);}
 if(same){if(!commit)return 1;s->committing=1;int ok=commit(user);s->committing=0;return ok!=0;}
 if(atomic_load_explicit(&s->pending,memory_order_acquire))return 0;
 struct bank*b=calloc(1,sizeof *b);if(!b)return 0;b->refs=1;b->epoch=epoch;b->serial=s->serial+1;if(!b->serial){free(b);return 0;}
 for(unsigned i=0;i<count;++i){struct entry*e=b->entry+i;struct fx_chain_config c;effective(v+i,&c);e->id=v[i].id;e->output=v[i].output;e->solo=v[i].solo;if(e->solo)b->solo_outputs|=1u<<(e->output?e->output-1:8);gains(v+i,solo,e->gain);
  struct entry*previous=!reset&&s->desired&&s->desired->epoch==epoch?find(s->desired,e->id):NULL;
  if(previous&&am_synth_fx_same(&previous->fx->config,&c)){e->fx=previous->fx;++e->fx->refs;}
  else {e->fx=calloc(1,sizeof *e->fx);if(!e->fx){release(b);return 0;}e->fx->refs=1;e->fx->config=c;
   if(c.count){e->fx->program=fx_program_prepare(&c,s->rate,&s->backend);if(!e->fx->program){free(e->fx);e->fx=NULL;release(b);return 0;}}
  }
  ++b->count;
 }
 if(commit){s->committing=1;int ok=commit(user);s->committing=0;if(!ok){release(b);return 0;}}
 /* One ref follows the audio packet, one retains the control-side reuse map. */
 ++b->refs;struct bank*empty=NULL;
 if(!atomic_compare_exchange_strong_explicit(&s->pending,&empty,b,memory_order_release,memory_order_relaxed)){release(b);release(b);return 0;}
 release(s->desired);s->desired=b;s->serial=b->serial;return 1;
}
int am_synth_mixer_update(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned n,uint64_t e,int reset){return update(s,v,n,e,reset,NULL,NULL);}
int am_synth_mixer_update_committed(struct am_synth_mixer*s,const struct am_synth_channel*v,unsigned n,uint64_t e,am_synth_channel_commit commit,void*u){return commit&&update(s,v,n,e,0,commit,u);}
int am_synth_mixer_ready(const struct am_synth_mixer*s){return s&&s->desired&&s->desired->serial==atomic_load_explicit(&s->applied,memory_order_acquire);}
void am_synth_mixer_collect(struct am_synth_mixer*s){if(s)release(atomic_exchange_explicit(&s->retired,NULL,memory_order_acquire));}
void am_synth_mixer_destroy(struct am_synth_mixer*s){if(!s)return;release(s->desired);release(s->active);release(s->old);release(atomic_load(&s->pending));release(atomic_load(&s->retired));free(s->scratch);free(s);}
struct render {struct am_synth_mixer*s;unsigned frames;uint64_t epoch;am_synth_track_emit emit;void*user;unsigned seen,old_seen;am_synth_mixer_gate gate;void*gate_user;int offline;};
static int process(struct render*r,struct entry*a,struct entry*b,const float*l,const float*right){
 struct am_synth_mixer*s=r->s;unsigned n=r->frames;float*wet=s->scratch,*old=wet+2*s->capacity,*out_l=old+2*s->capacity,*out_r=out_l+s->capacity;
 if(!r->offline&&a&&!b&&am_synth_track_sleeping&&am_synth_track_sleeping(r->epoch,a->id))return 1;
 /* MIX-OPT2: old PCM is needed only during a bank transition. */
 for(unsigned i=0;i<n;++i){wet[2*i]=l?l[i]:0;wet[2*i+1]=right?right[i]:0;}
 if(b&&(!a||b->fx!=a->fx))
     memcpy(old,wet,(size_t)n*2*sizeof(float));
 if(a&&a->fx->program){
    uint64_t dsp_start=r->offline?0:am_dsp_begin();
    fx_program_process(a->fx->program,wet,n);
    am_dsp_end(AM_DSP_SYNTH_FX,dsp_start);
 }
 if(b&&(!a||b->fx!=a->fx)&&b->fx->program){
    uint64_t dsp_start=r->offline?0:am_dsp_begin();
    fx_program_process(b->fx->program,old,n);
    am_dsp_end(AM_DSP_SYNTH_FX,dsp_start);
 }
 if(b&&a&&b->fx==a->fx)memcpy(old,wet,(size_t)n*2*sizeof(float));
 if(!r->offline&&a&&am_synth_track_quiet){int silent=!b;for(unsigned i=0;i<n*2&&silent;++i)if(!isfinite(wet[i])||fabsf(wet[i])>=1e-5f)silent=0;am_synth_track_quiet(r->epoch,a->id,n,silent);}
 int moved=a&&b&&a->output!=b->output;
 if(a){for(unsigned i=0;i<n;++i){float t=b&&s->old?fminf(1.f,(float)(s->fade+i+1)/s->total):1;
   float gate=r->gate?r->gate(r->gate_user,a->solo,a->output,i,0):(!s->active||!s->active->solo_outputs||a->solo);
   out_l[i]=wet[2*i]*a->gain[0]*t*gate;out_r[i]=wet[2*i+1]*a->gain[1]*t*gate;
   if(b&&!moved){gate=r->gate?r->gate(r->gate_user,b->solo,b->output,i,1):(!s->old||!s->old->solo_outputs||b->solo);out_l[i]+=old[2*i]*b->gain[0]*(1-t)*gate;out_r[i]+=old[2*i+1]*b->gain[1]*(1-t)*gate;}}
  if(!r->emit(r->user,a->output,out_l,out_r,n))return 0;
 }
 if(b&&(!a||moved)){for(unsigned i=0;i<n;++i){float t=fminf(1.f,(float)(s->fade+i+1)/s->total);float gate=r->gate?r->gate(r->gate_user,b->solo,b->output,i,1):(!s->old||!s->old->solo_outputs||b->solo);out_l[i]=old[2*i]*b->gain[0]*(1-t)*gate;out_r[i]=old[2*i+1]*b->gain[1]*(1-t)*gate;}
  if(!r->emit(r->user,b->output,out_l,out_r,n))return 0;}
 return 1;
}
extern int am_shared_synth_audio(uint64_t,const float*,const float*,unsigned) __attribute__((weak));
static int input(void*user,uint64_t epoch,uint64_t id,const float*l,const float*right,unsigned frames){
 struct render*r=user;if(epoch!=r->epoch||frames!=r->frames)return 1;
 if(am_shared_synth_audio){int shared=am_shared_synth_audio(id,l,right,frames);if(shared)return shared>0;}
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
  struct bank*next=atomic_exchange_explicit(&s->pending,NULL,memory_order_acquire);if(next){s->old=s->active;s->active=next;s->fade=0;if(!offline&&am_synth_track_wake)for(unsigned i=0;i<next->count;++i)am_synth_track_wake(next->epoch,next->entry[i].id);}
 }
 uint64_t epoch=am_synth_tracks_audio_epoch(offline);s->begun=1;
 *current=s->active&&s->active->epoch==epoch?s->active->solo_outputs:0;
 *previous=s->old&&s->old->epoch==epoch?s->old->solo_outputs:*current;
 *position=s->fade;*total=s->old?s->total:0;
}
int am_synth_mixer_render_gated(struct am_synth_mixer*s,unsigned frames,int offline,am_synth_track_emit emit,void*user,am_synth_mixer_gate gate,void*gate_user){
 if(!s||!frames||frames>s->capacity||!emit){
    if(!offline)am_dsp_failure();
    return 0;
 }
 if(atomic_flag_test_and_set_explicit(&s->rendering,memory_order_acquire)){
    if(!offline)am_dsp_failure();
    return 0;
 }
 if(!s->begun){unsigned a,b,c,d;am_synth_mixer_begin(s,offline,&a,&b,&c,&d);}s->begun=0;
 struct render r={s,frames,am_synth_tracks_audio_epoch(offline),emit,user,0,0,gate,gate_user,offline};
 int ok=am_synth_tracks_render_channels(frames,offline,input,&r);
 /* FX tails continue when the last voice of an extant instrument ends. Deleted
  * instruments may fade out only within the SAME project, never across Load. */
 if(ok&&r.epoch&&r.epoch==am_synth_tracks_audio_epoch(offline)){if(s->active&&s->active->epoch==r.epoch)for(unsigned i=0;i<s->active->count;++i)if(!(r.seen&(1u<<i))){struct entry*x=s->active->entry+i,*y=s->old&&s->old->epoch==r.epoch?find(s->old,x->id):NULL;if(y)r.old_seen|=1u<<(unsigned)(y-s->old->entry);if(!process(&r,x,y,NULL,NULL)){ok=0;break;}}
  if(ok&&s->old&&s->old->epoch==r.epoch)for(unsigned i=0;i<s->old->count;++i)if(!(r.old_seen&(1u<<i)))if(!process(&r,NULL,s->old->entry+i,NULL,NULL)){ok=0;break;}
 }
 if(ok&&s->old){s->fade+=frames;if(s->fade>=s->total){atomic_store_explicit(&s->retired,s->old,memory_order_release);s->old=NULL;}}
 if(ok&&!s->old&&s->active)atomic_store_explicit(&s->applied,s->active->serial,memory_order_release);
 if(!ok&&!offline)am_dsp_failure();
 atomic_flag_clear_explicit(&s->rendering,memory_order_release);return ok;
}

int am_synth_mixer_render(struct am_synth_mixer*s,unsigned n,int o,am_synth_track_emit e,void*u){return am_synth_mixer_render_gated(s,n,o,e,u,NULL,NULL);}

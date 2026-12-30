#include "source_mixer.h"
#include "source_channel.h"
#ifdef MPC_MULTI_INPUT_STAGE3
#include "sample_record.h"
#endif
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct source_mixer_update {
 struct mixer_bus_update*fx;
 uint64_t revision;
 float gain[MIXER_SOURCES][2],capture_gain[MIXER_SOURCES][2];
 unsigned char output[MIXER_SOURCES];
 unsigned split;
};
struct source_mixer {
 struct mixer_buses*fx;
 unsigned capacity,split,position,total,rate,shared_frames,shared_added;
 float gain[MIXER_SOURCES][2],previous[MIXER_SOURCES][2];
 float capture_gain[MIXER_SOURCES][2],previous_capture[MIXER_SOURCES][2];
 float external_gate;
 unsigned char output[MIXER_SOURCES],old_output[MIXER_SOURCES];
 float*scratch;
 uint64_t target;
 _Atomic uint64_t applied;
 _Atomic(struct source_mixer_update*)pending,retired;
};
static void rack_project(const struct mixer_project*p,struct mixer_project*out){
 mixer_defaults(out);for(unsigned i=0;i<MIXER_SOURCES;++i){out->track[i].fx=p->source[i].fx;out->track[i].fx_bypass=p->source[i].fx_bypass;out->output[i]=(unsigned char)(i+1);}
}
void source_mixer_configs(const struct mixer_project*p,struct fx_chain_config out[9]){memset(out,0,9*sizeof(*out));for(unsigned i=0;i<MIXER_SOURCES;++i)out[i]=p->source[i].fx;}
static void configuration(const struct mixer_project*p,struct source_mixer_update*u){
 u->split=p->source_split;memcpy(u->output,p->source_output,sizeof u->output);
 int solo=0;for(unsigned i=0;i<MIXER_SOURCES;++i)if((i==SOURCE_SYNTH||(p->source_split?i>=SOURCE_REAR_L:i==SOURCE_REAR_STEREO))&&p->source[i].mix.solo)solo=1;
 for(unsigned i=0;i<MIXER_SOURCES;++i){const struct mixer_mix*m=&p->source[i].mix;
  int active=i==SOURCE_SYNTH||(p->source_split?i>=SOURCE_REAR_L:i==SOURCE_REAR_STEREO);
  float level=active&&p->source_monitor[i]&&(!m->mute||m->solo)&&(!solo||m->solo)&&isfinite(m->level_db)?powf(10.f,m->level_db/20.f):0;
  if(i>=SOURCE_REAR_L){u->gain[i][0]=level*cosf((m->pan+1)*.7853981633974483f);u->gain[i][1]=level*sinf((m->pan+1)*.7853981633974483f);}
  else {u->gain[i][0]=level*(m->pan>0?1-m->pan:1);u->gain[i][1]=level*(m->pan<0?1+m->pan:1);}
  float capture=active&&isfinite(m->level_db)?powf(10.f,m->level_db/20.f):0;
  if(i>=SOURCE_REAR_L){u->capture_gain[i][0]=capture*cosf((m->pan+1)*.7853981633974483f);u->capture_gain[i][1]=capture*sinf((m->pan+1)*.7853981633974483f);}
  else{u->capture_gain[i][0]=capture*(m->pan>0?1-m->pan:1);u->capture_gain[i][1]=capture*(m->pan<0?1+m->pan:1);}
 }
}
struct source_mixer*source_mixer_prepare(const struct mixer_project*p,double rate,unsigned capacity,const struct fx_backend*backend,enum mixer_bus_result*error){
 if(error)*error=MIXER_BUS_INVALID;
 if(!mixer_project_valid(p)||!capacity||capacity>8192)return NULL;
 struct source_mixer*s=calloc(1,sizeof(*s));if(!s){if(error)*error=MIXER_BUS_RESOURCE;return NULL;}
 atomic_init(&s->pending,NULL);atomic_init(&s->retired,NULL);atomic_init(&s->applied,0);
 s->capacity=capacity;s->rate=(unsigned)rate;s->external_gate=1;s->total=(unsigned)(rate*.005);if(!s->total)s->total=1;
 s->scratch=calloc((size_t)capacity*6,sizeof(float));if(!s->scratch){if(error)*error=MIXER_BUS_RESOURCE;source_mixer_destroy(s);return NULL;}
 struct mixer_project rack;rack_project(p,&rack);s->fx=mixer_buses_prepare(&rack,0,rate,capacity,backend,error);
 if(!s->fx){source_mixer_destroy(s);return NULL;}
 struct source_mixer_update initial={0};configuration(p,&initial);s->split=initial.split;
 memcpy(s->gain,initial.gain,sizeof s->gain);memcpy(s->output,initial.output,sizeof s->output);memcpy(s->old_output,s->output,sizeof s->output);
 memcpy(s->capture_gain,initial.capture_gain,sizeof s->capture_gain);memcpy(s->previous_capture,s->capture_gain,sizeof s->capture_gain);
 atomic_init(&s->pending,NULL);atomic_init(&s->retired,NULL);atomic_init(&s->applied,0);return s;
}
void source_mixer_update_destroy(struct source_mixer_update*u){if(u){mixer_buses_update_destroy(u->fx);free(u);}}
void source_mixer_destroy(struct source_mixer*s){if(!s)return;source_mixer_update_destroy(atomic_load(&s->pending));source_mixer_update_destroy(atomic_load(&s->retired));mixer_buses_destroy(s->fx);free(s->scratch);free(s);}
struct source_mixer_update*source_mixer_update_prepare(const struct mixer_project*p,double rate,uint64_t revision,const struct fx_backend*backend,const struct fx_chain_config previous[9],enum mixer_bus_result*error){
 if(error)*error=MIXER_BUS_INVALID;
 if(!revision||!mixer_project_valid(p))return NULL;
 struct source_mixer_update*u=calloc(1,sizeof(*u));if(!u){if(error)*error=MIXER_BUS_RESOURCE;return NULL;}
 struct mixer_project rack;rack_project(p,&rack);u->fx=mixer_buses_update_prepare_delta(&rack,0,rate,revision,backend,previous,error);
 if(!u->fx){free(u);return NULL;}u->revision=revision;configuration(p,u);return u;
}
void source_mixer_update_flush(struct source_mixer_update*u){if(u)mixer_buses_update_flush(u->fx);}
int source_mixer_ready_audio(const struct source_mixer*s){return s&&!atomic_load_explicit(&s->pending,memory_order_acquire)&&!atomic_load_explicit(&s->retired,memory_order_acquire)&&s->position>=s->total&&mixer_buses_ready_audio(s->fx);}
enum mixer_bus_result source_mixer_publish(struct source_mixer*s,struct source_mixer_update*u){
 if(!s||!u)return MIXER_BUS_INVALID;
 struct source_mixer_update*empty=NULL;if(!atomic_compare_exchange_strong_explicit(&s->pending,&empty,u,memory_order_release,memory_order_relaxed))return MIXER_BUS_STATE;return MIXER_BUS_OK;
}
static int adopt(struct source_mixer*s){
 if(atomic_load_explicit(&s->retired,memory_order_acquire)||!mixer_buses_ready_audio(s->fx))return 1;
 struct source_mixer_update*u=atomic_exchange_explicit(&s->pending,NULL,memory_order_acquire);if(!u)return 1;
 enum mixer_bus_result result=mixer_buses_publish(s->fx,u->fx);
 if(result==MIXER_BUS_OK){u->fx=NULL;memcpy(s->previous,s->gain,sizeof s->gain);memcpy(s->gain,u->gain,sizeof s->gain);memcpy(s->previous_capture,s->capture_gain,sizeof s->capture_gain);memcpy(s->capture_gain,u->capture_gain,sizeof s->capture_gain);memcpy(s->old_output,s->output,sizeof s->output);memcpy(s->output,u->output,sizeof s->output);s->split=u->split;s->position=0;s->target=u->revision;}
 atomic_store_explicit(&s->retired,u,memory_order_release);return result==MIXER_BUS_OK;
}
void source_mixer_shared_begin(struct source_mixer*s,unsigned frames){if(!s)return;s->shared_added=0;s->shared_frames=frames<=s->capacity?frames:0;if(s->shared_frames)memset(s->scratch+4*s->capacity,0,2*s->capacity*sizeof(float));}
int source_mixer_shared_add(struct source_mixer*s,const float*l,const float*r,unsigned frames){
 if(!s||!l||!r||!frames||frames!=s->shared_frames)return 0;
 float*a=s->scratch+4*s->capacity,*b=a+s->capacity;
 for(unsigned n=0;n<frames;++n)if(!isfinite(l[n])||!isfinite(r[n])||!isfinite(a[n]+l[n])||!isfinite(b[n]+r[n]))return 0;
 for(unsigned n=0;n<frames;++n){a[n]+=l[n];b[n]+=r[n];}s->shared_added=1;return 1;
}
int source_mixer_render_recording(struct source_mixer*s,struct mixer_buses*destination,unsigned frames,int live,int recording){
 if(!s||!destination||!frames||frames>s->capacity||!adopt(s)||mixer_buses_begin(s->fx,frames)!=MIXER_BUS_OK)return 0;
#ifdef MPC_MULTI_INPUT_STAGE3
 if(recording<0){
  recording=live&&sample_record_audio_begin(frames,s->rate);
  if(recording)sample_record_audio_bind(destination);
 }
#else
 (void)recording;
#endif
 for(unsigned i=0;i<MIXER_SOURCES;++i){const float*l=NULL,*r=NULL;int active=i==SOURCE_SYNTH||(s->split?i>=SOURCE_REAR_L:i==SOURCE_REAR_STEREO)||(s->position<s->total&&(s->previous[i][0]!=0||s->previous[i][1]!=0));
  if(live&&active&&source_monitor_input(i,frames,&l,&r)&&mixer_buses_accumulate(s->fx,i,l,r,2,0)!=MIXER_BUS_OK)return 0;
  if(i==SOURCE_SYNTH&&s->shared_added&&s->shared_frames==frames&&mixer_buses_accumulate(s->fx,i,s->scratch+4*s->capacity,s->scratch+5*s->capacity,2,0)!=MIXER_BUS_OK)return 0;
 }
 if(mixer_buses_finish(s->fx,NULL,0)!=MIXER_BUS_OK)return 0;
 float external_target=live?(float)source_monitor_external_audible():s->external_gate,external_before=s->external_gate;
 for(unsigned i=0;i<MIXER_SOURCES;++i){struct mixer_pcm_view v;if(!mixer_buses_view(s->fx,i,&v))return 0;
  float*current[2]={s->scratch,s->scratch+s->capacity},*old[2]={s->scratch+2*s->capacity,s->scratch+3*s->capacity};
  int route_changed=s->old_output[i]!=s->output[i];
  int settled=s->position>=s->total,moved=route_changed&&!settled;
#ifdef MPC_MULTI_INPUT_STAGE3
  if(recording){
   const float*l=NULL,*r=NULL;source_monitor_input(i,frames,&l,&r);
   for(unsigned ch=0;ch<2;++ch)for(unsigned n=0;n<frames;++n){float wet=fminf(1.f,(float)(s->position+n+1)/s->total),gain=s->previous_capture[i][ch]+wet*(s->capture_gain[i][ch]-s->previous_capture[i][ch]);
    current[ch][n]=((ch?(r?r[n]:0):(l?l[n]:0))+(i==SOURCE_SYNTH&&s->shared_added?s->scratch[(4+ch)*s->capacity+n]:0))*gain;old[ch][n]=v.channel[ch][n]*gain;
   }
   sample_record_audio_source(i,SAMPLE_RECORD_DRY,current[0],current[1],1,1);
   sample_record_audio_source(i,SAMPLE_RECORD_SOURCE_FX,old[0],old[1],1,1);
  }
#endif
  /* SOURCE-OPT1: FX and recorder taps above still advance. An inaudible
   * source contributes nothing to either destination, including during moves. */
  if(s->gain[i][0]==0&&s->gain[i][1]==0&&s->previous[i][0]==0&&s->previous[i][1]==0)continue;
  float steady[2]={0};
  if(settled)for(unsigned ch=0;ch<2;++ch)
   steady[ch]=route_changed?s->gain[i][ch]:s->previous[i][ch]+(s->gain[i][ch]-s->previous[i][ch]);
  for(unsigned n=0;n<frames;++n){
   float wet=settled?1:fminf(1.f,(float)(s->position+n+1)/s->total);
   float output_gate=mixer_buses_source_gate(destination,i,s->output[i],n);
   float old_gate=moved?mixer_buses_source_gate(destination,i,s->old_output[i],n):0;
   float external=1;
   if(i!=SOURCE_SYNTH){
    external=external_before==external_target?external_before:external_before+(external_target-external_before)*fminf(1.f,(float)(n+1)/s->total);
   }
   for(unsigned ch=0;ch<2;++ch){
    if(settled)current[ch][n]=v.channel[ch][n]*steady[ch];
    else if(moved){current[ch][n]=v.channel[ch][n]*s->gain[i][ch]*wet;old[ch][n]=v.channel[ch][n]*s->previous[i][ch]*(1-wet);}
    else current[ch][n]=v.channel[ch][n]*(s->previous[i][ch]+wet*(s->gain[i][ch]-s->previous[i][ch]));
    current[ch][n]*=output_gate;if(moved)old[ch][n]*=old_gate;
    if(i!=SOURCE_SYNTH){current[ch][n]*=external;if(moved)old[ch][n]*=external;}
   }
  }
  if((live||(i==SOURCE_SYNTH&&s->shared_added))&&mixer_buses_accumulate_destination(destination,s->output[i],current[0],current[1])!=MIXER_BUS_OK)return 0;
  if((live||(i==SOURCE_SYNTH&&s->shared_added))&&moved&&mixer_buses_accumulate_destination(destination,s->old_output[i],old[0],old[1])!=MIXER_BUS_OK)return 0;
 }
 s->external_gate=external_before+(external_target-external_before)*fminf(1.f,(float)frames/s->total);
 if(s->position<s->total){s->position+=frames;if(s->position>s->total)s->position=s->total;}
 if(s->position>=s->total&&mixer_buses_applied_revision(s->fx)==s->target)atomic_store_explicit(&s->applied,s->target,memory_order_release);
 return 1;
}
int source_mixer_render(struct source_mixer*s,struct mixer_buses*destination,unsigned frames,int live){
 return source_mixer_render_recording(s,destination,frames,live,-1);
}
void source_mixer_collect(struct source_mixer*s){if(s){mixer_buses_collect(s->fx);source_mixer_update_destroy(atomic_exchange_explicit(&s->retired,NULL,memory_order_acquire));}}
uint64_t source_mixer_applied_revision(const struct source_mixer*s){return s?atomic_load_explicit(&s->applied,memory_order_acquire):0;}
int source_mixer_fx_monitor(struct source_mixer*s,unsigned source,unsigned slot,struct mixer_fx_monitor*out){if(!s)return 0;mixer_buses_monitor(s->fx,source,slot);return out&&mixer_buses_take_monitor(s->fx,out)&&out->channel==source&&out->slot==slot;}

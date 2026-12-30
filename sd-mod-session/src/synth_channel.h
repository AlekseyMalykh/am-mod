#ifndef AM_SYNTH_CHANNEL_H
#define AM_SYNTH_CHANNEL_H
#include "fx_chain.h"
#include <math.h>
#include <stdint.h>
#define AM_SYNTH_CHANNELS 8u
struct am_synth_channel {
 uint64_t id;char name[32];unsigned output;int level,pan;
 unsigned mute,solo,fx_bypass;struct fx_chain_config fx;
 unsigned shared_source; /* Follow Synth Source output and FX in Arrange. */
};
/* Stored values, no DSP/native pointers. The runtime validates at its own rate
 * again before preparing processors. Keep the existing internal EQ+4 FX limit. */
static inline int am_synth_channel_valid(const struct am_synth_channel*c){
 if(!c||!c->id||c->output>8||c->level< -600||c->level>60||c->pan< -50||c->pan>50||c->mute>1||c->solo>1||c->fx_bypass>1||c->shared_source>1||c->fx.count>FX_CHAIN_MAX)return 0;
 for(unsigned i=0;i<c->fx.count;++i){const struct fx_stage*s=c->fx.stage+i;if(s->bypass>1)return 0;
  if(s->kind==FX_STAGE_EXTERNAL){if(!s->external_state||!s->native_id)return 0;continue;}
  if(s->kind==FX_STAGE_EQ){const struct fx_eq_config*e=&s->eq;if(e->count>FX_EQ_MAX_BANDS||e->bypass>1||!isfinite(e->output_db)||e->output_db< -24||e->output_db>12)return 0;
   for(unsigned b=0;b<e->count;++b){const struct fx_eq_band*v=e->band+b;if(!isfinite(v->hz)||v->hz<20||v->hz>20000||!isfinite(v->gain_db)||v->gain_db< -18||v->gain_db>18||!isfinite(v->q)||v->q<.2||v->q>16||v->enabled>1||v->type>FX_EQ_NOTCH)return 0;}
  }else{if(s->kind!=FX_STAGE_NATIVE&&(s->kind!=FX_STAGE_SIDECHAIN||s->native_id!=FX_SIDECHAIN_ID))return 0;
   for(unsigned p=0;p<FX_CHAIN_PARAMETERS;++p)if(!isfinite(s->parameter[p])||s->parameter[p]<0||s->parameter[p]>1)return 0;
  }
 }
 return 1;
}
static inline int am_synth_fx_same(const struct fx_chain_config*a,const struct fx_chain_config*b){
 if(a->count!=b->count)return 0;
 for(unsigned i=0;i<a->count;++i){const struct fx_stage*x=a->stage+i,*y=b->stage+i;if(x->kind!=y->kind||x->bypass!=y->bypass)return 0;
  if(x->kind==FX_STAGE_EQ){if(x->eq.count!=y->eq.count||x->eq.bypass!=y->eq.bypass||x->eq.output_db!=y->eq.output_db)return 0;
   for(unsigned k=0;k<x->eq.count;++k){const struct fx_eq_band*u=x->eq.band+k,*v=y->eq.band+k;if(u->hz!=v->hz||u->gain_db!=v->gain_db||u->q!=v->q||u->type!=v->type||u->enabled!=v->enabled)return 0;}
  }else{if(x->native_id!=y->native_id||x->external_state!=y->external_state)return 0;for(unsigned k=0;k<FX_CHAIN_PARAMETERS;++k)if(x->parameter[k]!=y->parameter[k])return 0;}
 }
 return 1;
}
#endif

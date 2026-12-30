#ifndef AM_FX_AUTOMATION_H
#define AM_FX_AUTOMATION_H
#include "fx_chain.h"
#include "fx_own.h"
#include <math.h>

enum { FX_AUTO_HZ, FX_AUTO_GAIN, FX_AUTO_TYPE, FX_AUTO_Q, FX_AUTO_ENABLED,
       FX_AUTO_BAND_FIELDS, FX_AUTO_OUTPUT=FX_EQ_MAX_BANDS*FX_AUTO_BAND_FIELDS };

static inline int fx_auto_parameter(const struct fx_stage*s,unsigned index)
{
    if(s->kind==FX_STAGE_EQ)
        return index==FX_AUTO_OUTPUT||index/FX_AUTO_BAND_FIELDS<s->eq.count;
    if(s->kind==FX_STAGE_SIDECHAIN)return index>0&&index<=5;
    return s->kind==FX_STAGE_NATIVE&&fx_own_is(s->native_id)&&!fx_own_retired(s->native_id)&&
           index<8&&(s->native_id!=FX_OWN_SHIMMER||(index!=4&&index!=6));
}

static inline uint32_t fx_auto_effect(const struct fx_stage*s)
{
    return s->kind==FX_STAGE_EQ?0:s->native_id;
}

static inline void fx_auto_eq_set(struct fx_eq_config*eq,unsigned index,double value,double rate)
{
    if(index==FX_AUTO_OUTPUT){eq->output_db=-24+36*value;return;}
    struct fx_eq_band *b=&eq->band[index/FX_AUTO_BAND_FIELDS];
    switch(index%FX_AUTO_BAND_FIELDS){
    case FX_AUTO_HZ:b->hz=fmin(rate*.45,20*pow(1000,value));break;
    case FX_AUTO_GAIN:b->gain_db=-18+36*value;break;
    case FX_AUTO_TYPE:b->type=(unsigned)lround(5*value);break;
    case FX_AUTO_Q:b->q=.2*pow(80,value);break;
    case FX_AUTO_ENABLED:b->enabled=value>=.5;break;
    }
}

static inline float fx_auto_eq_value(const struct fx_eq_config*eq,unsigned index)
{
    if(index==FX_AUTO_OUTPUT)return (float)((eq->output_db+24)/36);
    const struct fx_eq_band *b=&eq->band[index/FX_AUTO_BAND_FIELDS];
    switch(index%FX_AUTO_BAND_FIELDS){
    case FX_AUTO_HZ:return (float)(log(b->hz/20)/log(1000));
    case FX_AUTO_GAIN:return (float)((b->gain_db+18)/36);
    case FX_AUTO_TYPE:return (float)b->type/5;
    case FX_AUTO_Q:return (float)(log(b->q/.2)/log(80));
    default:return (float)b->enabled;
    }
}
#endif

#ifndef AM_SYNTH_AUTOMATION_H
#define AM_SYNTH_AUTOMATION_H
#include "arrange_automation.h"
#include "fx_automation.h"
/* Known internal effects have immutable IDs in 0x414d4f01..1b. EQ is code 0.
 * Keep effect type in the lane address so replacement cannot inherit a lane. */
static inline int am_synth_fx_parameter(const struct fx_stage*s,unsigned slot,unsigned field,unsigned*out){
    if(!s||!out||slot>=FX_CHAIN_MAX||field>=64||!fx_auto_parameter(s,field))return 0;
    unsigned code=s->kind==FX_STAGE_EQ?0:s->native_id-0x414d4f00u;
    if(code>FX_OWN_COUNT)return 0;
    *out=(code<<9)|(slot<<6)|field;return 1;
}
static inline int am_synth_fx_field(const struct fx_stage*s,unsigned slot,unsigned parameter,unsigned*out){
    unsigned encoded=0,field=parameter&63u;
    if(!am_synth_fx_parameter(s,slot,field,&encoded)||encoded!=parameter)return 0;
    *out=field;return 1;
}
static inline float am_synth_mix_normalized(unsigned field,float value){
    return fminf(1.f,fmaxf(0.f,field==AM_AUTO_PAN?(value+1)*.5f:(value+60)/66.f));
}
static inline float am_synth_mix_value(unsigned field,float value){
    return field==AM_AUTO_PAN?value*2-1:value*66-60;
}
#endif

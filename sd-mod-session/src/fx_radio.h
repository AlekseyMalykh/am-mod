#ifndef AM_FX_RADIO_H
#define AM_FX_RADIO_H
#include "fx_own.h"
#include <math.h>
#include <stdio.h>
static inline unsigned fx_radio_mode(float v){return (unsigned)(fmaxf(0.f,fminf(1.f,isfinite(v)?v:0.f))*2.999f);}
static inline const char*fx_radio_name(unsigned mode){static const char*const names[]={"Telephone","Walkie","Radio"};return names[mode<3?mode:0];}
static inline float fx_radio_value(unsigned i,float v){
 v=fmaxf(0.f,fminf(1.f,isfinite(v)?v:0.f));
 switch(i){case 0:return (float)fx_radio_mode(v);case 1:case 4:return 100.f*v;
 case 2:return 30.f*v;case 3:return v<=0.f?-200.f:-78.f+54.f*v;default:return -18.f+24.f*v;}
}
static inline void fx_radio_text(unsigned i,float v,char*out,size_t n){
 float x=fx_radio_value(i,v);
 if(i==0)snprintf(out,n,"%s",fx_radio_name((unsigned)x));
 else if(i==1||i==4)snprintf(out,n,"%.0f%%",x);
 else if(i==3&&x<-100.f)snprintf(out,n,"Off");
 else snprintf(out,n,"%+.1f dB",x);
}
#endif

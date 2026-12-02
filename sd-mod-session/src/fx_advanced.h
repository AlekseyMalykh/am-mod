#ifndef AM_FX_ADVANCED_H
#define AM_FX_ADVANCED_H
#include "fx_own.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static inline int fx_advanced_is(uint32_t id){return id>=FX_OWN_DYNAMIC_EQ&&id<=FX_OWN_DEESSER;}
/* Physical ranges shared by DSP, value labels and the illustrated editor. */
static inline float fx_advanced_value(uint32_t id,unsigned i,float v){
 v=fmaxf(0,fminf(1,isfinite(v)?v:0));
 if(id==FX_OWN_DYNAMIC_EQ){switch(i%6){case 0:return 20*powf(1000,v);case 1:return -12+24*v;case 2:return -12+12*v;case 3:return -48+48*v;case 4:return .3f+7.7f*v;default:return 30+570*v;}}
 if(id==FX_OWN_MULTIBAND){if(i==18)return 80+720*v;if(i==19)return 1500+8500*v;if(i==20)return -12+18*v;
  switch(i%6){case 0:return -48+48*v;case 1:return 1+11*v;case 2:return 12*v;case 3:return 1+99*v;case 4:return 30+570*v;default:return 12*v;}}
 if(id==FX_OWN_SPACE_VERB){switch(i){case 0:return .2f+14.8f*v;case 1:return 10+90*v;case 2:return 100*v;case 3:return 200*v;case 4:return 1000+17000*v;case 5:return 100*v;default:return roundf(v*2);}}
 switch(i){case 0:return 2000+10000*v;case 1:return -48+48*v;case 2:return 15*v;case 3:return .3f+2.7f*v;case 4:return .2f+14.8f*v;case 5:return 20+230*v;default:return roundf(v);}
}
static inline void fx_advanced_text(uint32_t id,unsigned i,float n,char*out,size_t size){
 float v=fx_advanced_value(id,i,n);const char*unit="dB";
 if(id==FX_OWN_DYNAMIC_EQ){if(i%6==0)unit="Hz";else if(i%6==4)unit="Q";else if(i%6==5)unit="ms";}
 else if(id==FX_OWN_MULTIBAND){if(i==18||i==19)unit="Hz";else if(i<18&&i%6==1)unit=":1";else if(i<18&&(i%6==3||i%6==4))unit="ms";}
 else if(id==FX_OWN_SPACE_VERB){if(i==6){snprintf(out,size,"%s",v<.5f?"Hall":v<1.5f?"Plate":"Shimmer");return;}unit=i==0?"s":i==3?"ms":i==4?"Hz":"%";}
 else {if(i==6){snprintf(out,size,"%s",v<.5f?"Split":"Wideband");return;}unit=i==0?"Hz":i==3?"oct":i==4||i==5?"ms":"dB";}
 if(!strcmp(unit,"Hz")){if(v>=1000)snprintf(out,size,"%.2f kHz",v*.001f);else snprintf(out,size,"%.0f Hz",v);}
 else snprintf(out,size,"%.1f %s",v,unit);
}
#endif

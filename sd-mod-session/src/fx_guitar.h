#ifndef AM_FX_GUITAR_H
#define AM_FX_GUITAR_H
/* Am MOD guitar pedals (category "Guitar"). Original DSP, invented names.
 * Physical ranges shared by DSP, value labels and the pedal picture. */
#include "fx_own.h"
#include <math.h>
#include <stdio.h>
static inline int fx_guitar_is(uint32_t id){return id>=FX_OWN_GTR_HUSH&&id<=FX_OWN_GTR_COIL;}
static inline int fx_pedal_time_is(uint32_t id){return id>=FX_OWN_GTR_TIDE&&id<=FX_OWN_GTR_COIL;}
static inline float fx_guitar_clamp(float v){return fmaxf(0.f,fminf(1.f,isfinite(v)?v:0.f));}
static inline float fx_guitar_value(uint32_t id,unsigned i,float v){
 v=fx_guitar_clamp(v);
 if(id==FX_OWN_GTR_TIDE)switch(i){
  case 0:return .08f*powf(100.f,v); /* Rate, Hz */
  case 1:return 100.f*v;           /* Depth */
  case 2:return 100.f*v;           /* Mix */
  case 3:return 5.f+20.f*v;        /* Delay, ms */
  case 4:return 100.f*v;           /* Stereo width */
  default:return -18.f+24.f*v;     /* Output, dB */
 }
 if(id==FX_OWN_GTR_ORBIT)switch(i){
  case 0:return .04f*powf(200.f,v); /* Rate, Hz */
  case 1:case 2:return 100.f*v;    /* Depth / Mix */
  case 3:return 75.f*v;            /* Feedback, % */
  case 4:return 200.f*powf(10.f,v); /* Centre, Hz */
  default:return -18.f+24.f*v;
 }
 if(id==FX_OWN_GTR_ECHO)switch(i){
  case 0:return 25.f*powf(60.f,v); /* Time, ms; free-running, no native clock */
  case 1:return 90.f*v;            /* Feedback, % */
  case 2:return 100.f*v;           /* Mix */
  case 3:return 700.f*powf(14.f,v); /* Tone, Hz */
  case 4:return 100.f*v;           /* Ping-pong width */
  default:return -18.f+24.f*v;
 }
 if(id==FX_OWN_GTR_COIL)switch(i){
  case 0:return .3f*powf(20.f,v);   /* Decay, seconds */
  case 1:return 900.f*powf(10.f,v); /* Tone, Hz */
  case 2:return 100.f*v;           /* Mix */
  case 3:return 100.f*v;           /* Dispersion */
  case 4:return 100.f*v;           /* Width */
  default:return -18.f+24.f*v;
 }
 if(id==FX_OWN_GTR_HUSH)switch(i){
  case 0:return -80.f+60.f*v;              /* Threshold, dBFS */
  case 1:return 10.f*powf(100.f,v);        /* Release, ms */
  case 2:return 80.f*v;                    /* Range, dB of attenuation when closed */
  case 3:return .1f*powf(200.f,v);         /* Attack, ms */
  case 4:return 500.f*v;                   /* Hold, ms */
  default:return v<.02f?0.f:40.f*powf(50.f,(v-.02f)/.98f); /* Key: detector high-pass, 0 = Off */
 }
 if(id==FX_OWN_GTR_SQUEEZE)switch(i){
  case 0:return 100.f*v;                   /* Sustain, % */
  case 1:return powf(50.f,v);              /* Attack, ms */
  case 2:return -12.f+24.f*v;              /* Level, dB */
  case 3:return 100.f*v;                   /* Blend, % compressed */
  case 4:return 50.f*powf(20.f,v);         /* Release, ms */
  default:return -6.f+12.f*v;              /* Tone, dB high shelf */
 }
 if(id==FX_OWN_GTR_COPPER)switch(i){
  case 0:return 40.f*v;                    /* Drive, dB */
  case 1:return 1000.f*powf(8.f,v);        /* Tone, Hz low-pass after the clipper */
  case 2:return -20.f+26.f*v;              /* Level, dB */
  case 3:return -12.f+24.f*v;              /* Mid, dB at 800 Hz before the clipper */
  case 4:return 20.f*powf(20.f,v);         /* Bass Cut, Hz */
  default:return 100.f*v;                  /* Mix, % */
 }
 if(id==FX_OWN_GTR_GRAVEL)switch(i){
  case 0:return 50.f*v;                    /* Gain, dB */
  case 1:return 8000.f*powf(1.f/16.f,v);   /* Filter: clockwise = darker, 8 kHz..500 Hz */
  case 2:return -20.f+26.f*v;              /* Level */
  case 3:case 4:return -12.f+24.f*v;       /* Low / Presence */
  default:return v<.02f?-200.f:-80.f+50.f*(v-.02f)/.98f; /* Gate threshold, -200 = Off */
 }
 if(id==FX_OWN_GTR_WOOL)switch(i){
  case 0:return 50.f*v;                    /* Fuzz, dB */
  case 1:return 100.f*v;                   /* Tone: dark..bright, % */
  case 2:return -20.f+26.f*v;              /* Volume */
  case 3:return 100.f*v;                   /* Bias, % (starved, sputtering) */
  case 4:return v<.02f?-200.f:-80.f+50.f*(v-.02f)/.98f; /* Gate */
  default:return 100.f*v;                  /* Mix */
 }
 switch(i){ /* Lift */
  case 0:return 20.f*v;                    /* Gain, dB */
  case 1:return -6.f+12.f*v;               /* Tone, dB tilt */
  case 2:return -20.f+26.f*v;              /* Level, dB */
  case 3:case 4:return -12.f+24.f*v;       /* Bass / Treble, dB */
  default:return v<.5f?0.f:1.f;            /* Mode: Clean / Fat */
 }
}
static inline void fx_guitar_ms(float v,char*out,size_t size){snprintf(out,size,v<10.f?"%.1f ms":"%.0f ms",v);}
static inline void fx_guitar_text(uint32_t id,unsigned i,float n,char*out,size_t size){
 float v=fx_guitar_value(id,i,n);
 if(fx_pedal_time_is(id)){
  int hz=(id==FX_OWN_GTR_TIDE&&i==0)||(id==FX_OWN_GTR_ORBIT&&(i==0||i==4))||
         (id==FX_OWN_GTR_ECHO&&i==3)||(id==FX_OWN_GTR_COIL&&i==1);
  if(i==5)snprintf(out,size,"%+.1f dB",v);
  else if(id==FX_OWN_GTR_COIL&&i==0)snprintf(out,size,"%.2f s",v);
  else if((id==FX_OWN_GTR_ECHO&&i==0)||(id==FX_OWN_GTR_TIDE&&i==3))fx_guitar_ms(v,out,size);
  else if(hz){if(v>=1000.f)snprintf(out,size,"%.1f kHz",v*.001f);else snprintf(out,size,v<10.f?"%.2f Hz":"%.0f Hz",v);}
  else snprintf(out,size,"%.0f%%",v);
  return;
 }
 if(id==FX_OWN_GTR_HUSH){
  if(i==0){snprintf(out,size,"%.0f dB",v);return;}
  if(i==2){snprintf(out,size,"-%.0f dB",v);return;}
  if(i==5){if(v<=0.f)snprintf(out,size,"Off");else if(v>=1000.f)snprintf(out,size,"%.1f kHz",v*.001f);else snprintf(out,size,"%.0f Hz",v);return;}
  fx_guitar_ms(v,out,size);return;
 }
 if(id==FX_OWN_GTR_SQUEEZE){
  if(i==0||i==3){snprintf(out,size,"%.0f%%",v);return;}
  if(i==1||i==4){fx_guitar_ms(v,out,size);return;}
  snprintf(out,size,"%+.1f dB",v);return;
 }
 if(id==FX_OWN_GTR_COPPER||id==FX_OWN_GTR_GRAVEL||id==FX_OWN_GTR_WOOL){
  int hz=(id==FX_OWN_GTR_COPPER&&(i==1||i==4))||(id==FX_OWN_GTR_GRAVEL&&i==1);
  int gate=(id==FX_OWN_GTR_GRAVEL&&i==5)||(id==FX_OWN_GTR_WOOL&&i==4);
  int percent=(id==FX_OWN_GTR_COPPER&&i==5)||(id==FX_OWN_GTR_WOOL&&(i==1||i==3||i==5));
  if(hz){if(v>=1000.f)snprintf(out,size,"%.1f kHz",v*.001f);else snprintf(out,size,"%.0f Hz",v);return;}
  if(gate){if(v<-100.f)snprintf(out,size,"Off");else snprintf(out,size,"%.0f dB",v);return;}
  if(percent){snprintf(out,size,"%.0f%%",v);return;}
  snprintf(out,size,i==0?"+%.1f dB":"%+.1f dB",v);return;
 }
 if(i==5){snprintf(out,size,"%s",v>0.f?"Fat":"Clean");return;}
 snprintf(out,size,i==0?"+%.1f dB":"%+.1f dB",v);
}
#endif

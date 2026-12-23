#ifndef AM_FADER_CURVE_H
#define AM_FADER_CURVE_H
#include <math.h>
/* 0 retains the original AM Mod calibration, 1 uniform dB, 2 uniform
 * amplitude (logarithmic dB), 3 devotes 48 steps to -3..+3 dB. 0 = mute. */
static inline float am_fader_curve_db(unsigned curve,unsigned value){
 if(!value)return -INFINITY;
 if(value>127)value=127;
 if(curve==1)return -60.f+(value-1)*66.f/126.f;
 if(curve==2)return 20.f*log10f(.001f+(value-1)*(powf(10.f,.3f)-.001f)/126.f);
 if(curve==3){
  if(value<=40)return -60.f+(value-1)*48.f/39.f;
  if(value<=64)return -12.f+(value-40)*9.f/24.f;
  if(value<=112)return -3.f+(value-64)*.125f;
  return 3.f+(value-112)*.2f;
 }
 return value<=103?-60.f+(value-1)*60.f/102.f:(value-103)*.25f;
}
static inline float am_fader_curve_position(unsigned curve,float db){
 if(!isfinite(db))return 0;
 db=fmaxf(-60.f,fminf(6.f,db));
 if(curve==1)return 1+(db+60)*126/66;
 if(curve==2)return 1+(powf(10.f,db/20.f)-.001f)*126/(powf(10.f,.3f)-.001f);
 if(curve==3){
  if(db<=-12)return 1+(db+60)*39/48;
  if(db<=-3)return 40+(db+12)*24/9;
  if(db<=3)return 64+(db+3)*8;
  return 112+(db-3)*5;
 }
 return db<=0?1+(db+60)*102/60:103+db*4;
}
#endif

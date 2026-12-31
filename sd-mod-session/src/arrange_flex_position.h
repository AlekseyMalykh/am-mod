#ifndef AM_ARRANGE_FLEX_POSITION_H
#define AM_ARRANGE_FLEX_POSITION_H
#include "arrange_timeline_transport.h"
#include <math.h>
#include <string.h>
#include <stdint.h>
/* Music owner only. Render's first argument is a different object.
 * Export solely a comparison key, never a pointer for later dereference. */
static inline uintptr_t am_flex_click_key(const void*engine,const void*clock){
 if(!engine||!clock)return 0;
 const void*bound=NULL,*metro=NULL,*program=NULL;
 memcpy(&bound,(const char*)engine+0x788,sizeof bound);
 if(bound!=clock)return 0;
 memcpy(&metro,(const char*)engine+0x748,sizeof metro);
 if(!metro)return 0;
 memcpy(&program,(const char*)metro+0x328,sizeof program);
 return program?(uintptr_t)program+0x78:0;
}
/* Value-only JUCE PositionInfo for the exact PCM offset. Split at Loop and
 * tempo boundaries; a ramp is sampled every 32 frames. No UI clock involved. */
static inline int am_arrange_flex_position(const struct am_arrange_timeline_plan*p,
 const struct am_arrange_timeline_span*s,unsigned offset,void*out,unsigned*available){
 if(!p||!s||!out||!available||!p->rate||offset>=s->frames||s->epoch!=p->epoch)return 0;
 long double from,to,seconds,tick,bpm;
 if(!am_arrange_prepared_seconds(&p->tempo,p->from,&from)||
    !am_arrange_prepared_seconds(&p->tempo,p->to,&to)||to<=from)return 0;
 /* Use the same sub-frame tolerance for choosing a slice and reading
  * its position. fmodl alone can leave a mathematically exact wrap at
  * the previous lap's last tick and report the wrong BPM for one slice. */
 const long double tolerance=1e-7L/p->rate;
 long double relative=s->elapsed+(long double)offset/p->rate;
 if(p->looping){
  const long double length=to-from;
  relative=fmodl(relative,length);
  if(relative>=length-tolerance)relative=0;
 }
 seconds=from+relative;
 unsigned playing=p->looping||seconds<to-tolerance;
 if(!playing)seconds=to;
 unsigned segment=0,limit=p->tempo.count;
 while(limit-segment>1){
  unsigned mid=segment+(limit-segment)/2;
  if(p->tempo.segments[mid].seconds<=seconds+tolerance)segment=mid;
  else limit=mid;
 }
 if(playing&&seconds<p->tempo.segments[segment].seconds)
  seconds=p->tempo.segments[segment].seconds;
 if(!am_arrange_prepared_tick(&p->tempo,seconds,&tick)||
    !am_arrange_prepared_bpm(&p->tempo,tick,&bpm))return 0;
 unsigned n=s->frames-offset;
 if(playing){
  long double boundary=to;
  if(limit<p->tempo.count&&p->tempo.segments[limit].seconds<boundary)
   boundary=p->tempo.segments[limit].seconds;
  long double distance=ceill((boundary-seconds)*p->rate-1e-7L);
  if(distance<1)distance=1;
  if(distance<n)n=(unsigned)distance;
  if(p->tempo.segments[segment].slope!=0&&n>32)n=32;
 }
 unsigned char*v=(unsigned char*)out;memset(v,0,88);
 double tempo=(double)bpm,sec=(double)seconds,ppq=(double)(tick/960.L),bar=floor(ppq/4.)*4.;
 int numerator=4,denominator=4;int64_t frame=(int64_t)llroundl(seconds*p->rate);
 memcpy(v,&tempo,8);memcpy(v+8,&numerator,4);memcpy(v+12,&denominator,4);
 memcpy(v+16,&frame,8);memcpy(v+24,&sec,8);memcpy(v+40,&ppq,8);memcpy(v+48,&bar,8);
 v[56]=v[60]=(unsigned char)playing;v[58]=(unsigned char)!!p->looping;
 double loop_from=p->from/960.,loop_to=p->to/960.;memcpy(v+64,&loop_from,8);memcpy(v+72,&loop_to,8);
 *available=n;return 1;
}
#endif

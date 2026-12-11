#include "arrange_tempo_runtime.h"
#include <stdatomic.h>
#include <string.h>
#include <math.h>
static _Atomic unsigned version,count;
static _Atomic int64_t origin,position=-1;
static struct { _Atomic int64_t tick;_Atomic uint64_t bpm;_Atomic unsigned curve; } points[128];
int am_arrange_tempo_publish(const struct am_arrange_tempo_point*p,unsigned n,int64_t from){
 if(n>128||from<0||(n&&!am_arrange_tempo_map_valid(p,n)))return 0;
 atomic_fetch_add_explicit(&version,1,memory_order_acq_rel);
 for(unsigned i=0;i<n;++i){uint64_t bits;memcpy(&bits,&p[i].bpm,8);atomic_store_explicit(&points[i].tick,p[i].tick,memory_order_relaxed);atomic_store_explicit(&points[i].bpm,bits,memory_order_relaxed);atomic_store_explicit(&points[i].curve,p[i].curve,memory_order_relaxed);}
 atomic_store_explicit(&origin,from,memory_order_relaxed);atomic_store_explicit(&count,n,memory_order_relaxed);
 atomic_fetch_add_explicit(&version,1,memory_order_release);return 1;
}
void am_arrange_tempo_position(int64_t local){atomic_store_explicit(&position,local,memory_order_relaxed);}
float am_arrange_tempo_override(float original){
 int64_t local=atomic_load_explicit(&position,memory_order_relaxed);if(local<0)return original;
 for(unsigned attempt=0;attempt<3;++attempt){
  unsigned v=atomic_load_explicit(&version,memory_order_acquire);if(v&1u)continue;
  unsigned n=atomic_load_explicit(&count,memory_order_relaxed);if(!n)return original;
  int64_t at=local+atomic_load_explicit(&origin,memory_order_relaxed),tick=0,next_tick=0;double bpm=0,next_bpm=0;unsigned curve=0;
  for(unsigned i=0;i<n;++i){int64_t t=atomic_load_explicit(&points[i].tick,memory_order_relaxed);uint64_t bits=atomic_load_explicit(&points[i].bpm,memory_order_relaxed);double b;memcpy(&b,&bits,8);
   if(t>at){next_tick=t;next_bpm=b;break;}tick=t;bpm=b;curve=atomic_load_explicit(&points[i].curve,memory_order_relaxed);
  }
  atomic_thread_fence(memory_order_acquire);if(atomic_load_explicit(&version,memory_order_relaxed)!=v)continue;
  if(curve==AM_TEMPO_LINEAR&&next_tick>tick)bpm+=(next_bpm-bpm)*(double)(at-tick)/(next_tick-tick);
  return isfinite(bpm)&&bpm>=20&&bpm<=999?(float)bpm:original;
 }
 return original;
}
int am_arrange_tempo_elapsed(double from,double to,double*out){
 if(!out||!isfinite(from)||!isfinite(to)||from<0||to<0)return 0;
 for(unsigned attempt=0;attempt<3;++attempt){
  unsigned v=atomic_load_explicit(&version,memory_order_acquire);if(v&1u)continue;
  unsigned n=atomic_load_explicit(&count,memory_order_relaxed);if(!n)return 0;
  int64_t start=atomic_load_explicit(&origin,memory_order_relaxed);struct am_arrange_tempo_point p[128];
  for(unsigned i=0;i<n;++i){p[i].tick=atomic_load_explicit(&points[i].tick,memory_order_relaxed);uint64_t bits=atomic_load_explicit(&points[i].bpm,memory_order_relaxed);memcpy(&p[i].bpm,&bits,8);p[i].curve=atomic_load_explicit(&points[i].curve,memory_order_relaxed);}
  atomic_thread_fence(memory_order_acquire);if(atomic_load_explicit(&version,memory_order_relaxed)!=v)continue;
  long double a,b;if(!am_arrange_tick_to_seconds(p,n,from+start,&a)||!am_arrange_tick_to_seconds(p,n,to+start,&b))return 0;
  *out=(double)(b-a);return 1;
 }
 return 0;
}
int am_arrange_tempo_export_position(void*out,const void*native,unsigned rate,uint64_t frames){
 if(!out||!native||!rate)return 0;
 for(unsigned attempt=0;attempt<3;++attempt){
  unsigned v=atomic_load_explicit(&version,memory_order_acquire);if(v&1u)continue;
  unsigned n=atomic_load_explicit(&count,memory_order_relaxed);if(!n)return 0;
  int64_t start=atomic_load_explicit(&origin,memory_order_relaxed);struct am_arrange_tempo_point p[128];
  for(unsigned i=0;i<n;++i){p[i].tick=atomic_load_explicit(&points[i].tick,memory_order_relaxed);uint64_t bits=atomic_load_explicit(&points[i].bpm,memory_order_relaxed);memcpy(&p[i].bpm,&bits,8);p[i].curve=atomic_load_explicit(&points[i].curve,memory_order_relaxed);}
  atomic_thread_fence(memory_order_acquire);if(atomic_load_explicit(&version,memory_order_relaxed)!=v)continue;
  long double begin,tick,bpm;
  if(!am_arrange_tick_to_seconds(p,n,start,&begin)||!am_arrange_seconds_to_tick(p,n,begin+(long double)frames/rate,&tick)||!am_arrange_tempo_at(p,n,tick,&bpm))return 0;
  double ppq=(double)(tick-start)/960.,value=(double)bpm;memcpy(out,native,88);memcpy(out,&value,8);memcpy((char*)out+40,&ppq,8);
  int64_t frame=(int64_t)frames;memcpy((char*)out+16,&frame,8);return 1;
 }
 return 0;
}

#ifndef AM_AUDIO_LOAD_H
#define AM_AUDIO_LOAD_H
#include <stdint.h>
#include <time.h>
enum { AM_LOAD_CALLS, AM_LOAD_WALL, AM_LOAD_CPU, AM_LOAD_MAX_WALL,
 AM_LOAD_MAX_CPU, AM_LOAD_LATE, AM_LOAD_BUDGET, AM_LOAD_FRAMES,
 AM_LOAD_IDLE_CALLS, AM_LOAD_IDLE_CPU, AM_LOAD_KEY, AM_LOAD_INVALID,
 AM_LOAD_CPU_INVALID, AM_LOAD_MAX_PERMILLE, AM_LOAD_VALUES };
enum { AM_LOAD_FULL, AM_LOAD_SYNTH0, AM_LOAD_POINTS=10 };
#ifdef __cplusplus
extern "C" {
#endif
/* One serialized audio producer per point. Point0 includes guard wait and
 * the complete live render. Synth points overlap it; never sum them. */
void am_audio_load_add(unsigned,uint64_t,uint64_t,unsigned,unsigned,unsigned,uint64_t) __attribute__((weak));
int am_audio_load_read(unsigned,uint64_t[AM_LOAD_VALUES]) __attribute__((weak));
int am_audio_load_is_live(void) __attribute__((weak));
#ifdef __cplusplus
}
#endif
static inline uint64_t am_audio_load_clock(clockid_t id){
 struct timespec t;if(clock_gettime(id,&t))return 0;
 return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;
}
#ifdef AM_AUDIO_LOAD_IMPLEMENTATION
#include <stdatomic.h>
#if ATOMIC_LLONG_LOCK_FREE != 2
#error Audio load requires lock-free 64-bit atomics
#endif
static struct { _Atomic uint64_t seq,v[AM_LOAD_VALUES]; } am_load[AM_LOAD_POINTS];
void am_audio_load_add(unsigned point,uint64_t wall,uint64_t cpu,unsigned frames,unsigned rate,unsigned idle,uint64_t key){
 if(point>=AM_LOAD_POINTS)return;
 _Atomic uint64_t*v=am_load[point].v;
 atomic_fetch_add(&am_load[point].seq,1);
 /* Reset on a new instrument state so maxima cannot be attributed to its replacement. */
 if(atomic_load(v+AM_LOAD_KEY)!=key){for(unsigned i=0;i<AM_LOAD_VALUES;++i)atomic_store(v+i,0);atomic_store(v+AM_LOAD_KEY,key);}
 if(!frames||frames>8192||rate<8000||rate>192000)atomic_fetch_add(v+AM_LOAD_INVALID,1);
 else{
  uint64_t budget=(uint64_t)frames*1000000000u/rate;
  atomic_fetch_add(v+AM_LOAD_CALLS,1);atomic_fetch_add(v+AM_LOAD_WALL,wall);
  atomic_store(v+AM_LOAD_BUDGET,budget);atomic_store(v+AM_LOAD_FRAMES,frames);
  uint64_t load=wall>UINT64_MAX/1000?UINT64_MAX:wall*1000/budget;
  if(load>atomic_load(v+AM_LOAD_MAX_PERMILLE))atomic_store(v+AM_LOAD_MAX_PERMILLE,load);
  if(wall>atomic_load(v+AM_LOAD_MAX_WALL))atomic_store(v+AM_LOAD_MAX_WALL,wall);
  if(wall>budget)atomic_fetch_add(v+AM_LOAD_LATE,1);
  if(cpu==UINT64_MAX)atomic_fetch_add(v+AM_LOAD_CPU_INVALID,1);
  else{atomic_fetch_add(v+AM_LOAD_CPU,cpu);if(cpu>atomic_load(v+AM_LOAD_MAX_CPU))atomic_store(v+AM_LOAD_MAX_CPU,cpu);}
  if(idle){atomic_fetch_add(v+AM_LOAD_IDLE_CALLS,1);if(cpu!=UINT64_MAX)atomic_fetch_add(v+AM_LOAD_IDLE_CPU,cpu);}
 }
 atomic_fetch_add(&am_load[point].seq,1);
}
int am_audio_load_read(unsigned point,uint64_t out[AM_LOAD_VALUES]){
 if(point>=AM_LOAD_POINTS||!out)return 0;
 uint64_t seq=atomic_load(&am_load[point].seq);if(seq&1)return 0;
 for(unsigned i=0;i<AM_LOAD_VALUES;++i)out[i]=atomic_load(am_load[point].v+i);
 return seq==atomic_load(&am_load[point].seq);
}
#endif
#endif

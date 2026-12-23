#ifndef AM_AUDIO_RENDER_BUDGET_H
#define AM_AUDIO_RENDER_BUDGET_H
#include <stdatomic.h>
#include <stdint.h>
/* One live audio producer; UI reads relaxed counters. No heap/locks/I/O. */
#if ATOMIC_LLONG_LOCK_FREE != 2
#error Render telemetry requires lock-free 64-bit counters
#endif
struct am_audio_render_budget{_Atomic uint64_t blocks,ns,max_ns,late,budget,max_permille,frames,invalid;};
static inline void am_audio_render_budget_add(struct am_audio_render_budget*s,uint64_t elapsed,unsigned frames,unsigned rate){
 if(!s)return;
 if(!frames||rate<8000||rate>192000){atomic_fetch_add_explicit(&s->invalid,1,memory_order_relaxed);return;}
 uint64_t budget=(uint64_t)frames*1000000000u/rate;
 if(!budget){atomic_fetch_add_explicit(&s->invalid,1,memory_order_relaxed);return;}
 uint64_t load=elapsed>UINT64_MAX/1000?UINT64_MAX:elapsed*1000/budget;
 atomic_fetch_add_explicit(&s->blocks,1,memory_order_relaxed);atomic_fetch_add_explicit(&s->ns,elapsed,memory_order_relaxed);
 if(elapsed>atomic_load_explicit(&s->max_ns,memory_order_relaxed))atomic_store_explicit(&s->max_ns,elapsed,memory_order_relaxed);
 if(load>atomic_load_explicit(&s->max_permille,memory_order_relaxed))atomic_store_explicit(&s->max_permille,load,memory_order_relaxed);
 if(elapsed>budget)atomic_fetch_add_explicit(&s->late,1,memory_order_relaxed);
 atomic_store_explicit(&s->budget,budget,memory_order_relaxed);atomic_store_explicit(&s->frames,frames,memory_order_relaxed);
}
static inline void am_audio_render_budget_read(const struct am_audio_render_budget*s,uint64_t out[8]){
 out[0]=atomic_load_explicit(&s->blocks,memory_order_relaxed);out[1]=atomic_load_explicit(&s->ns,memory_order_relaxed);out[2]=atomic_load_explicit(&s->max_ns,memory_order_relaxed);out[3]=atomic_load_explicit(&s->late,memory_order_relaxed);out[4]=atomic_load_explicit(&s->budget,memory_order_relaxed);out[5]=atomic_load_explicit(&s->max_permille,memory_order_relaxed);out[6]=atomic_load_explicit(&s->frames,memory_order_relaxed);out[7]=atomic_load_explicit(&s->invalid,memory_order_relaxed);
}
#endif

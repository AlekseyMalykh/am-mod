#ifndef AM_AUDIO_CONTINUITY_H
#define AM_AUDIO_CONTINUITY_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { AM_PCM_PRE_MASTER, AM_PCM_POST_MASTER, AM_PCM_DEVICE, AM_PCM_POINTS };
enum { AM_PCM_PHASES=6 };
enum { AM_PCM_BLOCKS, AM_PCM_FRAMES, AM_PCM_ZERO_FRAMES, AM_PCM_ZERO_BLOCKS,
       AM_PCM_MAX_ZERO_RUN, AM_PCM_CURRENT_ZERO_RUN, AM_PCM_NONFINITE,
       AM_PCM_INVALID, AM_PCM_QUIET24_FRAMES, AM_PCM_QUIET24_BLOCKS,
       AM_PCM_MAX_QUIET24_RUN, AM_PCM_CURRENT_QUIET24_RUN, AM_PCM_STATS };
/* Single audio writer per point. Read-only atomic snapshots on UI; no RT I/O. */
void am_pcm_continuity_note(unsigned,const float*,const float*,unsigned,unsigned);
int am_pcm_continuity_read(unsigned,uint64_t[AM_PCM_STATS]);
void am_pcm_continuity_begin(void);
unsigned am_pcm_continuity_frames(void);
void am_pcm_continuity_cadence(uint64_t,uint64_t,unsigned,unsigned);
void am_pcm_continuity_cadence_read(uint64_t[6]);
uint64_t am_pcm_continuity_now(void);
void am_pcm_continuity_phase(unsigned,uint64_t,uint64_t);
void am_pcm_continuity_phase_read(uint64_t[AM_PCM_PHASES*3]);
#ifdef __cplusplus
}
#endif

#ifdef AM_PCM_CONTINUITY_IMPLEMENTATION
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <time.h>
#if ATOMIC_LLONG_LOCK_FREE != 2
#error PCM continuity counters require lock-free 64-bit atomics
#endif
static struct am_pcm_point {
    _Atomic uint64_t seq;
    _Atomic uint64_t v[AM_PCM_STATS];
    uint64_t run,quiet_run;
} am_pcm_points[AM_PCM_POINTS];
static _Atomic uint64_t am_pcm_cadence_stats[6];
static _Atomic uint64_t am_pcm_phase_stats[AM_PCM_PHASES*3];
static _Thread_local unsigned am_pcm_last_frames;
static _Thread_local uint64_t am_pcm_last_start,am_pcm_previous_period;
static void am_pcm_max(_Atomic uint64_t*p,uint64_t n){
    uint64_t old=atomic_load_explicit(p,memory_order_relaxed);
    if(n>old)atomic_store_explicit(p,n,memory_order_relaxed);
}
void am_pcm_continuity_begin(void){am_pcm_last_frames=0;}
unsigned am_pcm_continuity_frames(void){return am_pcm_last_frames;}
void am_pcm_continuity_note(unsigned point,const float*l,const float*r,unsigned n,unsigned clear){
    if(point>=AM_PCM_POINTS)return;
    struct am_pcm_point*p=am_pcm_points+point;
    if(!n||n>8192||clear>1||(!clear&&(!l||!r))){
        atomic_fetch_add_explicit(&p->v[AM_PCM_INVALID],1,memory_order_relaxed);return;
    }
    if(point==AM_PCM_POST_MASTER)am_pcm_last_frames=n;
    atomic_fetch_add_explicit(&p->seq,1,memory_order_acq_rel);
    uint64_t zeros=0,bad=0,longest=p->run,quiet=0,quiet_longest=p->quiet_run;
    for(unsigned i=0;i<n;++i){
        float a=clear?0:l[i],b=clear?0:r[i];
        if(!isfinite(a)||!isfinite(b))++bad;
        if(a==0&&b==0){++zeros;++p->run;if(p->run>longest)longest=p->run;}
        else p->run=0;
        /* Bound for values below one signed PCM24 step; not exact PCM equality. */
        if(isfinite(a)&&isfinite(b)&&fabsf(a)<1.f/8388608.f&&fabsf(b)<1.f/8388608.f){
            ++quiet;++p->quiet_run;if(p->quiet_run>quiet_longest)quiet_longest=p->quiet_run;
        }else p->quiet_run=0;
    }
    atomic_fetch_add_explicit(&p->v[AM_PCM_BLOCKS],1,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_FRAMES],n,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_ZERO_FRAMES],zeros,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_ZERO_BLOCKS],zeros==n,memory_order_relaxed);
    am_pcm_max(&p->v[AM_PCM_MAX_ZERO_RUN],longest);
    atomic_store_explicit(&p->v[AM_PCM_CURRENT_ZERO_RUN],p->run,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_NONFINITE],bad,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_QUIET24_FRAMES],quiet,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->v[AM_PCM_QUIET24_BLOCKS],quiet==n,memory_order_relaxed);
    am_pcm_max(&p->v[AM_PCM_MAX_QUIET24_RUN],quiet_longest);
    atomic_store_explicit(&p->v[AM_PCM_CURRENT_QUIET24_RUN],p->quiet_run,memory_order_relaxed);
    atomic_fetch_add_explicit(&p->seq,1,memory_order_release);
}
int am_pcm_continuity_read(unsigned point,uint64_t out[AM_PCM_STATS]){
    if(point>=AM_PCM_POINTS||!out)return 0;
    struct am_pcm_point*p=am_pcm_points+point;
    uint64_t seq=atomic_load_explicit(&p->seq,memory_order_acquire);
    if(seq&1)return 0;
    for(unsigned i=0;i<AM_PCM_STATS;++i)out[i]=atomic_load_explicit(&p->v[i],memory_order_relaxed);
    atomic_thread_fence(memory_order_acquire);
    return seq==atomic_load_explicit(&p->seq,memory_order_acquire);
}
void am_pcm_continuity_cadence(uint64_t start,uint64_t end,unsigned n,unsigned rate){
    if(!start||end<start||!n||n>8192||rate<8000||rate>192000){
        am_pcm_last_start=0;am_pcm_previous_period=0;return;
    }
    uint64_t period=(uint64_t)n*1000000000u/rate,span=end-start;
    atomic_fetch_add_explicit(am_pcm_cadence_stats,1,memory_order_relaxed);
    am_pcm_max(am_pcm_cadence_stats+1,span);
    if(span>period)atomic_fetch_add_explicit(am_pcm_cadence_stats+2,1,memory_order_relaxed);
    if(am_pcm_last_start&&start>=am_pcm_last_start&&am_pcm_previous_period==period){
        uint64_t interval=start-am_pcm_last_start;
        am_pcm_max(am_pcm_cadence_stats+3,interval);
        if(interval>2*period)atomic_fetch_add_explicit(am_pcm_cadence_stats+4,1,memory_order_relaxed);
    }
    atomic_store_explicit(am_pcm_cadence_stats+5,period,memory_order_relaxed);
    am_pcm_last_start=start;am_pcm_previous_period=period;
}
void am_pcm_continuity_cadence_read(uint64_t out[6]){
    if(out)for(unsigned i=0;i<6;++i)out[i]=atomic_load_explicit(am_pcm_cadence_stats+i,memory_order_relaxed);
}
uint64_t am_pcm_continuity_now(void){
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;
}
void am_pcm_continuity_phase(unsigned point,uint64_t start,uint64_t end){
    if(point>=AM_PCM_PHASES||!start||end<start)return;
    _Atomic uint64_t*p=am_pcm_phase_stats+point*3;
    atomic_fetch_add_explicit(p,1,memory_order_relaxed);
    atomic_fetch_add_explicit(p+1,end-start,memory_order_relaxed);
    am_pcm_max(p+2,end-start);
}
void am_pcm_continuity_phase_read(uint64_t out[AM_PCM_PHASES*3]){
    if(out)for(unsigned i=0;i<AM_PCM_PHASES*3;++i)out[i]=atomic_load_explicit(am_pcm_phase_stats+i,memory_order_relaxed);
}
#endif
#endif

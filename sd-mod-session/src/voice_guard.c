#define _GNU_SOURCE
/* Serialises "release every voice of a sound" with the audio render.
 *
 * Stop pressed twice broadcasts all-sounds-off on the UI thread. Each sound
 * player then walks its active-voice vector (+0x2838) and frees the voices
 * (0x2868eb0) while the audio thread may be inside the same vector in its
 * render loop (0x286c2a0). A voice released by both threads ends up with a
 * NULL owner (SIGSEGV at owner+0x1234) or a destroyed one (pure virtual).
 * Chords keep several voices per sound alive, which makes the window wide.
 *
 * The audio thread holds a recursive lock for the whole engine render
 * (0x18d7630 from the live audio callback); release-all takes the same lock. The UI side
 * keeps its 250 ms whole-render timeout. A separate short Program fence
 * protects admitted Program/voice operations after that timeout without
 * taking the native model/render lock order backwards. */
#include "voice_guard.h"
#define AM_MP_AFFINITY
#define AM_AUDIO_LOAD_IMPLEMENTATION
#include "audio_load.h"
#ifdef MPC_PCM_CONTINUITY
#define AM_PCM_CONTINUITY_IMPLEMENTATION
#include "audio_continuity.h"
#endif
#ifdef MPC_REAR_ROUTING
#include "rear_native.h"
#endif
#include "record_count_in.h"
extern float workflow_main_output_gain(void) __attribute__((weak));
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#define F(p,o,T) (*(T*)((char*)(p)+(o)))
static uintptr_t image,release_original;
static pthread_mutex_t render_lock,program_lock;
static unsigned guard_priority_inheritance;
static _Atomic uint64_t guard_wait[4]; /* calls, sum ns, max ns, waits >100us */
static _Atomic uint64_t guard_late[2];
void voice_guard_late_stats(uint64_t out[2]){
 for(unsigned i=0;i<2;++i)out[i]=atomic_load_explicit(&guard_late[i],memory_order_relaxed);
}
static uint64_t guard_now_ns(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;}
void voice_guard_audio_wait_stats(uint64_t out[5]){
 if(!out)return;
 for(unsigned i=0;i<4;++i)out[i]=atomic_load_explicit(&guard_wait[i],memory_order_relaxed);
 out[4]=guard_priority_inheritance;
}
static int guard_mutex_init(pthread_mutex_t*m){
 pthread_mutexattr_t attr;if(pthread_mutexattr_init(&attr))return 0;
 if(pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE)){pthread_mutexattr_destroy(&attr);return 0;}
 int pi=pthread_mutexattr_setprotocol(&attr,PTHREAD_PRIO_INHERIT)==0;
 int error=pi?pthread_mutex_init(m,&attr):-1;
 if(error){pi=0;pthread_mutexattr_setprotocol(&attr,PTHREAD_PRIO_NONE);error=pthread_mutex_init(m,&attr);}
 pthread_mutexattr_destroy(&attr);return error?0:pi?1:2;
}
static _Thread_local unsigned program_owner_depth;
static _Thread_local unsigned audio_owner_depth;
int am_audio_load_is_live(void){return audio_owner_depth!=0;}


int voice_guard_strict_enabled(void){
#ifdef MPC_ARRANGE_STRICT_VOICE_GUARD
    return image!=0;
#else
    return 0;
#endif
}

int voice_guard_audio_owned(void){
    return audio_owner_depth!=0;
}
static _Atomic unsigned guard_stats[3];

/* Monotonic invalidation generation.
 * Detects loss of render serialization.
 * This is not a native object lifetime lease.
 */
static _Atomic uint64_t lifetime_generation;
static _Atomic unsigned lifetime_unsafe_active;

unsigned voice_guard_lifetime_unsafe_active(void){
    return atomic_load_explicit(
        &lifetime_unsafe_active,
        memory_order_acquire
    );
}


uint64_t voice_guard_lifetime_generation(void){
    return atomic_load_explicit(
        &lifetime_generation,
        memory_order_acquire
    );
}

extern int song_ui_arrange_recording(void) __attribute__((weak));
extern int am_arrange_playback_owns_clock(void) __attribute__((weak));
/* Preserve the native metronome's Off/Record/Play/Both, sound, rate, output,
 * volume and count-in. Only its record gate knows about the custom recorder. */
static void metronome_render(void*m,unsigned offset,void*transport,void*bar,unsigned not_recording){
 /* Independent Arrange already emits sample-positioned clicks. Its native
  * transport may still carry an old Record flag: never emit a second stream. */
 if(am_arrange_playback_owns_clock&&am_arrange_playback_owns_clock())return;
 if(song_ui_arrange_recording&&song_ui_arrange_recording())not_recording=0;
 ((void(*)(void*,unsigned,void*,void*,unsigned))(image+0x21012f0))(m,offset,transport,bar,not_recording);
}
#include "arrange_pad_mix_native.inc"
static void *audio_render(void *engine,void *a,void *b){
    uint64_t start=audio_owner_depth?0:guard_now_ns();
    uint64_t cpu_start=start?am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID):0;
#ifdef MPC_PCM_CONTINUITY
    if(start)am_pcm_continuity_begin();
#endif
    uint64_t before_lock=start?guard_now_ns():0;
    pthread_mutex_lock(&render_lock);
    uint64_t acquired=before_lock?guard_now_ns():0;
    ++audio_owner_depth;



#ifdef MPC_REAR_ROUTING
    void *r=rear_native_process(engine,a,b,(rear_render_fn)(image+0x18d7630));
#else
    void *r=((void*(*)(void*,void*,void*))(image+0x18d7630))(engine,a,b);
#endif
    if(record_count_in_render&&b){int channels=F(b,0,int),frames=F(b,4,int);float**pcm=F(b,0x10,float**);
        if(channels>=2&&channels<=8&&frames>0&&frames<=8192&&pcm&&pcm[0]&&pcm[1]&&record_count_in_render(pcm[0],pcm[1],(unsigned)frames,44100,workflow_main_output_gain?workflow_main_output_gain():1.f))F(b,0x128,unsigned char)&=(unsigned char)~1u;}
#ifdef MPC_PCM_CONTINUITY
    if(start){
        unsigned n=am_pcm_continuity_frames();
        if(n&&b){unsigned channels=F(b,0,unsigned),capacity=F(b,4,unsigned);
            float**pcm=F(b,0x10,float**);unsigned clear=F(b,0x128,unsigned char);
            if(channels>=2&&channels<=8&&capacity>=n&&pcm)
                am_pcm_continuity_note(AM_PCM_DEVICE,pcm[0],pcm[1],n,clear);
            else am_pcm_continuity_note(AM_PCM_DEVICE,NULL,NULL,0,0);
        }
        /* This pinned live device engine runs at 44100 Hz. */
        am_pcm_continuity_cadence(start,guard_now_ns(),n,44100);
    }
#endif
    --audio_owner_depth;
    pthread_mutex_unlock(&render_lock);
    if(start){
        uint64_t cpu_end=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID),end=guard_now_ns();
        unsigned frames=b&&F(b,4,int)>0?(unsigned)F(b,4,int):0;
        /* This hardware live callback runs at44100Hz. Offline/nested
         * renders do not enter this outer scope. */
        if(end>=start)am_audio_load_add(AM_LOAD_FULL,end-start,
            cpu_start&&cpu_end>=cpu_start?cpu_end-cpu_start:UINT64_MAX,
            frames,44100,0,0);
        /* Publish diagnostics after releasing the native voice lock. */
        uint64_t wait=acquired>=before_lock?acquired-before_lock:0;
        atomic_fetch_add_explicit(&guard_wait[0],1,memory_order_relaxed);atomic_fetch_add_explicit(&guard_wait[1],wait,memory_order_relaxed);
        if(wait>100000)atomic_fetch_add_explicit(&guard_wait[3],1,memory_order_relaxed);
        uint64_t peak=atomic_load_explicit(&guard_wait[2],memory_order_relaxed);
        for(unsigned n=0;n<2&&wait>peak;++n)if(atomic_compare_exchange_strong_explicit(&guard_wait[2],&peak,wait,memory_order_relaxed,memory_order_relaxed))break;
        if(frames&&frames<=8192&&end>=start&&end-start>(uint64_t)frames*1000000000ULL/44100){
            atomic_fetch_add_explicit(&guard_late[0],1,memory_order_relaxed);
            if(wait>100000)atomic_fetch_add_explicit(&guard_late[1],1,memory_order_relaxed);
        }
    }
    return r;
}
static void release_all(void *player){
    struct timespec until;clock_gettime(CLOCK_REALTIME,&until);
    until.tv_nsec+=250000000;if(until.tv_nsec>=1000000000){until.tv_nsec-=1000000000;++until.tv_sec;}
#ifdef MPC_ARRANGE_STRICT_VOICE_GUARD
    int locked=pthread_mutex_lock(&render_lock)==0;

    /* Experimental strict serialization.
     * Never enter native Release All without the lock.
     */
    if(!locked)
        _exit(122);
#else
    int locked=pthread_mutex_timedlock(&render_lock,&until)==0;
#endif
    atomic_fetch_add_explicit(&guard_stats[locked?0:1],1,memory_order_relaxed);
    if(!locked){
        atomic_fetch_add_explicit(
            &lifetime_unsafe_active,1,
            memory_order_acq_rel
        );

        atomic_fetch_add_explicit(
            &lifetime_generation,1,
            memory_order_acq_rel
        );
    }

    /* Do not replace the outer timed lock by an unconditional wait: a UI
     * writer may own the native model mutex that audio is waiting to enter.
     * Program scope begins only after that admission, so it remains free in
     * this lock-order case. It fences the short active-voice operations. */
    if(pthread_mutex_lock(&program_lock))_exit(122);
    ((void(*)(void*))release_original)(player);
    pthread_mutex_unlock(&program_lock);

    if(!locked){
        atomic_fetch_sub_explicit(
            &lifetime_unsafe_active,1,
            memory_order_release
        );
    }

    if(locked)pthread_mutex_unlock(&render_lock);
}
/* Other non-audio threads that start or stop voices (the Chords
 * arpeggiator timer) take the same lock as the render. No-op until installed. */
void voice_guard_lock(void){if(image)pthread_mutex_lock(&render_lock);}
void voice_guard_unlock(void){if(image)pthread_mutex_unlock(&render_lock);}
int voice_guard_program_enter(void){if(!image||!audio_owner_depth)return 0;if(pthread_mutex_lock(&program_lock))return 0;++program_owner_depth;return 1;}
void voice_guard_program_leave(void){if(!program_owner_depth)return;--program_owner_depth;pthread_mutex_unlock(&program_lock);}
int voice_guard_program_owned(void){return program_owner_depth!=0;}
void voice_guard_stats(unsigned out[3]){for(int i=0;i<3;++i)out[i]=atomic_load_explicit(&guard_stats[i],memory_order_relaxed);}
static int patch_bl(uintptr_t site,uintptr_t target,uintptr_t to){
    uint32_t want=0x94000000u|((uint32_t)((target-site)/4)&0x3ffffffu);
    if(F((void*)site,0,uint32_t)!=want)return 0;
    int64_t d=(int64_t)to-(int64_t)site;
    if(d< -0x8000000||d>=0x8000000)return 0;
    void *page=(void*)(site&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE))_exit(121);
    F((void*)site,0,uint32_t)=0x94000000u|((uint32_t)(d/4)&0x3ffffffu);
    __builtin___clear_cache((char*)site,(char*)site+4);
    if(mprotect(page,4096,PROT_READ|PROT_EXEC))_exit(121);
    return 1;
}
int voice_guard_install(uintptr_t base){
    if(image)return image==base;
    if(!base||sysconf(_SC_PAGESIZE)!=4096)return 0;
    const uint32_t expected[]={0xd503233f,0xa9bd7bfd,0x910003fd,0xa90153f3};
    void *entry=(void*)(base+0x2868eb0);
    if(memcmp(entry,expected,sizeof(expected)))return 0;
    const uintptr_t site=0x14e9cfc;
    if(F((void*)base,site,uint32_t)!=(0x94000000u|((uint32_t)((0x18d7630-site)/4)&0x3ffffffu)))return 0;
    const uintptr_t pad_voice_site=0x286c318;
    if(F((void*)base,pad_voice_site,uint32_t)!=(0x94000000u|((uint32_t)((0x221ee10-pad_voice_site)/4)&0x3ffffffu)))return 0;
    const uintptr_t metro_site=0x21259c0;
    if(F((void*)base,metro_site,uint32_t)!=(0x94000000u|((uint32_t)((0x21012f0-metro_site)/4)&0x3ffffffu)))return 0;
    const uint32_t metro_expected[]={0xd503233f,0xd10143ff,0xf0028305,0xf941cca5};
    if(memcmp((void*)(base+0x21012f0),metro_expected,sizeof metro_expected))return 0;
    int render_init=guard_mutex_init(&render_lock);if(!render_init)return 0;
    int program_init=guard_mutex_init(&program_lock);if(!program_init){pthread_mutex_destroy(&render_lock);return 0;}
    guard_priority_inheritance=render_init==1&&program_init==1;
    /* Relay page within BL range of the render call sites. */
    void *relay=MAP_FAILED;
    for(uintptr_t off=0x7700000;off-site<0x7ff0000;off+=0x10000){
        relay=mmap((void*)(base+off),4096,PROT_READ|PROT_WRITE,
            MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
        if(relay!=MAP_FAILED)break;
    }
    if(relay==MAP_FAILED)return 0;
    /* +0: relay to audio_render. +32: original release-all prologue + jump back. */
    const uint32_t jump[]={0xd503245f,0x58000070,0xd61f0200,0xd503201f};
    memcpy(relay,jump,sizeof(jump));F(relay,16,uintptr_t)=(uintptr_t)audio_render;
    uint32_t original[]={0xd503245f,expected[0],expected[1],expected[2],expected[3],0x58000070,0xd61f0200,0xd503201f};
    memcpy((char*)relay+32,original,sizeof(original));F(relay,64,uintptr_t)=base+0x2868ec0;
    memcpy((char*)relay+96,jump,sizeof jump);F(relay,112,uintptr_t)=(uintptr_t)metronome_render;
    memcpy((char*)relay+128,jump,sizeof jump);F(relay,144,uintptr_t)=(uintptr_t)arrange_pad_voice_render;
    __builtin___clear_cache(relay,(char*)relay+160);
    if(mprotect(relay,4096,PROT_READ|PROT_EXEC)){munmap(relay,4096);return 0;}
    image=base;release_original=(uintptr_t)relay+32;
    if(!patch_bl(base+site,base+0x18d7630,(uintptr_t)relay))_exit(121);
    if(!patch_bl(base+metro_site,base+0x21012f0,(uintptr_t)relay+96))_exit(121);
    if(!patch_bl(base+pad_voice_site,base+0x221ee10,(uintptr_t)relay+128))_exit(121);
    void *page=(void*)((uintptr_t)entry&~(uintptr_t)4095);
    if(mprotect(page,4096,PROT_READ|PROT_WRITE))_exit(121);
    const uint32_t hook[]={0x58000050,0xd61f0200};memcpy(entry,hook,8);F(entry,8,uintptr_t)=(uintptr_t)release_all;
    __builtin___clear_cache(entry,(char*)entry+16);
    if(mprotect(page,4096,PROT_READ|PROT_EXEC))_exit(121);
    fprintf(stderr,"VOICE_GUARD RENDER_RELEASE_SERIALISED priority_inheritance=%u\n",guard_priority_inheritance);
    return 1;
}

#define _GNU_SOURCE
#include "mixer_live.h"
#ifdef MPC_SAMPLE_LIVE_TUNER
#include "sample_live_tuner.h"
#endif
#ifdef MPC_USB_AUDIO
#include "usb_audio.h"
#endif
#ifdef MPC_LOOP_FEEDBACK
#include "sample_playing.h"
#endif
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <stdatomic.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include "audio_render_budget.h"
#if ATOMIC_POINTER_LOCK_FREE != 2 || ATOMIC_INT_LOCK_FREE != 2
#error Native Mixer attachment requires lock-free pointers/counters
#endif
static struct am_audio_render_budget render_budget;
static uint64_t render_now_ns(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;}
void mixer_live_native_budget(uint64_t out[8]){if(out)am_audio_render_budget_read(&render_budget,out);}
static uintptr_t image;
static struct mixer_live_ops ops;
static _Atomic(struct mixer_live*) attached;
static _Atomic(struct mixer_live*) retired;
static _Atomic unsigned callbacks;
static _Atomic uint64_t binding_epoch = 1, attached_epoch;
static atomic_flag binding_lock = ATOMIC_FLAG_INIT;
static struct mixer_native_binding binding, attached_binding;
static uint64_t clock_serial;
static _Thread_local uint64_t clock_scope,clock_epoch;
static _Thread_local double clock_rate;
/* The engine's root list holds the SubmixProgram, not the kit: the kit
 * DrumProgram is the one rendered through the Program entry inside the live
 * callsite. AuxPrograms (preview/monitor) render there too and stay native.
 * Learned on the live audio thread, one block behind for the pre-render check. */
static _Thread_local void *block_kit;
static _Thread_local unsigned block_kits;
static void *kit;
static _Atomic uintptr_t kit_vptr;
uintptr_t mixer_live_kit_vptr(void){return atomic_load(&kit_vptr);}
void mixer_live_kit_vptr_hint(uintptr_t v){uintptr_t zero=0;if(v)atomic_compare_exchange_strong(&kit_vptr,&zero,v);}
/* Optional offline export through the Mixer (mixer_stems.c). */
__attribute__((weak)) int mixer_stems_offline_block(void*engine,void*clock,unsigned frames,uintptr_t program_vptr);
static void note_program(void *p)
{
    if(!clock_scope||!p||*(uintptr_t*)p==image+0x6e3abc8)return;
    if(!block_kits){block_kit=p;block_kits=1;}
    else if(block_kit!=p)block_kits=2;
}
static int position(void *out)
{
    void *app=*(void**)(image+0x71e3dc8);
    if(!app||*(uintptr_t*)app!=image+0x6e07288)return 0;
    void *audio=*(void**)((char*)app+0xd8);
    if(!audio||*(uintptr_t*)audio!=image+0x6e0c430)return 0;
    void *core=*(void**)((char*)audio+0x148);
    if(!core||*(uintptr_t*)core!=image+0x6e0cf38)return 0;
    void *playhead=*(void**)((char*)core+0x490);
    if(!playhead||*(uintptr_t*)playhead!=image+0x6d8a418)return 0;
    if(!((int(*)(void*,void*))(image+0x13ad070))(playhead,out))return 0;
    double bpm,seconds,ppq,bar;unsigned numerator,denominator;int64_t frame;
    memcpy(&bpm,out,8);memcpy(&numerator,(char*)out+8,4);memcpy(&denominator,(char*)out+12,4);
    memcpy(&frame,(char*)out+16,8);memcpy(&seconds,(char*)out+24,8);
    memcpy(&ppq,(char*)out+40,8);memcpy(&bar,(char*)out+48,8);
    return isfinite(bpm)&&bpm>=20&&bpm<=999&&numerator>=1&&numerator<=32&&
        denominator>=1&&denominator<=64&&!(denominator&(denominator-1))&&
        frame>-(INT64_C(1)<<55)&&frame<(INT64_C(1)<<55)&&isfinite(seconds)&&isfinite(ppq)&&isfinite(bar);
}
int mixer_live_native_input_position(void*out){return image&&out?position(out):0;}
int mixer_live_native_position(uint64_t epoch,void *out,uint64_t *block)
{
    if(!out||!block||!clock_scope||clock_epoch!=epoch||epoch!=atomic_load(&binding_epoch))return 0;
    *block=clock_scope;return position(out);
}
static int same_binding(const struct mixer_native_binding *a,const struct mixer_native_binding *b)
{
    return a->epoch == b->epoch && a->engine == b->engine && a->program == b->program &&
        a->rate == b->rate && a->capacity == b->capacity;
}
static void *ptr(void*,unsigned);
static struct mixer_native_binding observe(void *engine,unsigned frames)
{
    struct mixer_native_binding result = {0};
    result.epoch = atomic_load_explicit(&binding_epoch,memory_order_acquire);
    void *mixer = ptr(engine,0x110);
    if (!mixer || !frames || frames > 8192) return result;
    uintptr_t first = (uintptr_t)ptr(mixer,0x100);
    uintptr_t end = (uintptr_t)ptr(mixer,0x108);
    /* The Sample kit has one native Program. Other graphs stay unavailable
     * until their complete multi-Program routing is supported. */
    if (!first || end < first || end - first != sizeof(void*)) return result;
    void *submix,*program = kit;
    memcpy(&submix,(void*)first,sizeof(submix));
    if (!submix || !program) return result;
    /* Program ctor28ce220 constructs its Instrument base at+78.
     *277157c reads that base's sample-rate property at638, then passes it to
     * the native buffer allocator. Read on the render owner while valid. */
    /* Rate/capacity come from the live root Program (same engine format), so
     * the learned kit pointer is only compared, never dereferenced here. */
    void *property = ptr(submix,0x78+0x638);
    if (!property) return result;
    float rate;
    memcpy(&rate,(char*)property+0x50,sizeof(rate));
    unsigned capacity;
    memcpy(&capacity,(char*)property+0xa8,sizeof(capacity));
    if (!isfinite(rate) || rate < 8000 || rate > 192000 ||
        capacity < frames || capacity > 8192) return result;
    result.engine = engine;
    result.program = program;
    result.rate = rate;
    result.capacity = capacity;
    return result;
}
static void publish_binding(const struct mixer_native_binding *next)
{
    if (atomic_flag_test_and_set_explicit(&binding_lock,memory_order_acquire)) return;
    if (next->epoch == atomic_load_explicit(&binding_epoch,memory_order_acquire)) binding = *next;
    atomic_flag_clear_explicit(&binding_lock,memory_order_release);
}
static void engine(void*p,void*c,unsigned n)
{
    atomic_fetch_add_explicit(&callbacks,1,memory_order_seq_cst);
    struct mixer_live*s=atomic_load_explicit(&attached,memory_order_seq_cst);
    uint64_t expected = atomic_load_explicit(&attached_epoch,memory_order_acquire);
    uintptr_t caller = (uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    uint64_t previous_scope=clock_scope,previous_epoch=clock_epoch;
    double previous_rate=clock_rate;
    clock_scope=caller==image+0x18dc010?++clock_serial:0;
    clock_epoch=atomic_load(&binding_epoch);
    clock_rate=clock_scope?observe(p,n).rate:0;
#ifdef MPC_SAMPLE_LIVE_TUNER
    if(clock_scope)sample_live_tuner_clock(n,(unsigned)clock_rate);
#endif
    void *previous_kit=block_kit;unsigned previous_kits=block_kits;
    block_kit=NULL;block_kits=0;
    if(s&&expected){
        if(caller!=image+0x18dc010)s=NULL;
        else{
            struct mixer_native_binding current=observe(p,n);
            if(!same_binding(&current,&attached_binding) ||
               expected!=atomic_load_explicit(&binding_epoch,memory_order_acquire))s=NULL;
        }
    }
    uint64_t render_started=clock_scope?render_now_ns():0;
    int mixed=0;
    if (!s && mixer_stems_offline_block && (caller == image + 0x18b98c0 || caller == image + 0x18b5570) &&
        mixer_stems_offline_block(p,c,n,atomic_load(&kit_vptr))) goto finished;
    if(s)mixed=mixer_live_render(s,p,c,n);else ops.engine(p,c,n);
finished:
#ifndef MPC_USB_AUDIO
    (void)mixed;
#endif
#ifdef MPC_USB_AUDIO
    if(caller==image+0x18dc010&&usb_audio_enabled()){
        void*out=ops.final_output(p);
        unsigned channels=0,capacity=0;if(out){memcpy(&channels,out,4);memcpy(&capacity,(char*)out+4,4);}
        if(out&&channels==2&&capacity>=n&&n<=AM_USB_CAPACITY){
            float **master=ptr(out,16);const float *tap[AM_USB_CHANNELS]={0};
            if(master&&master[0]&&master[1]){
                if(!*((unsigned char*)out+0x128)){tap[0]=master[0];tap[1]=master[1];}
                for(unsigned bus=0;bus<8;++bus){struct mixer_pcm_view v;
                    if(s&&mixed&&mixer_live_bus_view(s,bus,&v)&&v.frames==n){tap[2+2*bus]=v.channel[0];tap[3+2*bus]=v.channel[1];}}
                usb_audio_capture(tap,n);
            }
        }
    }
#endif
    /* Only the real live callsite may discover a session. Offline renderers
     * call the same entry from18b556c/18b98bc and have independent lifetimes. */
    if (caller == image + 0x18dc010) {
        kit=block_kits==1?block_kit:NULL;
#ifdef MPC_LOOP_FEEDBACK
        if(!kit)sample_playing_render(NULL);
#endif
        if(kit)atomic_store(&kit_vptr,*(uintptr_t*)kit);
        struct mixer_native_binding current = observe(p,n);
        current.clock_valid=position(current.position);
        publish_binding(&current);
    }
    if(render_started){uint64_t end=render_now_ns();if(end>=render_started)am_audio_render_budget_add(&render_budget,end-render_started,n,(unsigned)clock_rate);}
    clock_scope=previous_scope;clock_epoch=previous_epoch;clock_rate=previous_rate;
    block_kit=previous_kit;block_kits=previous_kits;
    atomic_fetch_sub_explicit(&callbacks,1,memory_order_seq_cst);
}
static void program(void*p,void*c,unsigned n){
 note_program(p);
 mixer_live_program(&ops.route,p,c,n);
#ifdef MPC_LOOP_FEEDBACK
 if(clock_scope&&block_kits==1&&block_kit==p)sample_playing_render(p);
#endif
}
extern unsigned music_fx_mode_active(void) __attribute__((weak));
static int sum(void*i,void*s,void*d,const void*r,unsigned n){
 uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
#ifdef MPC_SAMPLE_LIVE_TUNER
 /* Read only the proven live Pad sum ABI. Capture the selected Sound before
  * routing; offline rendering and other native Instruments never feed it. */
 if(clock_scope&&caller==image+0x286bf48&&i&&s&&n&&n<=8192&&clock_rate>=8000&&clock_rate<=192000){
  void *program=ptr(i,0x2310);unsigned pad,channels,capacity;
  memcpy(&pad,(char*)i+0x2168,4);memcpy(&channels,s,4);memcpy(&capacity,(char*)s+4,4);
  if(pad<128&&(channels==1||channels==2)&&capacity>=n){
   unsigned silent=*((unsigned char*)s+0x128);float **pcm=ptr(s,16);
   if(silent==1)sample_live_tuner_push((uintptr_t)program,pad,NULL,NULL,n,(unsigned)clock_rate);
   else if(!silent&&pcm&&pcm[0]&&(channels==1||pcm[1]))
    sample_live_tuner_push((uintptr_t)program,pad,pcm[0],channels==1?pcm[0]:pcm[1],n,(unsigned)clock_rate);
  }
 }
#endif
 /* Only the pinned DrumProgram Pad callsite owns this Instrument ABI. This
  * runs before Mixer capture and also on startup, detach and recovery. Stock
  * and every other native sum retain their original destinations. */
 if(caller==image+0x286bf48 && music_fx_mode_active && music_fx_mode_active()){
  d=mixer_route_pad_destination(&ops.route,i,d);
  if(!d)return 1; /* An unavailable direct output must not feed stock Knob FX. */
 }
 return mixer_route_sum(&ops.route,i,s,d,r,n);
}
static void stage(void*p,void*b,unsigned n,unsigned s){mixer_route_stage(&ops.route,p,b,n,s);}
static void*ptr(void*p,unsigned offset){void*v;memcpy(&v,(char*)p+offset,8);return v;}
static void*final_output(void*e)
{
    void*owner=ptr(e,0x110),*router=owner?ptr(owner,0x130):NULL;
    if(!router)return NULL;
    const unsigned route[8]={2,0,3,0,0,1,0x3f800000,0};return ops.route.resolve(router,route);
}
struct hook {unsigned offset;uint32_t expected[6];void*callback;void*original;};
int mixer_live_native_install(uintptr_t base)
{
    if(image)return image==base;
    if(!base||sysconf(_SC_PAGESIZE)!=4096)return 0;
    struct hook hooks[]={
        {0x2226fb0,{0xd503233f,0xa9be7bfd,0x910003fd,0xa90153f3,0xaa0003f3,0x2a0203f4},engine,NULL},
        {0x286be30,{0xd503233f,0xd10303ff,0xb00247c1,0xf941cc21,0xa9067bfd,0x910183fd},program,NULL},
        {0x2769bf0,{0xd503233f,0xa9bc7bfd,0x52800000,0x910003fd,0xa90153f3,0xaa0103f3},sum,NULL},
        {0x276a310,{0xd503233f,0xa9bc7bfd,0xd2800604,0x910003fd,0xa90153f3,0x93407c73},stage,NULL}
    };
    for(unsigned i=0;i<4;++i)if(memcmp((void*)(base+hooks[i].offset),hooks[i].expected,24))return 0;
    unsigned char*memory=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)return 0;
    for(unsigned i=0;i<4;++i){unsigned char*t=memory+i*128;hooks[i].original=t;
        uint32_t code[12]={0xd503245f};memcpy(code+1,hooks[i].expected,24);
        /* BTI + six stolen instructions + absolute continuation. Only the
         * Program prologue has PC-relative ADRP; relocate it via literal x1. */
        if(i==1)code[3]=0x58000161; /* ldr x1,[pc+44] -> literal at56 */
        code[7]=0x58000070;code[8]=0xd61f0200;code[9]=0xd503201f;
        memcpy(t,code,40);uintptr_t continuation=base+hooks[i].offset+24;
        memcpy(t+40,&continuation,8);
        uintptr_t guard_page=base+0x7164000;memcpy(t+56,&guard_page,8);
        /* ldr at28 needs literal40: encoded imm3 above. */
    }
    __builtin___clear_cache((char*)memory,(char*)memory+512);
    if(mprotect(memory,4096,PROT_READ|PROT_EXEC)){munmap(memory,4096);return 0;}
    unsigned protected_count=0;
    for(;protected_count<4;++protected_count){uintptr_t page=(base+hooks[protected_count].offset)&~(uintptr_t)4095;
        if(mprotect((void*)page,4096,PROT_READ|PROT_WRITE))break;
    }
    if(protected_count!=4){
        for(unsigned i=0;i<protected_count;++i)if(mprotect((void*)((base+hooks[i].offset)&~(uintptr_t)4095),4096,PROT_READ|PROT_EXEC))_exit(121);
        munmap(memory,4096);return 0;
    }
    ops.engine=(void(*)(void*,void*,unsigned))hooks[0].original;
    ops.route.render=(void(*)(void*,void*,unsigned))hooks[1].original;
    ops.route.sum=(int(*)(void*,void*,void*,const void*,unsigned))hooks[2].original;
    ops.route.stage=(void(*)(void*,void*,unsigned,unsigned))hooks[3].original;
    ops.route.buffer=(void*(*)(void*,unsigned long))(base+0x276abc0);
    ops.route.buffer_count=(unsigned long(*)(void*))(base+0x276abe0);
    ops.route.resolve=(void*(*)(void*,const void*))(base+0x18ccbc0);ops.final_output=final_output;
    for(unsigned i=0;i<4;++i){uint32_t code[]={0xd503245f,0x58000070,0xd61f0200,0xd503201f};
        void*entry=(void*)(base+hooks[i].offset);memcpy(entry,code,16);memcpy((char*)entry+16,&hooks[i].callback,8);
        __builtin___clear_cache(entry,(char*)entry+24);
    }
    for(unsigned i=0;i<4;++i)if(mprotect((void*)((base+hooks[i].offset)&~(uintptr_t)4095),4096,PROT_READ|PROT_EXEC))_exit(121);
    image=base;return 1;
}
const struct mixer_live_ops*mixer_live_native_ops(void){return image?&ops:NULL;}
uintptr_t mixer_live_native_image(void){return image;}
int mixer_live_native_attach(struct mixer_live*s)
{
    if(!image||atomic_load_explicit(&retired,memory_order_acquire))return 0;
    if (s) atomic_store_explicit(&attached_epoch,0,memory_order_release);
    struct mixer_live*old=atomic_exchange_explicit(&attached,s,memory_order_seq_cst);
    if(old&&old!=s)atomic_store_explicit(&retired,old,memory_order_release);
    return 1;
}
struct mixer_live*mixer_live_native_take_retired(void)
{
    if(atomic_load_explicit(&callbacks,memory_order_seq_cst))return NULL;
    return atomic_exchange_explicit(&retired,NULL,memory_order_acquire);
}

int mixer_live_native_binding(struct mixer_native_binding *out)
{
    if (!out) return 0;
    if (atomic_flag_test_and_set_explicit(&binding_lock,memory_order_acquire)) return -1;
    *out = binding;
    atomic_flag_clear_explicit(&binding_lock,memory_order_release);
    return out->engine && out->epoch == atomic_load_explicit(&binding_epoch,memory_order_acquire);
}
void mixer_live_native_invalidate(void)
{
#ifdef MPC_USB_AUDIO
    usb_audio_reset();
#endif
    atomic_fetch_add_explicit(&binding_epoch,1,memory_order_acq_rel);
}
int mixer_live_native_attach_binding(struct mixer_live *session,const struct mixer_native_binding *source)
{
    if (!session || !source || !source->epoch || !source->engine || !source->program || !image ||
        atomic_load_explicit(&retired,memory_order_acquire) ||
        atomic_load_explicit(&attached,memory_order_acquire) ||
        atomic_load_explicit(&callbacks,memory_order_seq_cst)) return 0;
    if (atomic_flag_test_and_set_explicit(&binding_lock,memory_order_acquire)) return 0;
    int valid = source->epoch == atomic_load_explicit(&binding_epoch,memory_order_acquire) &&
        same_binding(source,&binding);
    if (valid) {
        attached_binding = *source;
        atomic_store_explicit(&attached_epoch,source->epoch,memory_order_release);
        atomic_store_explicit(&attached,session,memory_order_seq_cst);
    }
    atomic_flag_clear_explicit(&binding_lock,memory_order_release);
    return valid;
}

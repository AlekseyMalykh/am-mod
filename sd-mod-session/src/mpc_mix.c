#define _GNU_SOURCE
#include "mpc_mix.h"
#include "music_settings.h"
#include <dlfcn.h>
#include <stdatomic.h>
#include <stddef.h>
#include <unistd.h>
#ifndef AM_MIX_LIBRARY
#define AM_MIX_LIBRARY "/run/mpc-trial-app/mpc-mix-bridge.so"
#endif
static _Atomic int active,status;
static int (*capture)(void*,void*,void*,const void*,unsigned);
static long (*write_pcm)(void*,const void*,unsigned long);
static void (*paint)(void*,void*),(*volume)(unsigned),(*invalidate)(void);
static unsigned (*bridge_status)(void);
static void *alsa;
static void *lookup(const char *name){return alsa?dlsym(alsa,name):NULL;}
int am_mpc_mix_init(uintptr_t image,void *mix){
 if(!music_mpc_mix())return 1;
 atomic_store(&status,4);
 if(!image||!mix||music_usb_audio()||!access("/run/mpc-trial-app/usb-audio-18.active",F_OK))return 0;
 alsa=dlopen("libasound.so.2",RTLD_NOW|RTLD_NOLOAD);
 if(!alsa)return 0;
 void *library=dlopen(AM_MIX_LIBRARY,RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);
 if(!library)return 0;
 struct host {uint32_t abi,size;uintptr_t image;void *mix;void*(*lookup)(const char*);};
 int (*start)(const struct host*);*(void**)(&start)=dlsym(library,"am_mix_bridge_start");
 *(void**)(&capture)=dlsym(library,"am_mix_bridge_sum");
 *(void**)(&write_pcm)=dlsym(library,"am_mix_bridge_write");
 *(void**)(&paint)=dlsym(library,"am_mix_bridge_paint");
 *(void**)(&volume)=dlsym(library,"am_mix_bridge_volume");
 *(void**)(&invalidate)=dlsym(library,"am_mix_bridge_invalidate");
 *(void**)(&bridge_status)=dlsym(library,"am_mix_bridge_status");
 if(!start||!capture||!write_pcm||!paint||!volume||!invalidate||!bridge_status)return 0;
 struct host h={1,sizeof(h),image,mix,lookup};
 if(!start(&h))return 0;
 atomic_store_explicit(&active,1,memory_order_release);atomic_store(&status,1);return 1;
}
int am_mpc_mix_active(void){return atomic_load_explicit(&active,memory_order_acquire);}
int am_mpc_mix_status(void){return am_mpc_mix_active()?(int)bridge_status():atomic_load(&status);}
int am_mpc_mix_sum(void*a,void*b,void*c,const void*d,unsigned n){return capture(a,b,c,d,n);}
long am_mpc_mix_write(void*p,const void*b,unsigned long n){return write_pcm(p,b,n);}
void am_mpc_mix_paint(void*p,void*g){if(am_mpc_mix_active())paint(p,g);}
void am_mpc_mix_volume(unsigned v){if(am_mpc_mix_active()&&v<=127)volume(v);}
void am_mpc_mix_invalidate(void){if(am_mpc_mix_active())invalidate();}

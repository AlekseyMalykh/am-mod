
#define _GNU_SOURCE
#include <assert.h>
#include <stdatomic.h>
#include <stdarg.h>
#include <time.h>
#include "src/memory_guard.h"
static uint64_t fixture_used=727*AM_MEMORY_MIB,fixture_limit=1024*AM_MEMORY_MIB,fixture_available=800*AM_MEMORY_MIB,fixture_ms=1000;
static unsigned arrange_stops,native_stops,redraws,labels;
static void song_ui_memory_stop(void){++arrange_stops;}
static void phone_native_transport_stop(void){++native_stops;}
static void fixture_sample(uint64_t*u,uint64_t*l,uint64_t*a){*u=fixture_used;*l=fixture_limit;*a=fixture_available;}
#define am_memory_guard_sample fixture_sample
static int fixture_clock(int id,struct timespec*t){(void)id;fixture_ms+=101;t->tv_sec=fixture_ms/1000;t->tv_nsec=(fixture_ms%1000)*1000000;return 0;}
#define clock_gettime fixture_clock
static void *transport_display=(void*)1;
static void redraw(void*p,uint64_t x,uint64_t y){assert(p==(void*)1&&x==0&&y==(((uint64_t)240<<32)|320));++redraws;}
#define FN(offset,type) ((type)redraw)
static void colour(void*g,uint32_t c){(void)g;(void)c;}
static void rect(void*g,int x,int y,int w,int h){(void)g;assert(x>=0&&y>=0&&x+w<=320&&y+h<=240);}
static void text(void*g,const char*t,int x,int y,int w,int h,int f){(void)g;(void)x;(void)y;(void)w;(void)h;(void)f;if(!strcmp(t,"LOW MEMORY")||!strcmp(t,"Playback stopped. Project stays open."))++labels;}
#include "src/ui_controls.h"
#define MPC_POWER_BUTTON 1
static int powering_off;
static int power_control_busy(void){return powering_off;}
#include "src/memory_guard_ui.inc"

int main(void){
 char stats[]="inactive_file 104857600\nfile_dirty 10485760\nfile_writeback 5242880\n";
 FILE*cache=fmemopen(stats,strlen(stats),"r");assert(cache);
 assert(am_memory_cache_credit(cache,931*AM_MEMORY_MIB,800*AM_MEMORY_MIB)==64*AM_MEMORY_MIB);
 rewind(cache);assert(!am_memory_cache_credit(cache,931*AM_MEMORY_MIB,200*AM_MEMORY_MIB));fclose(cache);
 struct am_memory_guard g={0};
 assert(!am_memory_guard_update(&g,867*AM_MEMORY_MIB,1024*AM_MEMORY_MIB,800*AM_MEMORY_MIB));
 assert(am_memory_guard_update(&g,896*AM_MEMORY_MIB,1024*AM_MEMORY_MIB,800*AM_MEMORY_MIB));
 char path[1100];char good[]="0::/system.slice/mpc-clone-trial-v1-clone.service\n";FILE*f=fmemopen(good,strlen(good),"r");assert(am_memory_cgroup_path(f,path,sizeof path));fclose(f);assert(!strcmp(path,"/sys/fs/cgroup/system.slice/mpc-clone-trial-v1-clone.service"));
 char bad[]="0::/../../wrong\n";f=fmemopen(bad,strlen(bad),"r");assert(!am_memory_cgroup_path(f,path,sizeof path));fclose(f);
 music_ui_memory_tick();assert(!arrange_stops&&!native_stops&&!atomic_load(&memory_blocked));
 fixture_used=896*AM_MEMORY_MIB;music_ui_memory_tick();assert(arrange_stops==1&&native_stops==1&&atomic_load(&memory_notice)&&atomic_load(&memory_blocked)&&redraws);
 powering_off=1;memory_guard_paint(0);assert(!labels);
 assert(!music_ui_memory_gate(0x0e,1)&&atomic_load(&memory_blocked));
 powering_off=0;memory_guard_paint(0);assert(labels==2);
 for(unsigned i=0;i<20;++i)music_ui_memory_tick();assert(arrange_stops==1&&native_stops==1);
 assert(music_ui_memory_gate(0x52,1));assert(music_ui_memory_gate(0x52,0));
 assert(music_ui_memory_gate(0x50,1));assert(music_ui_memory_gate(0x50,0));
 assert(!music_ui_memory_gate(0x51,1));assert(!music_ui_memory_gate(6,1));
 music_ui_memory_tick();assert(music_ui_memory_gate(0x0e,1));assert(music_ui_memory_gate(0x0e,0));music_ui_memory_tick();assert(!atomic_load(&memory_notice)&&atomic_load(&memory_blocked));
 assert(music_ui_memory_gate(0x52,1));music_ui_memory_tick();assert(atomic_load(&memory_notice));
 fixture_used=880*AM_MEMORY_MIB;music_ui_memory_tick();assert(atomic_load(&memory_blocked));
 fixture_used=872*AM_MEMORY_MIB;music_ui_memory_tick();assert(!atomic_load(&memory_notice));assert(!atomic_load(&memory_blocked));assert(music_ui_memory_gate(0x52,0));assert(!music_ui_memory_gate(0x52,1));
 fixture_used=920*AM_MEMORY_MIB;music_ui_memory_tick();assert(arrange_stops==2&&native_stops==2);
 fixture_used=600*AM_MEMORY_MIB;music_ui_memory_tick();assert(!atomic_load(&memory_blocked));fixture_available=127*AM_MEMORY_MIB;music_ui_memory_tick();assert(arrange_stops==3&&native_stops==3);
 puts("PASS actual UI guard: ordinary Arrange/native Stop once, global warning draw, B3 dismissal, paired Play/Rec block, hysteresis, recovery without restart/exit");
}

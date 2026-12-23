#define _GNU_SOURCE
#define AM_AUDIO_LOAD_IMPLEMENTATION
#include "src/audio_load.h"
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <stdio.h>
static void*writer(void*unused){(void)unused;for(unsigned i=0;i<20000;++i)am_audio_load_add(3,3000000,100000,128,44100,1,42);return NULL;}
int main(int argc,char**argv){
 (void)argv;
 if(argc>1){cpu_set_t cpu;CPU_ZERO(&cpu);CPU_SET(1,&cpu);assert(!sched_setaffinity(0,sizeof cpu,&cpu));assert(!setpriority(PRIO_PROCESS,0,19));}
 uint64_t v[AM_LOAD_VALUES];
 am_audio_load_add(0,3000000,100000,128,44100,0,0);
 assert(am_audio_load_read(0,v)&&v[AM_LOAD_LATE]==1&&v[AM_LOAD_BUDGET]==2902494&&v[AM_LOAD_MAX_CPU]==100000);
 am_audio_load_add(0,2902494,UINT64_MAX,128,44100,0,0);
 assert(am_audio_load_read(0,v)&&v[AM_LOAD_LATE]==1&&v[AM_LOAD_CPU_INVALID]==1);
 am_audio_load_add(0,1,1,0,44100,0,0);assert(am_audio_load_read(0,v)&&v[AM_LOAD_CALLS]==2&&v[AM_LOAD_INVALID]==1);
 am_audio_load_add(1,4000000,3500000,128,44100,1,12);
 am_audio_load_add(1,100,50,128,44100,0,13);
 assert(am_audio_load_read(1,v)&&v[AM_LOAD_KEY]==13&&v[AM_LOAD_MAX_WALL]==100&&v[AM_LOAD_IDLE_CALLS]==0);
 pthread_t thread;assert(!pthread_create(&thread,NULL,writer,NULL));
 for(unsigned i=0;i<20000;++i)if(am_audio_load_read(3,v)){
  assert(v[AM_LOAD_WALL]==v[AM_LOAD_CALLS]*3000000);
  assert(v[AM_LOAD_CPU]==v[AM_LOAD_CALLS]*100000);
  assert(v[AM_LOAD_IDLE_CALLS]==v[AM_LOAD_CALLS]);
 }
 assert(!pthread_join(thread,NULL));assert(am_audio_load_read(3,v)&&v[AM_LOAD_CALLS]==20000);
 assert(!am_audio_load_read(AM_LOAD_POINTS,v));
 uint64_t start=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID);
 for(unsigned i=0;i<100000;++i){
  uint64_t w=am_audio_load_clock(CLOCK_MONOTONIC),c=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID);
  c=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID)-c;w=am_audio_load_clock(CLOCK_MONOTONIC)-w;
  am_audio_load_add(2,w,c,128,44100,1,1);
 }
 uint64_t elapsed=am_audio_load_clock(CLOCK_THREAD_CPUTIME_ID)-start;
 printf("PASS coherent load snapshots, independent CPU/wall, deadlines, idle, state replacement; overhead_ns=%.2f\n",elapsed/100000.);
}

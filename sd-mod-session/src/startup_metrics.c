#define _GNU_SOURCE
#include "startup_metrics.h"
#include <stdatomic.h>
#include <stdint.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#ifndef AM_STARTUP_METRICS_PATH
#define AM_STARTUP_METRICS_PATH "/run/mpc-trial-app/startup-metrics.txt"
#endif
_Static_assert(ATOMIC_LLONG_LOCK_FREE==2,"Startup metrics must not lock audio");
static _Atomic unsigned long long stamps[AM_START_COUNT];
static unsigned written;
/* Audio only stores its first monotonic timestamp; no allocation or file I/O. */
void am_startup_mark(unsigned stage){
 if(stage>=AM_START_COUNT||atomic_load_explicit(&stamps[stage],memory_order_relaxed))return;
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return;
 unsigned long long value=(unsigned long long)t.tv_sec*1000000000ull+t.tv_nsec,zero=0;
 if(value)atomic_compare_exchange_strong_explicit(&stamps[stage],&zero,value,memory_order_release,memory_order_relaxed);
}
__attribute__((constructor)) static void loaded(void){am_startup_mark(AM_START_LIBRARY);}
/* UI timer owns the bounded journal. Timestamps record the event, not this drain. */
void am_startup_metrics_flush(void){
 static const char*const names[]={"library_loaded","first_ui_paint_callback",
  "ui_paint_after_project_load","first_live_audio_block_completed","project_workspace_ready"};
 for(unsigned i=0;i<AM_START_COUNT;++i){
  if(written&(1u<<i))continue;
  unsigned long long stamp=atomic_load_explicit(&stamps[i],memory_order_acquire);if(!stamp)continue;
  int fd=open(AM_STARTUP_METRICS_PATH,O_WRONLY|O_APPEND|O_CREAT|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);
  if(fd<0)continue;
  char line[160];int n=snprintf(line,sizeof line,"STARTUP_METRIC mono_ns=%llu phase=%s\n",stamp,names[i]);
  ssize_t done;do{done=write(fd,line,(size_t)n);}while(done<0&&errno==EINTR);
  if(done==n)written|=1u<<i;
  close(fd);
 }
}

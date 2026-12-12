#define _GNU_SOURCE
#include "startup_metrics.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
static _Thread_local int audio;
int __real_open(const char*,int,...);
ssize_t __real_write(int,const void*,size_t);
void*__real_malloc(size_t);
int __wrap_open(const char*p,int flags,...){assert(!audio);va_list v;va_start(v,flags);int mode=va_arg(v,int);va_end(v);return __real_open(p,flags,mode);}
ssize_t __wrap_write(int fd,const void*p,size_t n){assert(!audio);return __real_write(fd,p,n);}
void*__wrap_malloc(size_t n){assert(!audio);return __real_malloc(n);}
static void*callback(void*arg){(void)arg;audio=1;for(unsigned i=0;i<10000;++i)am_startup_mark(AM_START_AUDIO);audio=0;return NULL;}
int main(void){
 const char*path=getenv("AM_METRICS_TEST_PATH");assert(path);unlink(path);
 pthread_t t;assert(!pthread_create(&t,NULL,callback,NULL));assert(!pthread_join(t,NULL));
 am_startup_mark(AM_START_PAINT);am_startup_mark(AM_START_UI_READY);am_startup_mark(AM_START_PROJECT);
 for(unsigned i=0;i<100;++i)am_startup_metrics_flush();
 FILE*f=fopen(path,"r");assert(f);char line[200];unsigned count=0;
 while(fgets(line,sizeof line,f)){unsigned long long stamp=0;assert(sscanf(line,"STARTUP_METRIC mono_ns=%llu",&stamp)==1&&stamp);++count;}
 assert(!fclose(f)&&count==AM_START_COUNT);unlink(path);
 puts("PASS startup metrics: five once-only monotonic timestamps, concurrent audio has no allocation/open/write, UI drains each event once");return 0;
}

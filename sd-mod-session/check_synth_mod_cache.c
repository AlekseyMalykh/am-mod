#define _POSIX_C_SOURCE 200809L
#include "src/synth.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
extern void old_am_synth_param_set(unsigned,unsigned);
extern void old_am_synth_note(unsigned,unsigned,int);
extern void old_am_synth_render_add(float*,float*,unsigned);
static float a[1024],b[1024],c[1024],d[1024];
static uint64_t cpu(void){struct timespec t;assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;}
static void parameter(unsigned p,unsigned v){am_synth_param_set(p,v);old_am_synth_param_set(p,v);}
static void note(unsigned n,unsigned v,int on){am_synth_note(n,v,on);old_am_synth_note(n,v,on);}
int main(int argc,char**argv){
 (void)argv;
 for(unsigned i=0;i<8;++i)note(36+i*5,70+i*7,1);
 for(unsigned preset=0;preset<12;++preset){
  parameter(0,preset%4);parameter(11,preset%3);parameter(12,50);parameter(13,75);parameter(14,90);parameter(15,110);parameter(16,preset%3);parameter(17,3);parameter(22,3);parameter(23,90);parameter(25,40);parameter(26,preset%2?40:0);parameter(27,preset%2?50:0);parameter(35,preset%4);
  const unsigned sizes[]={37,128,256,512,1024};
  for(unsigned size=0;size<5;++size)for(unsigned block=0;block<8;++block){unsigned n=sizes[size];memset(a,0,sizeof a);memset(b,0,sizeof b);memset(c,0,sizeof c);memset(d,0,sizeof d);am_synth_render_add(a,b,n);old_am_synth_render_add(c,d,n);assert(!memcmp(a,c,n*sizeof(float))&&!memcmp(b,d,n*sizeof(float)));}
 }
 puts("PASS bit-identical production PCM: 8 voices, all waves/LFO shapes, 37/128/256/512/1024 frames, unison, noise, drive, filter modulation and fallback");
 if(argc>1){
  parameter(11,0);parameter(12,0);parameter(13,0);parameter(15,127);parameter(16,0);parameter(26,0);parameter(27,0);
  unsigned activity=am_synth_instance_activity(0);unsigned value=am_synth_param_get(1);
  uint64_t before=cpu();for(unsigned i=0;i<1000000;++i)old_am_synth_param_set(1,value);uint64_t old_set=cpu()-before;
  before=cpu();for(unsigned i=0;i<1000000;++i)am_synth_param_set(1,value);uint64_t new_set=cpu()-before;
  assert(am_synth_instance_activity(0)==activity);
  printf("BENCH host unchanged parameter: baseline_ns=%llu optimized_ns=%llu ratio=%.4f\n",(unsigned long long)old_set,(unsigned long long)new_set,(double)new_set/old_set);
  unsigned loops=600;before=cpu();for(unsigned i=0;i<loops;++i)old_am_synth_render_add(c,d,512);uint64_t baseline=cpu()-before;
  before=cpu();for(unsigned i=0;i<loops;++i)am_synth_render_add(a,b,512);uint64_t optimized=cpu()-before;
  printf("BENCH host same 8-voice preset: baseline_ns=%llu optimized_ns=%llu ratio=%.4f\n",(unsigned long long)baseline,(unsigned long long)optimized,(double)optimized/baseline);
 }
 for(unsigned i=0;i<8;++i)note(36+i*5,0,0);
 for(unsigned block=0;block<100;++block){memset(a,0,sizeof a);memset(b,0,sizeof b);memset(c,0,sizeof c);memset(d,0,sizeof d);am_synth_render_add(a,b,512);old_am_synth_render_add(c,d,512);assert(!memcmp(a,c,512*sizeof(float))&&!memcmp(b,d,512*sizeof(float)));}
 puts("PASS matching release tails after optimization");
}

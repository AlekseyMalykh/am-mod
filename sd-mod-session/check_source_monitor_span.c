#define _POSIX_C_SOURCE 200809L
#include "src/source_channel.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static float l[8192],r[8192],a[8192],b[8192];
static double now_us(void){struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));return t.tv_sec*1e6+t.tv_nsec/1000.;}
int main(int argc,char**argv){
 assert(argc==2);source_channel_reset();
 if(!strcmp(argv[1],"bench")){
  for(unsigned size=128;size<=8192;size*=8){
   double start=now_us();for(unsigned i=0;i<20000;++i){assert(source_monitor_begin(size));assert(!source_monitor_end());}
   printf("SPAN_BENCH frames=%u mean_us=%.6f\n",size,(now_us()-start)/20000.);
  }
  return 0;
 }
 FILE*out=fopen(argv[1],"wb");assert(out);unsigned spans[]={8192,1,128,17,1024,256,8192,1,8192};
 for(unsigned cycle=0;cycle<27;++cycle){unsigned n=spans[cycle%9];int fill=cycle%3==0;
  assert(!source_monitor_begin(0)&&!source_monitor_begin(8193));assert(source_monitor_begin(n));assert(!source_monitor_begin(8192));
  for(unsigned i=0;i<n;++i){l[i]=i%7==0?NAN:(float)((int)(i%23)-11)*.031f;r[i]=i%11==0?INFINITY:-l[i];a[i]=b[i]=.125f;}
  source_monitor_external_monitor(cycle%2);
  if(fill){source_monitor_accumulate(SOURCE_SYNTH,l,r,n,44100);source_monitor_accumulate(SOURCE_REAR_STEREO,r,l,n,44100);}
#ifdef MPC_MULTI_INPUT_STAGE2
  for(unsigned ch=0;ch<SOURCE_CHANNELS;++ch){const float*x=NULL,*y=NULL;int have=source_monitor_input(ch,n,&x,&y);assert(have==fill);
   if(have){assert(fwrite(x,sizeof(float),n,out)==n);assert(fwrite(y,sizeof(float),n,out)==n);}
  }
#endif
  assert(!source_monitor_mix(a,b,n==8192?8191:n+1,1));assert(source_monitor_mix(a,b,n,1));
  for(unsigned i=0;i<n;++i){assert(isfinite(a[i])&&isfinite(b[i]));if(!fill)assert(a[i]==0&&b[i]==0);}
  assert(fwrite(a,sizeof(float),n,out)==n&&fwrite(b,sizeof(float),n,out)==n);
  for(unsigned ch=0;ch<SOURCE_CHANNELS;++ch){float p[2];source_channel_peaks(ch,p);assert(fwrite(p,sizeof(float),2,out)==2);}
  assert(!source_monitor_mix(a,b,n,1));assert(source_monitor_end());
 }
 assert(!fclose(out));puts("PASS monitor span: shrinking/growing blocks, no stale PCM, raw-source masks, nonfinite input, identical peaks, single consumption");return 0;
}

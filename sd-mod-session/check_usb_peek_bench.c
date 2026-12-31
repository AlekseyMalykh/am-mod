#define _POSIX_C_SOURCE 200809L
#include "src/usb_audio.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
static float data[18][1024],out[8192*18];
static const float *inputs[18];
static double now(void){
 struct timespec t;
 clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);
 return t.tv_sec*1e9+t.tv_nsec;
}
int main(void){
 for(unsigned c=0;c<18;c++){
  inputs[c]=data[c];
  for(unsigned f=0;f<1024;f++)data[c][f]=c*1024+f;
 }
 usb_audio_enable(1);
 usb_audio_capture(inputs,1);
 assert(!usb_audio_peek(out,1));
 for(unsigned n=32;n<=1024;n*=2){
  unsigned loops=8000000/n;
  usb_audio_capture(inputs,n);
  double start=now();
  for(unsigned i=0;i<loops;i++)assert(usb_audio_peek(out,n)==n);
  printf("%u %.1f ns/peek\n",n,(now()-start)/loops);
  usb_audio_consume(n);
 }
}

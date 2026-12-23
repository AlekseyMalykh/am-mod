#define _GNU_SOURCE
#ifndef MIXER_SOURCE
#define MIXER_SOURCE "src/mixer_live.c"
#endif
#include MIXER_SOURCE
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
static pthread_barrier_t barrier;
static const float offline_pcm=0.25f,live_pcm=-0.5f;
static void*offline(void*unused){
 (void)unused;
 mixer_live_out_l=mixer_live_out_r=&offline_pcm;mixer_live_out_frames=31;
 pthread_barrier_wait(&barrier);pthread_barrier_wait(&barrier);
 assert(mixer_live_out_l==&offline_pcm&&mixer_live_out_r==&offline_pcm&&mixer_live_out_frames==31);
 return NULL;
}
int main(void){
 assert(!pthread_barrier_init(&barrier,NULL,2));pthread_t thread;assert(!pthread_create(&thread,NULL,offline,NULL));
 pthread_barrier_wait(&barrier);
 mixer_live_out_l=mixer_live_out_r=&live_pcm;mixer_live_out_frames=8192;
 pthread_barrier_wait(&barrier);assert(!pthread_join(thread,NULL));
 assert(mixer_live_out_l==&live_pcm&&mixer_live_out_frames==8192);
 pthread_barrier_destroy(&barrier);
 puts("PASS simultaneous live/offline callbacks cannot replace each other's PCM pointer or frame count");return 0;
}

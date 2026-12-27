#include "repeat_gesture.h"
#ifndef AM_REPEAT_NOW_MS
static uint64_t repeat_host_now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
#define AM_REPEAT_NOW_MS repeat_host_now_ms()
#endif
static _Atomic uint64_t repeat_host;
void music_ui_repeat_host_cancel(void){atomic_store(&repeat_host,0);atomic_store(&repeat_held,0);}
void music_ui_repeat_host_requested(unsigned down){
 uint64_t state=atomic_load(&repeat_host),next,now=AM_REPEAT_NOW_MS;
 do{next=am_repeat_gesture_edge(state,down,now);}while(!atomic_compare_exchange_weak(&repeat_host,&state,next));
}
int music_ui_repeat_host_owned(void){return (atomic_load(&repeat_host)&1u)!=0;}

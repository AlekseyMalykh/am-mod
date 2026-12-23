#include "src/voice_guard.c"
#include <assert.h>
static void*fake_engine(void*engine,void*a,void*b){
 assert(am_audio_load_is_live());
 if(engine==(void*)1)audio_render((void*)2,a,b);
 struct timespec delay={0,5000000};nanosleep(&delay,NULL);
 return b;
}
int main(void){
 assert(guard_mutex_init(&render_lock));
 image=(uintptr_t)fake_engine-0x18d7630;
 _Alignas(8) unsigned char output[0x130]={0};F(output,0,int)=2;F(output,4,int)=128;
 assert(!am_audio_load_is_live());assert(audio_render((void*)1,NULL,output)==output);
 assert(!am_audio_load_is_live());
 uint64_t v[AM_LOAD_VALUES];assert(am_audio_load_read(0,v));
 assert(v[AM_LOAD_CALLS]==1&&v[AM_LOAD_LATE]==1&&v[AM_LOAD_FRAMES]==128);
 assert(v[AM_LOAD_WALL]>=10000000&&v[AM_LOAD_CPU]<v[AM_LOAD_WALL]);
 puts("PASS real guarded hook: complete wall/CPU, outer-only nested render,44100Hz budget, live scope ends");
}

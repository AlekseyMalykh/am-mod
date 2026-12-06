#define main unused_fx_main
#include "check_fx_native.c"
#undef main
#include "src/music_lighting.h"
#include <pthread.h>
static void property(void*p){
 memset(p,0,0x58);*(void**)((char*)p+8)=(char*)p+8;*(void**)((char*)p+16)=(char*)p+8;
 assert(!pthread_mutex_init((pthread_mutex_t*)((char*)p+0x20),NULL));
}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);music_lighting_init(base);
 _Alignas(8) unsigned char props[0x300]={0},layer[0x100]={0};
 property(props+0x38);property(props+0x1d8);property(props+0x2a8);
 *(uintptr_t*)layer=base+0x6e10a60;*(void**)(layer+0xe8)=props;
 *(int*)(props+0x228)=-1;
 assert(!music_lighting_levels_tune_toggle());music_lighting_created(layer);
 unsigned on,mode,origin;assert(music_lighting_levels_tune_toggle());
 assert(music_lighting_levels_state(&on,&mode,&origin)&&on&&mode==1&&origin==3);
 /* Execute actual native Tune processor against these real property values. */
 _Alignas(8) unsigned char event[64]={0};
 ((void(*)(void*,int,void*))(base+0x21472f0))(props,7,event);
 assert(((int(*)(void*,int,int))(base+0x27e4230))(event+0x14,0,0)==4);
 assert(music_lighting_levels_tune_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&!on);
 assert(music_lighting_levels_tune_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&on);
 assert(music_lighting_chop_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&on&&mode==8);
 for(unsigned k=0;k<128;++k){memset(event,0,sizeof event);((void(*)(void*,int,void*))(base+0x21472f0))(props,(int)k,event);
  assert(((int(*)(void*,int,int))(base+0x27e4230))(event+0x14,15,0)==(int)k+1);}
 assert(music_lighting_chop_toggle());assert(music_lighting_levels_state(&on,&mode,&origin)&&!on);
 music_lighting_destroyed(layer);memset(layer,0xa5,sizeof layer);assert(!music_lighting_levels_tune_toggle());
 puts("PASS actual native observable setters toggle Tune without Sample screen: Off/On/Off/On, default reference, real processor pitch and 128 Chop values, destroyed layer rejected");
}

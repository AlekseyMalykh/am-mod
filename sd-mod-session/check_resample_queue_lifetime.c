#define main legacy_fx_main
#include "check_fx_native.c"
#undef main
#include "src/resample_queue.h"
#include <pthread.h>
static unsigned ticks;
static int tick(void*p){assert(p==&ticks);++ticks;return 0;}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);
 _Alignas(8) unsigned char owner[0x260]={0},context[0x100]={0},slots[8][0xc0]={0};
 *(void**)(context+0x48)=owner;*(uint64_t*)(owner+0x1d8)=8;*(void**)(owner+0x1d8+0x30)=slots;
 for(unsigned i=0;i<8;++i){*(uintptr_t*)(slots[i])=base+0xb57a7c;*(uintptr_t*)(slots[i]+8)=base+0x15265b0;}
 FN(0xf406b0,void(*)(void*))(owner+0x220);uint64_t reader=0;
 for(unsigned test=0;test<3;++test){struct resample_queue*q=resample_queue_create(base,context,tick,&ticks);assert(q);uint64_t write=*(uint64_t*)(owner+0x1d8+0x20);unsigned before=ticks;
  assert(resample_queue_wake(q)&&resample_queue_status(q)==1&&*(unsigned*)(context+0x50)==1&&!resample_queue_destroy(q));
  if(test==1)resample_queue_stop(q);
  if(test==2)assert(FN(0x2b59000,unsigned(*)(void*,uintptr_t))(slots[write],(uintptr_t)(context+0x48))==1);
  FN(0x2b59200,void(*)(void*,uint64_t*))(owner+0x1d8,&reader);assert(!resample_queue_destroy(q));
  FN(0x2b58c70,void(*)(void*))(owner+0x1d8);
  assert(*(unsigned*)(context+0x50)==0&&ticks==before+(test==0));fprintf(stderr,"QUEUE test=%u status=%d counter=%u reader=%llu read=%llu write=%llu\n",test,resample_queue_status(q),*(unsigned*)(context+0x50),(unsigned long long)reader,(unsigned long long)*(uint64_t*)(owner+0x1d8+0x18),(unsigned long long)*(uint64_t*)(owner+0x1d8+0x20));assert(resample_queue_status(q)==(test==0?0:test==1?-2:-1)&&resample_queue_destroy(q));
 }
 assert(!pthread_mutex_destroy((pthread_mutex_t*)(owner+0x220)));
 puts("PASS real native queue: execute, Cancel and native purge release Copy counter exactly once; queue storage retained until native functor reclaim; no callback after Cancel/purge");
}

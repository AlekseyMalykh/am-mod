#ifndef AM_ARRANGEMENT_TIMING_H
#define AM_ARRANGEMENT_TIMING_H
#include <stdint.h>
#include <string.h>
static inline int arrangement_native_required_bars(uintptr_t image,void*seq,int64_t ticks){
 if(!image||!seq||ticks<=0)return 0;
 void*signatures=((void*(*)(void*))(image+0x29becf0))((char*)seq+0xe0);
 if(!signatures)return 0;
 void*first;memcpy(&first,(char*)signatures+0x30,sizeof first);
 if(!first||first==(char*)signatures+0x30)return 0;
 struct arrangement_bbt {int bar,beat,tick;};
 struct arrangement_bbt end=((struct arrangement_bbt(*)(void*,int64_t))(image+0x29bf230))(signatures,ticks);
 if(end.bar<0||end.bar>128||end.beat<0||end.tick<0)return 0;
 return end.bar+(end.beat!=0||end.tick!=0);
}
#endif

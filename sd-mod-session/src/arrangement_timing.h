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
/* Bars remain the native signature-map capacity. Playback length is a separate
 * observable tick property: stock 295e58c / 295d6a8 assign it through 13bc290.
 * Seq 128 is private Arrange material; a sub-bar Loop must not play its rounded
 * bar padding while Arrange/PCM already wrap at the requested tick. */
static inline int arrangement_native_playback_length(uintptr_t image,void*seq,int bars,int64_t exact){
 if(!image||!seq||bars<1||bars>128||exact<0)return 0;
 int index;memcpy(&index,(char*)seq+0x480,sizeof index);if(index!=127)return 1;
 void*signatures=((void*(*)(void*))(image+0x29becf0))((char*)seq+0xe0);
 if(!signatures)return 0;
 int end[3]={bars,0,0};int64_t capacity=((int64_t(*)(void*,const int*))(image+0x29bf150))(signatures,end);
 int64_t ticks=exact?exact:capacity;if(ticks<1||ticks>capacity)return 0;
 ((void(*)(void*,int64_t))(image+0x13bc290))((char*)seq+0x2f8,ticks);
 return ((int64_t(*)(void*))(image+0x29571f0))(seq)==ticks;
}
#endif

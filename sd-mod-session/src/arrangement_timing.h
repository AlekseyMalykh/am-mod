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
 void(*set)(void*,int64_t)=(void(*)(void*,int64_t))(image+0x13bc290);
 set((char*)seq+0x2f8,ticks);
 /* The native player wraps at Sequence Loop End, not total length:
  * 213abc0..213ac94 reads 2957210 / 2957200 and subtracts end-start.
  * These are Sequence properties, distinct from the per-track Clip bounds.
  * A stopped Continue must never change this range to its entry offset. */
 set((char*)seq+0x350,0);set((char*)seq+0x3a8,ticks);
 return ((int64_t(*)(void*))(image+0x29571f0))(seq)==ticks
     &&((int64_t(*)(void*))(image+0x2957200))(seq)==0
     &&((int64_t(*)(void*))(image+0x2957210))(seq)==ticks;
}
/* A native Sequence owns per-track Clips. Song step offsets use Sequence
 * length (29571f0). Clip bounds (27acc50/27acc80, consumed by 21345e0)
 * constrain track events independently of the Sequence Loop range above.
 * Property setters are the same ones used by native Clip editing (21397xx).
 * The private render Clip starts at zero; external Arrange placement is not
 * a native Clip offset. Preserve the presence of its optional loop length. */
static inline int arrangement_native_render_clip_length(uintptr_t image,void*seq,void*clip,int64_t ticks){
 if(!image||!seq||!clip||ticks<=0)return 0;
 int index;memcpy(&index,(char*)seq+0x480,sizeof index);if(index!=127)return 1;
 unsigned char loop;memcpy(&loop,(char*)clip+0x450,1);if(loop>1)return 0;
 void(*set)(void*,int64_t)=(void(*)(void*,int64_t))(image+0x13bc290);
 set((char*)clip+0x290,0);set((char*)clip+0x308,ticks);set((char*)clip+0x380,0);
 if(loop){struct {int64_t ticks;unsigned char present;unsigned char pad[7];} value={ticks,1,{0}};
  ((void(*)(void*,const void*))(image+0x194d0b0))((char*)clip+0x3f8,&value);}
 /* The native player FIRST reduces the event cursor by EventList+90
  * (213aa44..213aa5c), then applies Sequence Loop bounds. A padded list
  * period causes another rewind inside the next lap, exhausting its notes.
  * Use the native notifying setter, also used by stock 295f210/2967644. */
 ((void(*)(void*,int64_t))(image+0x27ef480))((char*)clip+0x688,ticks);
 int64_t period;memcpy(&period,(char*)clip+0x718,sizeof period);
 return period==ticks&&((int64_t(*)(void*))(image+0x27acc50))(clip)==0&&((int64_t(*)(void*))(image+0x27acc80))(clip)==ticks;
}
static inline int arrangement_native_render_clips_length(uintptr_t image,void*seq,void*rendered,int64_t ticks){
 if(!image||!seq||!rendered||ticks<=0)return 0;
 int index;memcpy(&index,(char*)seq+0x480,sizeof index);if(index!=127)return 1;
 /* Primary Track -> shared_ptr<Clip> map used by native 29579e0 mode 0.
  * Normalize every private service Clip, including currently silent Tracks. */
 void*end=(char*)seq+0x630,*node;uint64_t count;
 memcpy(&count,(char*)seq+0x650,sizeof count);if(count>512)return 0;
 memcpy(&node,(char*)seq+0x640,sizeof node);
 for(uint64_t i=0;i<count;++i){
  if(!node||node==end)return 0;
  void*clip;memcpy(&clip,(char*)node+40,sizeof clip);
  if(clip&&clip!=rendered&&!arrangement_native_render_clip_length(image,seq,clip,ticks))return 0;
  node=((void*(*)(void*))(image+0xb51738))(node);
 }
 if(count&&node!=end)return 0;
 return arrangement_native_render_clip_length(image,seq,rendered,ticks);
}
#endif

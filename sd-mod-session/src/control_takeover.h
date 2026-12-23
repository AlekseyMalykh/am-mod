#ifndef AM_CONTROL_TAKEOVER_H
#define AM_CONTROL_TAKEOVER_H
#include <stdint.h>
#include <math.h>
/* Custom controls do not pass through native slider bindings. Use the same
 * setting: Pickup=0, Scaled=1, Jump=2. UI owner only, no retained model pointer. */
struct am_control_takeover {unsigned valid,raw,picked,mode;uint64_t key;float position;int expected;};
static inline unsigned am_control_takeover_mode(uintptr_t base,unsigned cc){
 if(!base)return 2;
#define AM_CT_FIELD(p,o,T) (*(T*)((char*)(p)+(o)))
 void*app=AM_CT_FIELD((void*)base,0x71e3dc8,void*);
 void*audio=app&&AM_CT_FIELD(app,0,uintptr_t)==base+0x6e07288?AM_CT_FIELD(app,0xd8,void*):0;
 void*core=audio&&AM_CT_FIELD(audio,0,uintptr_t)==base+0x6e0c430?AM_CT_FIELD(audio,0x148,void*):0;
 void*props=core&&AM_CT_FIELD(core,0,uintptr_t)==base+0x6e0cf38?AM_CT_FIELD(core,0x5a0,void*):0;
 unsigned mode=props?AM_CT_FIELD(props,cc==0x14?0x5c:0x1c,unsigned):2;
#undef AM_CT_FIELD
 return mode<=2?mode:2;
}
static inline int am_control_takeover_input(struct am_control_takeover*a,unsigned mode,uint64_t key,unsigned raw,int current,int lo,int hi,int*out){
 if(!a||!out||raw>127||hi<lo||current<lo||current>hi)return 0;
 float target=fminf(127.f,((float)(current-lo)+.5f)*128.f/(hi-lo+1));
 if(mode==2){a->valid=0;*out=lo+(int)(raw*(unsigned)(hi-lo+1)/128);return 1;}
 if(!a->valid||a->key!=key||a->mode!=mode||a->expected!=current){
  *a=(struct am_control_takeover){1,raw,0,mode,key,target,current};
  if(mode==1||fabsf((float)raw-target)>1.f)return 0;
  a->picked=1;
 }
 unsigned previous=a->raw;a->raw=raw;
 if(mode==0&&!a->picked){
  if(fabsf((float)raw-target)>1.f&&((previous<target&&raw<target)||(previous>target&&raw>target)))return 0;
  a->picked=1;
 }
 if(mode==1){
  if(raw==previous)return 0;
  float span=raw>previous?127.f-previous:(float)previous;
  float room=raw>previous?127.f-a->position:a->position;
  a->position=fmaxf(0,fminf(127,a->position+((float)raw-previous)*fmaxf(.15f,room/span)));
 }else a->position=(float)raw;
 int next=lo+(int)(a->position*(hi-lo+1)/128.f);
 if(next>hi)next=hi;
 if(next<lo)next=lo;
 a->expected=next;*out=next;return 1;
}
#endif

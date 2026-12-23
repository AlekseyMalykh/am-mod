#ifndef AM_REPEAT_NATIVE_RATE_H
#define AM_REPEAT_NATIVE_RATE_H
#include <stdint.h>
#include <string.h>
/* UI owner, live native Repeat component only. This is the original native
 * radio-button callback, not a copy of its serialized integer field. */
static inline int am_repeat_native_rate(uintptr_t image,void*root,unsigned rate){
 if(!image||!root||rate<1||rate>6)return 0;
 uintptr_t type,owner,property;memcpy(&type,root,sizeof type);if(type!=image+0x6e1f060)return 0;
 memcpy(&owner,(char*)root+0x108,sizeof owner);if(!owner)return 0;
 memcpy(&property,(void*)(owner+0x3e0),sizeof property);if(!property)return 0;
 const uint32_t expected[]={0xd503245f,0x35000041,0xd65f03c0,0xf9408400};
 if(memcmp((void*)(image+0x163abf0),expected,sizeof expected))return 0;
 ((void(*)(void*,int,unsigned))(image+0x163abf0))(root,1,rate+2);
 return 1;
}
#endif

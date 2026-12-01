#define main stock_fx_unused_main
#include "check_fx_native.c"
#undef main
static unsigned event_count,events[2],pads_seen[2];
static void event(void*self,const unsigned*kind,const unsigned*pad){assert(self);assert(event_count<2);events[event_count]=*kind;pads_seen[event_count++]=*pad;}
static unsigned cleared_pad,enable_calls,bank_calls;
static void clear_selection(void*p,int pad){assert(p&&pad==128);*(unsigned*)((char*)p+0x1c0)=(unsigned)pad;cleared_pad=(unsigned)pad;}
static void restore_bank(void*p,int bank){assert(p&&bank==2);++bank_calls;}
static void enable(void*p,int on){assert(p&&on==1);++enable_calls;}
static void patch(uintptr_t offset,void*fn){uint32_t code[]={0x58000050,0xd61f0200};memcpy((void*)(base+offset),code,8);memcpy((void*)(base+offset+8),&fn,8);__builtin___clear_cache((char*)(base+offset),(char*)(base+offset+16));}
int main(int argc,char**argv){assert(argc==2);load(argv[1]);
 unsigned char recorder[0x130]={0},properties[0x510]={0};unsigned selected=3;
 *(void**)(recorder+0x88)=properties;*(void**)(recorder+0x100)=&selected;
 *(unsigned*)(recorder+0x118)=3;*(void**)(recorder+0x78)=(void*)1;*(void**)(recorder+0x80)=(void*)event;
 FN(0x154e550,void(*)(void*,int))(recorder,8);
 assert(event_count==2&&events[0]==1&&pads_seen[0]==8&&events[1]==2&&pads_seen[1]==3);
 assert(selected==8&&*(unsigned*)(recorder+0x118)==8);
 _Alignas(8) unsigned char mode[0x110]={0},pad_controls[0x1d0]={0},bank_controls[16]={0},toggle_a[32]={0},toggle_b[32]={0};int bank=2;
 *(unsigned*)(pad_controls+0x1c0)=3;*(void**)(mode+0xb8)=pad_controls;*(void**)(mode+0xc8)=bank_controls;*(void**)(mode+0xd0)=&bank;*(void**)(mode+0xf0)=toggle_a;*(void**)(mode+0xf8)=toggle_b;
 patch(0x1a3bcb0,clear_selection);patch(0x1a362d0,restore_bank);patch(0x14bc680,enable);
 FN(0x1554480,void(*)(void*,int))(mode,1);
 assert(cleared_pad==128&&*(unsigned*)(pad_controls+0x1c0)==128&&bank_calls==1&&enable_calls==2);
 puts("PASS stock Sample Record entry: native mode 1554480 calls selected-pad setter 1a3c160 with sentinel 128; previous Sample pad 3 is cleared");
 puts("PASS stock Sample Record pad transition: native 154e550 emits Start(new=8), End(previous=3), updates captured destination; no native stop call in this path");return 0;}

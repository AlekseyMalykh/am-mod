#define main unused_fx_probe
#include "check_fx_native.c"
#undef main
extern void am_arrange_pad_initialized(void*);
extern void am_arrange_pad_registered(void*,void*);
extern void am_arrange_pad_retired(void*);
extern int am_arrange_pad_voice_mix(void*,float*,float*);
static unsigned expect_unmixed;
void check_pad_native_expect_unmixed(unsigned on){expect_unmixed=on;}
static _Alignas(8) unsigned char program[0x3000],pad[0x3000],voices[128][0x1000],config[0x58];
static void*pads[128],*members[128];static unsigned count,ons,offs;static uint64_t bits[8];
static unsigned last_offset;static unsigned char last_command[44];
static void patch(uintptr_t off,void*target){uint32_t ins[]={0x58000050,0xd61f0200};memcpy((void*)(base+off),ins,8);memcpy((void*)(base+off+8),&target,8);__builtin___clear_cache((char*)base+off,(char*)base+off+16);}
static void no_choke(void*p,void*i,uint64_t offset,unsigned flag){(void)p;(void)i;(void)offset;(void)flag;}
static void no_midi(void*p,unsigned offset,unsigned source,const void*cmd){(void)p;(void)offset;(void)source;(void)cmd;}
static void sync_members(void){void*p=members;memcpy(program+0x2838,&p,8);p=members+count;memcpy(program+0x2840,&p,8);}
static void create(void*p,uint64_t offset,void*out,void*instrument,const void*command,unsigned flags,float a,float b,float c){
 (void)out;(void)a;(void)b;(void)c;assert(p==program&&instrument==pad&&flags==1&&count<128);
 unsigned char*v=voices[count];am_arrange_pad_initialized(v);memset(v,0,0x1000);void*rate=config;memcpy(v+696,&rate,8);memcpy(v+2340,command,1);
 last_offset=(unsigned)offset;memcpy(last_command,command,44);++ons;members[count++]=v;sync_members();am_arrange_pad_registered(program,v);
 if(expect_unmixed){float l=1,r=1;assert(!am_arrange_pad_voice_mix(v,&l,&r));}
 // Nested unrelated Program registration must never become our gate/Stop.
 static unsigned char unrelated[16];am_arrange_pad_registered((void*)0x1234,unrelated);
}
void check_pad_native_existing(uintptr_t incoming,void**p){
 uintptr_t *image=&incoming;
 struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 base=incoming;phase="independent Pads Program ABI";*image=base;*p=program;
 uintptr_t methods=base+0x6ec6860;memcpy(program,&methods,8);const char*key="program";memcpy(program+0xdc8,&key,8);
 for(unsigned i=0;i<128;++i){int n=(int)i;memcpy(program+0x12a8+i*4,&n,4);memcpy(program+0x14a8+i*4,&n,4);pads[i]=pad;}
 void*ptr=pads;memcpy(program+0x2808,&ptr,8);ptr=pads+128;memcpy(program+0x2810,&ptr,8);
 ptr=bits;memcpy(program+0x2850,&ptr,8);memcpy(program+0x2878,&ptr,8);memcpy(program+0x2868,&ptr,8);
 float rate=44100;memcpy(config+80,&rate,4);sync_members();
 patch(0x286d5b0,no_choke);patch(0x286d230,create);patch(0x28a8d00,no_midi);
}
void check_pad_native_tick(void){for(unsigned n=0;n<count;){unsigned state=0;memcpy(&state,(unsigned char*)members[n]+2344,4);if(state){am_arrange_pad_retired(members[n]);members[n]=members[--count];++offs;}else ++n;}sync_members();}
unsigned check_pad_native_count(void){return count;}
unsigned check_pad_native_ons(void){return ons;}
unsigned check_pad_native_offs(void){return offs;}
unsigned check_pad_native_offset(void){return last_offset;}
const void*check_pad_native_command(void){return last_command;}

void*check_pad_native_lookup(void*p,int index){assert(p==program&&index>=0&&index<128);return pad;}
void check_pad_native_task_reset(void){count=0;memset(voices,0,sizeof voices);sync_members();}

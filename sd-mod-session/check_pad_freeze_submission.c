#define STOCK_PROOF_MAIN unused_stock_main
#include "check_resample_stock.c"
static unsigned char freeze_program[0xdd0];
static unsigned char freeze_questions[0xc0];
static void*protected_sequence;
static char wanted[1024];
static void freeze_capture(void*r,void*p,void*t,unsigned source,unsigned option,unsigned a,unsigned b,unsigned hz,unsigned bits,void*cb){
 assert(r==runner&&p&&t==properties&&source==2&&option==0&&a==1&&b==1&&hz==44100&&bits==24&&cb);
 assert(!strcmp(F(p,0,const char*),wanted));stock_callback_keep(cb);
 FILE*f=fopen(wanted,"wb");assert(f&&fwrite("scratch",1,7,f)==7&&!fclose(f));
}
static void freeze_native_start(void*behavior,unsigned destination){
 (void)behavior;(void)destination;assert(!"Freeze must not call the Resample UI action153ed50");
}
void check_freeze_submission_init(const char*file,uintptr_t*out,void**out_mode,void**services){
 struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};sigaction(SIGSEGV,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load(file);assert(resample_stock_install(base));
 F(mode,0,uintptr_t)=base+0x6e10598;F(mode,0x48,uintptr_t)=base+0x6e105f0;F(mode,0x90,uintptr_t)=base+0x6e10678;
 F(mode+0x48,0xb0,void*)=things;F(mode+0x48,0xe8,void*)=properties;
 F(properties,0x1278,void*)=dummy_pool;F(things,0x1c8,void*)=sequence;
 F(things,0xb8,void*)=freeze_program;F(freeze_program,0xdc8,const char*)="program";
 F(runner,0xb0,void*)=engine;F(mode+0x48,0xd8,void*)=runner;
 F(mode+0x48,0xf0,void*)=freeze_questions;
 /* Empty selected H16, with no UI sequence-name services initialised. */
 F(sequence,0x200,int)=127;F(sequence,0x480,int)=127;
 protected_sequence=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(protected_sequence!=MAP_FAILED);
 memcpy(protected_sequence,sequence,sizeof sequence);assert(!mprotect(protected_sequence,4096,PROT_READ));
 F(things,0x1c8,void*)=protected_sequence;F(properties,0x1c8,void*)=protected_sequence;
 F(properties,0xb8,void*)=freeze_program;
 FN(0xf535c0,void(*)(void*,const char*))(mode+0x48+0x148,"original-mode-path");F(mode+0x48,0x150,unsigned)=77;
 stock_callback_init(callback);patch(0x153ed50,freeze_native_start);patch(0x18c5a00,freeze_capture);
 *out=base;*out_mode=mode;*services=engine;
}
void check_freeze_submission_path(const char*file){snprintf(wanted,sizeof wanted,"%s",file);}
void check_freeze_submission_restored(void){assert(!strcmp(F(mode+0x48,0x148,const char*),"original-mode-path")&&F(mode+0x48,0x150,unsigned)==77);}

static unsigned settings_submitted;
static void freeze_settings_capture(void*r,void*s,unsigned selected,void*cb){
 assert(r==runner&&selected==127&&cb);
 assert(F(s,0x218,unsigned)==44100&&F(s,0x1c0,unsigned)==24);
 assert(!strcmp(F(s,0x6e8,const char*),wanted));++settings_submitted;stock_callback_keep(cb);
 FILE*f=fopen(wanted,"wb");assert(f&&fwrite("scratch",1,7,f)==7&&!fclose(f));
}
void check_freeze_submission_native_settings(const char*stock){
 restore(stock,0x18c5a00);patch(0x18c54d0,freeze_settings_capture);
 F(properties,0x1c8,void*)=protected_sequence;
}
uintptr_t check_freeze_submission_program(void){return (uintptr_t)freeze_program;}
unsigned check_freeze_submission_settings_count(void){return settings_submitted;}
static unsigned routed;
static void capture_native_route(void*props,void*r){assert(props==properties&&r==runner&&r!=freeze_questions);++routed;}
void check_freeze_submission_native_route(const char*stock){
 uintptr_t vt[4]={0,0,0,(uintptr_t)transport_state};void*transport=&vt;
 transport_playing=0;patch(0x2a02ee0,capture_native_route);
 /* Execute the real wrapper used by153efe4. Its x3 is behavior+d8, and it
  * forwards that argument as the runner; x1=QuestionsHub is only the guard. */
 FN(0x2a03a30,void(*)(void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,void*,unsigned,void*))(
  &transport,freeze_questions,properties,F(mode+0x48,0xd8,void*),0,0,0,0,0,0,0,0,0,0,0,0,1,callback);
 assert(routed==1);restore(stock,0x2a02ee0);
 puts("PASS real native Resample export route: behavior+d8 MixdownGenerator reaches exporter; QuestionsHub at f0 is distinct");
}

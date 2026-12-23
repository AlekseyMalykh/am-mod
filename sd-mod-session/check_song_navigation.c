#define AM_BOOTSTRAP_MAIN navigation_bootstrap_main
#include "check_resample_bootstrap.c"
#include "src/transport_strip.h"
#define FIELD(p,o,T) (*(T*)((char*)(p)+(o)))
#include <setjmp.h>
static jmp_buf source_boundary;
static unsigned native_playing=1,sequence_changes,chain_changes,native_exits;
unsigned step_native_transport_state(void){return 2u|native_playing;}
static unsigned char model[0x340],native_engine[0x800],things_model[0x1400];
static unsigned char marks[0x40],node1[0x20],node2[0x20],playing_model[8],controller[0x300],song_model[0x50];
static uint64_t playing_vt[4],seq_vt[10];static uintptr_t seq_chain[1];
static int selected_sequence=0;static unsigned char song_steps[8];
static unsigned is_playing(void*p){assert(p==playing_model);return native_playing;}
static unsigned is_sequence(void*p){assert(p==seq_chain);return 0;}
static void no_work(void*p){(void)p;}
static void select_chain(void*e,void*p){assert(e==native_engine);++chain_changes;if(!p)++native_exits;FIELD(e,0x418,void*)=p;longjmp(source_boundary,1);}
static void select_sequence(void*p,int step){assert(p==controller&&step==0);++sequence_changes;selected_sequence=127;}
static void native_controller_visibility(void*p,int active){
 assert(p==controller);FIELD(p,0x270,unsigned char)=(unsigned char)active;
 if(active)FN(0x1575930,void(*)(void*))(p); /* real stock Song step-follow update */
}
static void patch_target(uintptr_t off,void*fn){
 assert(!mprotect((void*)((base+off)&~(uintptr_t)4095),4096,PROT_READ|PROT_WRITE|PROT_EXEC));
 uint32_t jump[]={0x58000050,0xd61f0200};memcpy((void*)(base+off),jump,8);memcpy((void*)(base+off+8),&fn,8);
 __builtin___clear_cache((char*)(base+off),(char*)(base+off+16));
}
int main(int argc,char**argv){
 assert(argc==4&&!navigation_bootstrap_main(argc,argv));
 void*seq_model=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(seq_model!=MAP_FAILED);
 memset(seq_model,0x5a,4096);FIELD(seq_model,0x480,int)=127;unsigned char protected_before[4096];memcpy(protected_before,seq_model,4096);
 assert(!mprotect(seq_model,4096,PROT_READ));selected_sequence=127;
 FIELD(model,0,uintptr_t)=base+0x6d8ea48;
 playing_vt[3]=(uintptr_t)is_playing;FIELD(playing_model,0,void*)=playing_vt;
 seq_vt[9]=(uintptr_t)is_sequence;seq_chain[0]=(uintptr_t)seq_vt;
 FIELD(model,0x218,void*)=native_engine;FIELD(native_engine,0x790,void*)=playing_model;FIELD(native_engine,0x418,void*)=seq_chain;
 FIELD(model,0x2a8,void*)=things_model;FIELD(things_model,0x1c8,void*)=seq_model;
 FIELD(native_engine,0x38,void*)=node1;FIELD(node1,0x18,void*)=model+0x158;
 FIELD(model,0x298,void*)=marks;FIELD(marks,0x18,void*)=node2;FIELD(node2,0x18,void*)=model+0x70;
 patch_target(0x2107450,no_work);patch_target(0xf2d0d0,no_work);patch_target(0x1f0d9d0,no_work);
 patch_target(0x21234c0,select_chain);
 patch_target(0x1574d50,select_sequence);patch_target(0x15760f0,native_controller_visibility);
 FIELD(controller,0x260,void*)=things_model;FIELD(things_model,0xb38,int)=-1;FIELD(things_model,0x1270,void*)=song_model;
 FIELD(song_model,0x30,void*)=song_steps;FIELD(song_model,0x38,void*)=song_steps+8;
 FIELD(controller,0x158,void*)=controller+0x150; /* empty native notifier at +148 */
 void(*source_active)(void*,int)=(void(*)(void*,int))FIELD((void*)base,0x6d8ea58,uintptr_t);
 void(*active)(void*,int)=(void(*)(void*,int))FIELD((void*)base,0x6d8e888,uintptr_t);
 if(!setjmp(source_boundary))source_active(model,1);
 active(controller,1);
 if(chain_changes||sequence_changes){fprintf(stderr,"REPRO native Song enter changed source: chain=%u sequence=%u selected=%d\n",chain_changes,sequence_changes,selected_sequence);return 44;}
 assert(native_playing&&FIELD(native_engine,0x418,void*)==seq_chain&&selected_sequence==127);
 FN(0x1575930,void(*)(void*))(controller);assert(!sequence_changes); /* subsequent stock callback */
 void*chain=FIELD(native_engine,0x418,void*);uintptr_t vt=FIELD(chain,0,uintptr_t);
 unsigned song=((unsigned(*)(void*))FIELD((void*)vt,0x48,uintptr_t))(chain)&1u;
 struct step_transport_view state={3,song,selected_sequence,0,0,240};struct transport_strip strip;
 transport_strip_format(&strip,&state,0,0,0);assert(strip.background==0xff42ce88u&&strstr(strip.playing,"Seq 128"));
 active(controller,0);assert(!FIELD(controller,0x120,unsigned char));
 native_playing=0;source_active(model,1);source_active(model,0);assert(!native_exits&&!chain_changes); /* repeated activation after Stop cannot steal ownership */
 native_playing=1;active(controller,1);source_active(model,1);source_active(model,0);active(controller,0);
 assert(!chain_changes&&!native_exits&&!sequence_changes); /* reverse callback order on repeat visit */
 source_active(model,1);native_playing=0;active(controller,1);active(controller,0);source_active(model,0);
 assert(!chain_changes&&!native_exits&&!sequence_changes); /* Stop between model/UI activation */
 native_playing=0;if(!setjmp(source_boundary))source_active(model,1);
 active(controller,1);FN(0x1575930,void(*)(void*))(controller);active(controller,0);
 if(!setjmp(source_boundary))source_active(model,0);
 assert(!chain_changes&&!sequence_changes&&!native_exits); /* stopped navigation is view-only too */
 assert(!memcmp(protected_before,seq_model,4096)&&FIELD(things_model,0x1c8,void*)==seq_model);assert(!munmap(seq_model,4096));
 puts("PASS ready library read-only user Seq128: no selection setter/chain mutation attempts during running/stopped navigation and callback order changes");

 puts("PASS actual native Song lifecycle: playing Seq chain/selection preserved on enter, stock follow update and return, green Seq strip, paired exit after Stop, repeated visit; stopped entry/exit also preserve chain and selection");
}

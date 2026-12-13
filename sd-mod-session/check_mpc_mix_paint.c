/* Exercise the actual installed SampleModeScreen vtable callback. Only the
 * bridge sink is intercepted; no native UI/graphics methods run on fixtures. */
#define AM_BOOTSTRAP_MAIN existing_bootstrap_main
#include "check_resample_bootstrap.c"
#include <setjmp.h>
static sigjmp_buf sample_frame;
static void *seen_page,*seen_graphics;
void am_mpc_mix_paint(void *page,void *graphics){
 seen_page=page;seen_graphics=graphics;siglongjmp(sample_frame,1);
}
int main(int argc,char **argv){
 assert(argc==4&&!existing_bootstrap_main(argc,argv));
 _Alignas(8) unsigned char page[0x3000]={0};
 *(uintptr_t*)page=base+0x6e212a0; /* Exact SDK SampleModeScreen class. */
 void *graphics=(void*)(uintptr_t)0x12340;
 void(*paint)(void*,void*)=*(void(**)(void*,void*))(base+0x6e212a0+0xd8);
 assert((uintptr_t)paint!=base+0x10e2e10);
 if(!sigsetjmp(sample_frame,1)){
  paint(page,graphics);
  assert(!"Main Sample paint did not reach the bridge");
 }
 assert(seen_page==page&&seen_graphics==graphics);
 puts("PASS actual SampleModeScreen paintOverChildren reaches bridge with the correct live page and graphics; no SampleSaveScreen substitution");
 return 0;
}

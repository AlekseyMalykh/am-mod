#define AM_BOOTSTRAP_MAIN cold_bootstrap_main
#include "check_resample_bootstrap.c"
int main(int argc,char**argv){
 assert(argc==4);assert(!cold_bootstrap_main(argc,argv));void*library=dlopen(argv[2],RTLD_NOW|RTLD_NOLOAD);assert(library);
 int(*ready)(uintptr_t)=dlsym(library,"resample_stock_ready");
 uintptr_t slot=*(uintptr_t*)(base+0x7167218);
 if(!ready||!ready(base)||slot==base+0x18c62f0){fprintf(stderr,"REPRO cold Freeze export adapter unavailable before opening Resample; native_slot=%u\n",slot==base+0x18c62f0);return 43;}
 puts("PASS cold startup: real complete preload installs Freeze export adapter and fast renderer before first UI/model/audio use; no prior Resample open");
}

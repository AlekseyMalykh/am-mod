#define main unused_image_fx_main
#include "check_fx_native.c"
#undef main
extern int external_image_native_probe(uintptr_t,const char*);
int main(int argc,char**argv){
 assert(argc==3);struct sigaction sa={.sa_sigaction=fault,.sa_flags=SA_SIGINFO};
 sigaction(SIGSEGV,&sa,NULL);sigaction(SIGILL,&sa,NULL);sigaction(SIGABRT,&sa,NULL);
 load(argv[1]);phase="External author PNG/image ABI";return external_image_native_probe(base,argv[2]);
}

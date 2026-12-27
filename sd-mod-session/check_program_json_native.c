#define main unrelated_native_main
#include "check_fx_native.c"
#undef main
extern int program_json_probe(uintptr_t,const char*);
static void json_fault(int signal,siginfo_t*info,void*context){ucontext_t*u=context;fprintf(stderr,"JSON registers x0=%llx x1=%llx lr=%llx\n",u->uc_mcontext.regs[0],u->uc_mcontext.regs[1],u->uc_mcontext.regs[30]-base);fault(signal,info,context);}
int main(int argc,char**argv){
 assert(argc==3);struct sigaction sa={.sa_sigaction=json_fault,.sa_flags=SA_SIGINFO};
 sigaction(SIGSEGV,&sa,NULL);sigaction(SIGABRT,&sa,NULL);sigaction(SIGILL,&sa,NULL);
 setbuf(stdout,NULL);load(argv[1]);phase="detached program JSON decode";
 return program_json_probe(base,argv[2]);
}

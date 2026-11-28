#define main previous_fx_main
#include "check_fx_native.c"
#undef main
#include <sys/wait.h>
#include <sys/resource.h>
extern uintptr_t*check_command_table(uintptr_t,unsigned);
#define F(p,o,t) (*(t*)((char*)(p)+(o)))
static int merge(uintptr_t*first,uintptr_t*second){unsigned char a[0x88]={0},b[0x88]={0};uintptr_t pair_a[2]={(uintptr_t)first,0},pair_b[2]={(uintptr_t)second,0};F(a,0x68,void*)=pair_a;F(a,0x70,void*)=pair_a+2;F(b,0x68,void*)=pair_b;F(b,0x70,void*)=pair_b+2;return FN(0x19c9f80,int(*)(void*,void*))(a,b);}
int main(int argc,char**argv){
 assert(argc==2);load(argv[1]);uintptr_t native[10]={base+0x6e439a0},broken_table[13]={0},broken[10]={(uintptr_t)(broken_table+2)};memcpy(broken_table+2,(void*)(base+0x6e439a0),11*sizeof(uintptr_t));
 pid_t child=fork();assert(child>=0);if(!child){struct rlimit limit={0,0};setrlimit(RLIMIT_CORE,&limit);signal(SIGSEGV,SIG_DFL);merge(broken,native);_exit(0);}int status=0;assert(waitpid(child,&status,0)==child&&WIFSIGNALED(status)&&WTERMSIG(status)==SIGSEGV);
 for(unsigned i=0;i<3;++i){uintptr_t*table=check_command_table(base,i);assert(!table[-2]&&table[-1]&&F((void*)table[-1],8,const char*)[0]);uintptr_t command[10]={(uintptr_t)table};assert(!merge(command,native)&&!merge(native,command)&&!merge(command,command));for(unsigned j=0;j<3;++j){uintptr_t other[10]={(uintptr_t)check_command_table(base,j)};assert(!merge(command,other));}}
 puts("PASS exact native 19c9f80 coalescer: old missing RTTI reproduces SIGSEGV at the device failure path; all three production command-table tags preserve ABI prefixes and safely reject merges with native, same and other custom types. Command execution/storage separately tested.");return 0;
}

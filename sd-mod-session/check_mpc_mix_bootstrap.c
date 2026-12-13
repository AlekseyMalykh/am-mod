#define AM_BOOTSTRAP_MAIN existing_bootstrap_main
#include "check_resample_bootstrap.c"
int main(int argc,char **argv){
 assert(argc==4);assert(!existing_bootstrap_main(argc,argv));
 void *library=dlopen(argv[2],RTLD_NOW|RTLD_LOCAL);assert(library);
 int(*open_prefs)(const char*)=dlsym(library,"music_lighting_preferences_open");
 int(*set_mix)(unsigned)=dlsym(library,"music_set_mpc_mix");
 int(*init)(uintptr_t,void*)=dlsym(library,"am_mpc_mix_init");
 int(*active)(void)=dlsym(library,"am_mpc_mix_active");
 int(*status)(void)=dlsym(library,"am_mpc_mix_status");
 void *route=dlsym(library,"mixer_live_mpc_mix_route");
 assert(open_prefs&&set_mix&&init&&active&&status&&route&&!active());
 char prefs[]="/tmp/am-mix-prefs-XXXXXX";assert(mkdtemp(prefs));
 assert(open_prefs(prefs)&&set_mix(1));
 assert(dlopen("libasound.so.2",RTLD_NOW|RTLD_GLOBAL));
 unsigned char mix_before[24];memcpy(mix_before,(void*)(base+0x2769bf0),24);
 uint32_t buttons=*(uint32_t*)(base+0x159f2f0);
 assert(init(base,route)&&active()&&status()>=1&&status()<=3);
 assert(!memcmp(mix_before,(void*)(base+0x2769bf0),24)&&buttons==*(uint32_t*)(base+0x159f2f0));
 void(*invalidate)(void)=dlsym(library,"am_mpc_mix_invalidate");assert(invalidate);invalidate();
 char path[512];snprintf(path,sizeof(path),"%s/.am-mod-connectivity",prefs);assert(!unlink(path)&&!rmdir(prefs));
 puts("PASS ARM integrated Mix On: real AM constructor + Rust adapter loaded, callback ABI accepted, status live, single MIX/button patch ownership unchanged, generation invalidation callable");
 if(getenv("AM_MIX_BOOTSTRAP_SERVE")){fflush(stdout);sleep(20);}
 return 0;
}

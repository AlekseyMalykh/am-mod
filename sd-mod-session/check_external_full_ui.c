#define AM_BOOTSTRAP_MAIN external_bootstrap_main
#include "check_resample_bootstrap.c"
extern int external_full_ui_probe(void*,const char*,const char*,const char*);
int main(int argc,char**argv){
 assert(argc==7);assert(external_bootstrap_main(4,argv)==0);
 void*library=dlopen(argv[2],RTLD_NOW|RTLD_NOLOAD);assert(library);
 return external_full_ui_probe(library,argv[4],argv[5],argv[6]);
}

#include "external_plugin.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <thread>
int main(int argc,char**argv){
 assert(argc==2);std::string error;auto p=am_external::Instance::open(argv[1],am_external::Format::Clap,nullptr,44100,256,error);
 if(!p){fprintf(stderr,"OPEN %s\n",error.c_str());return 2;}
 auto*library=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);assert(library);
 auto violations=reinterpret_cast<unsigned(*)()>(dlsym(library,"sdk_violations"));
 auto observed=reinterpret_cast<int64_t(*)(unsigned)>(dlsym(library,"sdk_observed"));
 auto is_main=reinterpret_cast<unsigned(*)()>(dlsym(library,"sdk_is_main"));assert(violations&&observed&&is_main);
 assert(is_main()==1);unsigned worker_main=2;std::thread worker([&]{worker_main=is_main();});worker.join();
#ifdef TEST_SLEEP
 auto calls=reinterpret_cast<unsigned(*)()>(dlsym(library,"sdk_calls"));
 auto wake=reinterpret_cast<void(*)()>(dlsym(library,"sdk_wake"));
 assert(calls&&wake&&worker_main==0);
 am_external::Transport t;
 auto render=[&](float v){
  float pcm[256]{};pcm[255]=v;
  assert(p->process(pcm,128,nullptr,0,t,nullptr,0)&&pcm[255]==v);
 };
 render(0);for(int i=0;i<1000;++i)render(0);assert(calls()==1);
 wake();p->service_control();render(0);assert(calls()==2&&observed(1)==1001*128);
 render(.5f);render(0);render(0);assert(calls()==4);
 t.bpm=90;render(0);assert(calls()==5);
 t.playing=true;render(0);assert(calls()==6);
 t.sample=128;t.beat=128.*90/(44100*60);render(0);assert(calls()==6);
 t.sample=0;t.beat=0;render(0);assert(calls()==7&&!violations());
 puts("PASS CLAP sleep, 1000 skipped blocks, request, input, tempo, play, seek, steady time");
 p.reset();dlclose(library);
#else
 const int64_t positions[]={1000,1128,0,0};
 for(unsigned k=0;k<4;++k){float pcm[256]={0};am_external::Transport t;t.sample=positions[k];t.beat=t.sample/44100.*2;t.playing=k<3;assert(p->process(pcm,128,nullptr,0,t,nullptr,0));assert(!p->control_pending());}
 printf("PASS steady_time=[%lld,%lld,%lld,%lld] violations=%u background_worker_reported_main=%u\n",(long long)observed(0),(long long)observed(1),(long long)observed(2),(long long)observed(3),violations(),worker_main);
 assert(violations()==0&&worker_main==0);assert(observed(0)==0&&observed(1)==128&&observed(2)==256&&observed(3)==384);p.reset();dlclose(library);

#endif
}

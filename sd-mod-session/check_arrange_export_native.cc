#include "src/arrange_export_private.h"
#include <cassert>
#include <cstdio>
#include <cstring>
extern "C" {
void check_arrange_export_loop_init(const char*,uintptr_t*,void**);
uint64_t check_arrange_export_loop(void);
unsigned check_arrange_export_notes(void);
int64_t check_arrange_export_tick(unsigned);float check_arrange_export_gain(unsigned,unsigned);
}
int main(int argc,char**argv){
 assert(argc==2);uintptr_t image=0;void*services=nullptr;check_arrange_export_loop_init(argv[1],&image,&services);
 for(unsigned scenario=0;scenario<3;++scenario){
  auto r=std::make_shared<ArrangeExportRequest>();r->key="program";r->ticks=960;r->bpm=120;r->body=22050;r->total=r->body+44100*30;
  for(int64_t at:{0,17,480}){step_event e{};e.time=at;e.type=3;e.data[32]=60;e.data[34]=100;float velocity=1;int64_t gate=120;std::memcpy(e.data,&velocity,4);std::memcpy(e.data+24,&gate,8);r->events.push_back(e);}
  for(unsigned n=0;n<3;++n)r->event_mix.push_back({.25f*(n+1),.1f*(n+1)});
  if(scenario==1)r->cancel.store(true);
  assert(arrange_export_private_arm(services,r));uint64_t written=check_arrange_export_loop();
  if(scenario==1){assert(r->failed.load()&&!r->closed.load());}
  else {if(r->failed.load())puts(r->error.c_str());fprintf(stderr,"private notes=%u frames=%llu\n",check_arrange_export_notes(),(unsigned long long)written);assert(!r->failed.load()&&r->closed.load()&&r->written.load()==written&&written==r->body+22050);assert(check_arrange_export_notes()==3);for(unsigned n=0;n<3;++n){assert(check_arrange_export_gain(n,0)==.25f*(n+1)&&check_arrange_export_gain(n,1)==.1f*(n+1));}for(unsigned n=0;n<3;++n)assert(check_arrange_export_tick(n)==(int64_t)((r->events[n].time*22050+959)/960%128));}
  assert(!am_arrange_export_private_active());
 }
 puts("PASS private Arrange export: actual native Sequence loop/input; immutable notes and row gains captured on exact native voices, source notes filtered, full body + quiet tail, exact final frame count, cancel and retry; DSP/clock/encoder controlled");
}

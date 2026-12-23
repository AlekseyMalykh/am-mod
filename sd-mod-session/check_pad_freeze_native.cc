#include "src/pad_freeze_native.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <unistd.h>
using namespace am_pattern;
extern "C" {
void check_pad_freeze_loop_init(const char*,uintptr_t*,void**);
void check_pad_freeze_loop(unsigned);
unsigned check_pad_native_ons(void),check_pad_native_offs(void);
}
static std::shared_ptr<PadFreezeRequest>request(const std::string&path){
 auto r=std::make_shared<PadFreezeRequest>();r->path=path;r->key="program";r->epoch=r->receipt=1;r->bpm=120;r->body=22050;
 PreparedArrangement source;source.project_epoch=source.arrangement_revision=source.library_revision=1;source.length=960;
 InstrumentTarget target;target.program_key="program";target.pad=target.source_note=60;source.targets.push_back(target);
 for(int64_t at:{0,480}){ScheduledNote n;n.clip=n.pattern=n.track=1;n.event=(uint64_t)at+1;n.native.time=at;n.native.type=3;n.native.data[32]=60;n.native.data[34]=100;float velocity=.75f;int64_t gate=240;std::memcpy(n.native.data,&velocity,4);std::memcpy(n.native.data+24,&gate,8);source.notes.push_back(n);}
 am_arrange_tempo_point tempo{0,120,AM_TEMPO_STEP};int64_t end=960+30*120*16;
 assert(pad_freeze_make_plan(source,&tempo,1,1,0,end,r));r->total=(uint64_t)end*44100/1920;
 return r;
}
static uint32_t u32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int main(int argc,char**argv){
 assert(argc==2);uintptr_t image=0;void*services=nullptr;check_pad_freeze_loop_init(argv[1],&image,&services);assert(image&&services);
 for(unsigned scenario:{0u,2u,3u,1u,0u}){
  char name[]="/tmp/pad-freeze-native-XXXXXX.wav";int fd=mkstemps(name,4);assert(fd>=0);close(fd);auto r=request(name);
  if(scenario==1)r->cancel.store(true);
  unsigned ons=check_pad_native_ons();assert(pad_freeze_native_arm(services,r));check_pad_freeze_loop(scenario);pad_freeze_native_complete(r,true);
  assert(r->finished.load()&&!am_pad_freeze_native_active());
  if(!scenario){
   if(r->failed.load())std::cerr<<r->error<<"\n";
   assert(!r->failed.load()&&r->frames==22050&&check_pad_native_ons()==ons+2);
   std::ifstream f(name,std::ios::binary);unsigned char h[44];f.read((char*)h,44);assert(f&&std::memcmp(h,"RIFF",4)==0&&h[22]==2&&h[34]==24&&u32(h+24)==44100&&u32(h+40)==r->frames*6);
   unsigned char pcm[6];f.read((char*)pcm,6);assert(f&&pcm[2]==0x20&&pcm[5]==0xe0);f.seekg(0,std::ios::end);assert((uint64_t)f.tellg()==44+r->frames*6);
  }else assert(r->failed.load()&&!r->frames);
  unlink(name);
 }
 puts("PASS Pad Freeze: actual native Sequence Resample loop + Program note/voice Release ABI; copied-program-only notes, exact PCM24 WAV, source Seq not dispatched, NaN, nondecaying tail, Cancel and retry; sample DSP/services controlled");
}

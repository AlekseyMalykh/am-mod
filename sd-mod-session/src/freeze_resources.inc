/* Included by rear_native.cc. Native Sample references never leave model owner. */
#include "freeze_resources.h"
#include "pad_sample_pool.h"
#include <vector>
#include <array>
#include <string>
#include <stdexcept>
extern "C" uint64_t pt_epoch(void) __attribute__((weak));
namespace {
struct FreezeResource {
 std::string path;uint64_t frames=0;std::array<uintptr_t,2>sample{};bool registered=false;
};
struct FreezeResources {
 Session*session=nullptr;void*pool=nullptr,*properties=nullptr,*program=nullptr;
 uint64_t epoch=0,native_epoch=0;unsigned next=0;
 std::vector<FreezeResource>files;resample_queue*queue=nullptr;
 std::atomic<int>status{1},finish{0};std::atomic<bool>abandoned{false};std::string error;bool committed=false;
};
std::unique_ptr<FreezeResources>freeze_resources;
std::string freeze_resource_error;int freeze_keep_files=0;
bool freeze_resource_current(FreezeResources&r){
 auto*s=session.load(std::memory_order_acquire);
 if(!s||s!=r.session||!s->live.load()||s->epoch.load()!=r.native_epoch||!pt_epoch||pt_epoch()!=r.epoch)return false;
 void*properties=FIELD(s->copy,0xc8,void*),*things=FIELD(s->copy,0x78,void*);
 return properties&&things&&properties==r.properties&&FIELD(properties,0x1278,void*)==r.pool&&FIELD(things,0xb8,void*)==r.program;
}
int freeze_resources_owner(void*user){auto&r=*(FreezeResources*)user;try{
 if(r.finish.load(std::memory_order_acquire)||!r.error.empty()){
  bool keep=r.finish.load()==1&&r.error.empty()&&freeze_resource_current(r);
  for(auto&f:r.files){
   if(f.registered&&!keep&&freeze_resource_current(r)&&!pad_sample_pool_remove(image,r.pool,f.sample.data())){
    r.error="Freeze resource rollback needs retry";return 0;
   }
   // After a project switch the old pool owns its own references. Never access it.
   if(f.sample[0])pad_assignment_release(image,f.sample.data());
   f.registered=false;
  }
  r.committed=keep;r.status.store(keep?3:-1,std::memory_order_release);return 0;
 }
 if(!freeze_resource_current(r))throw std::runtime_error("Project changed during Freeze registration");
 if(r.next<r.files.size()){
  auto&f=r.files[r.next];uint64_t native_file=0;
  native<void(*)(void*,const char*)>(0xf535c0)(&native_file,f.path.c_str());
  try{rear_load_sample(r.session->loader,&native_file,f.sample.data(),image+0x1df3db0,44100.f);}
  catch(...){native<void(*)(void*)>(0xf0a290)(&native_file);throw;}
  native<void(*)(void*)>(0xf0a290)(&native_file);
  void*sample=(void*)f.sample[0];
  if(!sample||!FIELD(sample,0x130,void*)||native<int(*)(void*)>(0x2941f70)(sample)!=2||native<int(*)(void*)>(0x2941f90)(sample)!=44100||(uint64_t)native<int(*)(void*)>(0x2941f80)(sample)!=f.frames)throw std::runtime_error("Freeze WAV metadata mismatch");
  if(!pad_sample_pool_register(image,r.pool,f.sample.data()))throw std::runtime_error("Cannot retain Freeze WAV in project");
  f.registered=true;
  const char*name=FIELD(sample,0xa8,const char*);auto slash=f.path.find_last_of('/');auto leaf=f.path.substr(slash+1);auto stem=leaf.substr(0,leaf.size()-4);
  if(!name||(name!=stem&&name!=leaf))throw std::runtime_error("Freeze sample name changed during registration");
  ++r.next;if(r.next<r.files.size())return 1;
 }
 r.status.store(2,std::memory_order_release);return 0;
 }catch(const std::exception&e){r.error=e.what();}catch(...){r.error="Freeze resource registration failed";}
 r.finish.store(2);return 1;
}
}
extern "C" int rear_freeze_resources_begin(const char*const*paths,const uint64_t*frames,unsigned count,uint64_t epoch){
 if(freeze_resources||!paths||!frames||!count||count>512||!pt_epoch||pt_epoch()!=epoch)return 0;
 try{
  auto*s=session.load();if(!s||!s->live.load()||s->busy.load()||!s->loader)return 0;
  std::unique_ptr<FreezeResources>r(new FreezeResources);r->session=s;r->epoch=epoch;r->native_epoch=s->epoch.load();
  r->properties=FIELD(s->copy,0xc8,void*);void*things=FIELD(s->copy,0x78,void*);if(!r->properties||!things)return 0;
  r->program=FIELD(things,0xb8,void*);r->pool=FIELD(r->properties,0x1278,void*);if(!r->program||!r->pool)return 0;
  for(unsigned n=0;n<count;++n){if(!paths[n]||paths[n][0]!='/'||!frames[n])return 0;FreezeResource f;f.path=paths[n];f.frames=frames[n];r->files.push_back(std::move(f));}
  r->queue=resample_queue_create(image,s->copy,freeze_resources_owner,r.get());if(!r->queue)return 0;
  if(!resample_queue_wake(r->queue)){resample_queue_destroy(r->queue);return 0;}
  freeze_resources=std::move(r);freeze_resource_error.clear();freeze_keep_files=0;return 1;
 }catch(...){freeze_resource_error="Cannot prepare Freeze resource registration";return 0;}
}
extern "C" int rear_freeze_resources_poll(void){
 if(!freeze_resources)return 0;
 auto&r=*freeze_resources;int status=r.status.load(std::memory_order_acquire);
 if(r.abandoned.load(std::memory_order_acquire)){
  if(resample_queue_status(r.queue)==1)return 1;
  for(auto&f:r.files){freeze_keep_files|=f.registered;if(f.sample[0])pad_assignment_release(image,f.sample.data());}
  if(!resample_queue_destroy(r.queue))return 1;
  freeze_resource_error="Project changed during Freeze; retained WAV resources";freeze_resources.reset();return -1;
 }
 if(status==2&&!freeze_resource_current(r)){r.finish.store(2);if(!resample_queue_wake(r.queue))return 1;return 1;}
 if(status==3||status==-1){if(resample_queue_status(r.queue)==1)return 1;if(!resample_queue_destroy(r.queue))return 1;freeze_resource_error=r.error;freeze_resources.reset();return status;}
 if(r.finish.load()&&resample_queue_status(r.queue)==0)resample_queue_wake(r.queue);
 return status;
}
extern "C" int rear_freeze_resources_finish(int commit){
 if(!freeze_resources)return 0;
 auto&r=*freeze_resources;
 r.finish.store(commit?1:2,std::memory_order_release);return resample_queue_wake(r.queue);
}
extern "C" const char*rear_freeze_resources_error(void){return freeze_resource_error.c_str();}

extern "C" int rear_freeze_resources_keep_files(void){return freeze_keep_files;}
extern "C" void rear_freeze_resources_context_dead(void*copy){
 if(!freeze_resources||freeze_resources->session->copy!=copy)return;
 freeze_resources->abandoned.store(true,std::memory_order_release);resample_queue_stop(freeze_resources->queue);
}

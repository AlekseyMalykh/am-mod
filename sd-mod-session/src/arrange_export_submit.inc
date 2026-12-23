#include "arrange_export_private.h"
namespace {
struct ArrangeExportSubmit{Session*owner;uint64_t epoch;std::string path;resample_queue*queue=nullptr;bool started=false;};
std::unique_ptr<ArrangeExportSubmit>arrange_export_submit;
int arrange_export_owner(void*user){auto&j=*(ArrangeExportSubmit*)user;auto&s=*j.owner;
 if(j.started)return 0;
 j.started=true;
 if(!s.live.load()||s.epoch.load()!=j.epoch){resample_stock_arrange_cancel();resample_stock_arrange_submit(image,nullptr,j.path.c_str());return 0;}
 void*registry=FIELD(s.copy,0x98,void*),*mode=nullptr;
 if(registry){void*stack[32],*node=FIELD(registry,0x168,void*);unsigned count=0,visited=0;
  while((node||count)&&!mode){
   while(node){if(count==32||++visited>256){resample_stock_arrange_submit(image,nullptr,j.path.c_str());return 0;}stack[count++]=node;node=FIELD(node,0x10,void*);}
   node=stack[--count];void*value=FIELD(node,0x28,void*);
   if(value&&FIELD(value,0,uintptr_t)==image+0x6e10598&&FIELD(value,0x48,uintptr_t)==image+0x6e105f0)mode=value;
   node=FIELD(node,0x18,void*);
  }
 }
 resample_stock_arrange_submit(image,mode,j.path.c_str());return 0;
}
}
extern "C" int rear_arrange_export_submit(const char*path){try{
 if(!path||!*path||strnlen(path,4096)>=4096||arrange_export_submit||resample_stock_arrange_status(nullptr)!=1)return 0;
 auto*s=session.load();if(!s||!s->live.load()||s->busy.load())return 0;
 std::unique_ptr<ArrangeExportSubmit>j(new ArrangeExportSubmit);j->owner=s;j->epoch=s->epoch.load();j->path=path;
 j->queue=resample_queue_create(image,s->copy,arrange_export_owner,j.get());if(!j->queue)return 0;
 if(!resample_queue_wake(j->queue)){resample_queue_destroy(j->queue);return 0;}
 s->busy.store(true,std::memory_order_release);arrange_export_submit=std::move(j);return 1;
 }catch(...){return 0;}}
extern "C" int rear_arrange_export_poll(void){
 if(!arrange_export_submit)return 0;
 auto&j=*arrange_export_submit;int queue=resample_queue_status(j.queue),state=resample_stock_arrange_status(nullptr);
 if(queue==-2&&state==1){resample_stock_arrange_submit(image,nullptr,j.path.c_str());state=-1;}
 if(queue==1||state==2||state==1)return 1;
 if(!resample_queue_destroy(j.queue))return 1;
 j.owner->busy.store(false,std::memory_order_release);arrange_export_submit.reset();return 2;
}
static void rear_arrange_export_context_dead(void*copy){
 if(!arrange_export_submit||arrange_export_submit->owner->copy!=copy)return;
 resample_stock_arrange_cancel();resample_queue_stop(arrange_export_submit->queue);
}

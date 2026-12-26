#include <chrono>
/* Included by rear_native.cc. Copy/model queue owns lookup and submission;
 * the native exporter owns its independent copied Engine/Program lifetime. */
namespace {
struct PadFreezeSubmit {
 Session*owner=nullptr;uint64_t native_epoch=0;
 std::shared_ptr<PadFreezeRequest>request;
 resample_queue*queue=nullptr;
 std::atomic<bool>started{false};std::chrono::steady_clock::time_point queued;
};
std::unique_ptr<PadFreezeSubmit>pad_freeze_submit;
void pad_freeze_completed(void*user,int invoked){auto*j=(PadFreezeSubmit*)user;if(pad_freeze_native_complete)pad_freeze_native_complete(j->request,invoked!=0);else{j->request->failed.store(true);j->request->finished.store(true,std::memory_order_release);}}
int pad_freeze_owner(void*user){auto&j=*(PadFreezeSubmit*)user;auto&s=*j.owner;
 if(j.started)return 0;
 if(!s.live.load()||s.epoch.load()!=j.native_epoch||j.request->cancel.load()||!pt_epoch||pt_epoch()!=j.request->epoch){pad_freeze_completed(&j,0);return 0;}
 void*registry=FIELD(s.copy,0x98,void*),*mode=nullptr;
 if(registry){void*stack[32],*node=FIELD(registry,0x168,void*);unsigned count=0,visited=0;
  while((node||count)&&!mode){
   while(node){if(count==32||++visited>256){pad_freeze_completed(&j,0);return 0;}stack[count++]=node;node=FIELD(node,0x10,void*);}
   node=stack[--count];void*value=FIELD(node,0x28,void*);
   if(value&&FIELD(value,0,uintptr_t)==image+0x6e10598&&FIELD(value,0x48,uintptr_t)==image+0x6e105f0)mode=value;
   node=FIELD(node,0x18,void*);
  }
 }
 if(!mode){j.request->error="Native Sequence Resample mode unavailable";pad_freeze_completed(&j,0);return 0;}
 j.started=true;j.request->submitted.store(true,std::memory_order_release);
 if(!resample_stock_freeze_start||!resample_stock_freeze_start(image,mode,j.request,pad_freeze_completed,&j))pad_freeze_completed(&j,0);
 return 0;
}
}
int rear_pad_freeze_submit(const std::shared_ptr<PadFreezeRequest>&request){try{
 if(!request)return 0;
 if(pad_freeze_submit){auto&j=*pad_freeze_submit;if(j.request!=request)return 0;
  int status=resample_queue_status(j.queue);
  if(!j.started.load(std::memory_order_acquire)&&!request->finished.load()){
   auto waited=std::chrono::steady_clock::now()-j.queued;
   if(request->cancel.load()||waited>std::chrono::seconds(5)){
    if(!request->cancel.load())request->error="Native render queue did not start in 5 s: retry Freeze";
    request->cancel.store(true);resample_queue_stop(j.queue);status=resample_queue_status(j.queue);
   }else if(status<0){(void)resample_queue_wake(j.queue);status=resample_queue_status(j.queue);}
   if(status<0)pad_freeze_completed(&j,0);
  }
  if(!request->finished.load(std::memory_order_acquire)||status==1)return 1;
  if(!resample_queue_destroy(j.queue))return 1;
  j.owner->busy.store(false,std::memory_order_release);request->released.store(true,std::memory_order_release);pad_freeze_submit.reset();return 2;
 }
 if(request->released.load())return 2;
 auto*s=session.load();if(!s||!s->live.load()||s->busy.load())return 0;
 std::unique_ptr<PadFreezeSubmit>j(new PadFreezeSubmit);j->owner=s;j->native_epoch=s->epoch.load();j->request=request;
 j->queued=std::chrono::steady_clock::now();
 j->queue=resample_queue_create(image,s->copy,pad_freeze_owner,j.get());if(!j->queue)return 0;
 (void)resample_queue_wake(j->queue); /* A full queue is retried by UI poll, with a bounded wait. */
 s->busy.store(true,std::memory_order_release);pad_freeze_submit=std::move(j);return 1;
 }catch(...){return 0;}}
static void rear_pad_freeze_context_dead(void*copy){
 if(!pad_freeze_submit||pad_freeze_submit->owner->copy!=copy)return;
 pad_freeze_submit->request->cancel.store(true,std::memory_order_release);
 resample_queue_stop(pad_freeze_submit->queue);
}

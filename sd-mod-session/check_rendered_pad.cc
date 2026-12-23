#define MPC_MULTI_INPUT_STAGE1 1
#define MPC_MULTI_INPUT_STAGE3 1
#pragma GCC diagnostic ignored "-Wunused-function"
#include "src/rear_native.cc"
#include <cassert>
#include <sys/mman.h>
static uint64_t test_epoch=7;static unsigned occupied_pad[128],loads,releases,parts,freed;static int loader_mode;
static unsigned char copy_model[0x100],things_model[0x200],properties_model[0x1300],program_model[8],pool_model[8],instrument_model[128][0x2320],sample_model[8];
static std::shared_ptr<Assignment>history;static unsigned queue_calls;static int auto_drain=1,queue_accept=1;
extern "C" int resample_queue_wake(resample_queue*){++queue_calls;if(!queue_accept)return 0;if(auto_drain)rendered_pad_request_tick();return 1;}
extern "C" uint64_t pt_epoch(){return test_epoch;}
struct pad_resample_commit{pad_commit_context context;unsigned pad;pad_commit_state state=PAD_COMMIT_READY;};
extern "C" pad_resample_commit*pad_commit_prepare(const pad_commit_context*c,const uintptr_t sample[2],unsigned pad,int overwrite){assert(c&&sample[0]==(uintptr_t)sample_model&&pad<128&&!overwrite);if(occupied_pad[pad]||!c->validate(c->user,PAD_COMMIT_APPLY))return nullptr;auto*p=new pad_resample_commit;p->context=*c;p->pad=pad;++parts;return p;}
extern "C" int pad_commit_apply(pad_resample_commit*p){if(!p->context.validate(p->context.user,PAD_COMMIT_APPLY))return 0;occupied_pad[p->pad]=1;p->state=PAD_COMMIT_APPLIED;return 1;}
extern "C" int pad_commit_undo(pad_resample_commit*p){if(!p->context.validate(p->context.user,PAD_COMMIT_UNDO))return 0;occupied_pad[p->pad]=0;p->state=PAD_COMMIT_UNDONE;return 1;}
extern "C" pad_commit_state pad_commit_status(const pad_resample_commit*p){return p->state;}
extern "C" int pad_commit_destroy(pad_resample_commit*p){delete p;++freed;return 1;}
extern "C" void pad_assignment_release(uintptr_t,uintptr_t sample[2]){if(sample[0])++releases;sample[0]=sample[1]=0;}
extern "C" void rear_load_sample(void*,const uint64_t*file,uintptr_t*sample,uintptr_t,float){assert(file&&*file);++loads;if(loader_mode==1)throw std::runtime_error("load failed");sample[0]=(uintptr_t)sample_model;sample[1]=1;if(loader_mode==2)++test_epoch;}
static void str(void*p,const char*text){*(const char**)p=text;}static void destroy(void*){}
static void construct(void*,const uint64_t*,int,int){}
static void*get_pad(void*p,int pad){assert(p==program_model&&pad>=0&&pad<128);return instrument_model[pad];}
static int has_sample(void*p){for(unsigned n=0;n<128;++n)if(p==instrument_model[n])return occupied_pad[n];assert(false);return 1;}
static int dispatch(void*,const void*p){const auto&command=*(const std::shared_ptr<Assignment>*)p;if(perform(command.get()))return 1;history=command;return 0;}
static void stub(uintptr_t at,void*function){uint32_t code[]={0x58000050,0xd61f0200};memcpy((void*)(image+at),code,8);memcpy((void*)(image+at+8),&function,8);__builtin___clear_cache((char*)(image+at),(char*)(image+at+16));}
int main(){void*memory=mmap(nullptr,0x7500000,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert(memory!=MAP_FAILED);image=(uintptr_t)memory;
 stub(0xf535c0,(void*)str);stub(0xf0a290,(void*)destroy);stub(0x236f110,(void*)destroy);stub(0x19c9850,(void*)construct);stub(0x286bbe0,(void*)get_pad);stub(0x2804760,(void*)has_sample);stub(0x19d0a00,(void*)dispatch);
 Session live;live.copy=copy_model;live.services=(void*)1;live.loader=(void*)2;live.queue=(resample_queue*)3;FIELD(copy_model,0xc8,void*)=properties_model;FIELD(copy_model,0x78,void*)=things_model;FIELD(things_model,0xb8,void*)=program_model;FIELD(properties_model,0x1278,void*)=pool_model;session.store(&live);
 assert(rear_rendered_sample_can_assign(65,7)&&!rear_rendered_sample_can_assign(128,7)&&!rear_rendered_sample_can_assign(65,8));
 assert(rear_rendered_sample_assign("/tmp/rendered-test.wav",65,7)&&rear_rendered_sample_poll()==2&&history&&history->owned_session&&occupied_pad[65]&&loads==1&&releases==1);
 assert(!rear_rendered_sample_can_assign(65,7)&&!rear_rendered_sample_assign("/tmp/rendered-test.wav",65,7)&&loads==1);
 assert(!undo(history.get())&&!occupied_pad[65]);assert(!perform(history.get())&&occupied_pad[65]);
 ++test_epoch;assert(undo(history.get())&&occupied_pad[65]);--test_epoch;assert(!undo(history.get()));assert(!perform(history.get()));
 live.live.store(false);assert(undo(history.get())&&occupied_pad[65]);live.live.store(true);
 live.epoch.fetch_add(1);assert(undo(history.get())&&occupied_pad[65]);live.epoch.fetch_sub(1);
 assert(!undo(history.get()));history.reset();assert(freed==1);
 loader_mode=1;assert(rear_rendered_sample_assign("/tmp/rendered-test.wav",66,7)&&rear_rendered_sample_poll()==-1&&!occupied_pad[66]&&!history);
 loader_mode=2;assert(rear_rendered_sample_assign("/tmp/rendered-test.wav",66,7)&&rear_rendered_sample_poll()==-1&&!occupied_pad[66]&&!history);assert(parts==freed);--test_epoch;
 loader_mode=0;auto_drain=0;unsigned before_loads=loads;assert(rear_rendered_sample_assign("/tmp/rendered-test.wav",66,7)&&rear_rendered_sample_poll()==1);rear_rendered_sample_cancel();rendered_pad_request_tick();assert(rear_rendered_sample_poll()==-1&&loads==before_loads);
 assert(rear_rendered_sample_assign("/tmp/rendered-test.wav",66,7));++test_epoch;assert(rear_rendered_sample_poll()==-1&&loads==before_loads);--test_epoch;
 queue_accept=0;assert(!rear_rendered_sample_assign("/tmp/rendered-test.wav",66,7)&&!rear_rendered_sample_poll());assert(queue_calls>=5);
 session.store(nullptr);munmap(memory,0x7500000);
 puts("PASS rendered pad assignment: captured model/epoch, empty destination, loader and single history command, retained owner through Undo/Redo, occupied/stale/project-change/loader-failure guards, balanced sample/part lifetime; Copy model-owner queue, UI completion receipt/cancel/post-failure, controlled native adapters");return 0;
}

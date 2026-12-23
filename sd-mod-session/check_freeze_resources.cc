/* Production retention adapter, deterministic native ABI/queue fixtures. */
#include <atomic>
#include <memory>
#include <mutex>
#include <cstring>
#include <cassert>
#include <set>
#include <string>
#include <sys/mman.h>
#include "src/resample_queue.h"
#define FIELD(p,o,T) (*reinterpret_cast<T*>(reinterpret_cast<char*>(p)+(o)))
namespace {
uintptr_t image;
struct Session {void*copy=nullptr,*loader=nullptr;std::atomic<bool>live{true},busy{false};std::atomic<uint64_t>epoch{1};};
std::atomic<Session*>session{nullptr};
template<class T>T native(uintptr_t offset){return reinterpret_cast<T>(image+offset);}
}
static uint64_t project_epoch=9;
struct FakeSample {alignas(8) unsigned char memory[0x180]{};std::string name;unsigned refs=1;uint64_t frames=44100;};
static std::set<FakeSample*>pool;static unsigned released,registered,fail_registration;
static void release(FakeSample*p){assert(p&&p->refs);if(!--p->refs){++released;delete p;}}
extern "C" int pad_sample_pool_register(uintptr_t,void*,const uintptr_t sample[2]){auto*p=(FakeSample*)sample[0];if(++registered==fail_registration)return 0;assert(pool.insert(p).second);++p->refs;return 1;}
extern "C" int pad_sample_pool_remove(uintptr_t,void*,const uintptr_t sample[2]){auto*p=(FakeSample*)sample[0];assert(pool.erase(p));release(p);return 1;}
extern "C" void pad_assignment_release(uintptr_t,uintptr_t sample[2]){if(sample[0])release((FakeSample*)sample[0]);sample[0]=sample[1]=0;}
extern "C" void rear_load_sample(void*,const uint64_t*path,uintptr_t*out,uintptr_t,float){auto*p=new FakeSample;std::string s=(const char*)*path;p->name=s.substr(s.find_last_of('/')+1);p->name.resize(p->name.size()-4);FIELD(p,0xa8,const char*)=p->name.c_str();FIELD(p,0x130,void*)=p;out[0]=out[1]=(uintptr_t)p;}
struct resample_queue {int(*tick)(void*);void*user;bool stopped=false,running=false;};
extern "C" resample_queue*resample_queue_create(uintptr_t,void*,int(*tick)(void*),void*user){auto*q=new resample_queue;q->tick=tick;q->user=user;return q;}
extern "C" int resample_queue_wake(resample_queue*q){if(q->stopped)return 0;q->running=true;unsigned guard=0;while(q->tick(q->user))assert(++guard<100);q->running=false;return 1;}
extern "C" int resample_queue_status(resample_queue*q){return q->running?1:q->stopped?-2:0;}
extern "C" void resample_queue_stop(resample_queue*q){q->stopped=true;}
extern "C" int resample_queue_destroy(resample_queue*q){assert(!q->running);delete q;return 1;}
#include "src/freeze_resources.inc"
extern "C" uint64_t pt_epoch(){return project_epoch;}
static void native_string(uint64_t*out,const char*s){*out=(uintptr_t)s;}
static void native_string_end(void*){}
static int channels(void*){return 2;}
static int rate(void*){return 44100;}
static int frames(void*p){return (int)((FakeSample*)p)->frames;}
static void stub(uintptr_t at,void*function){
#if defined(__aarch64__)
 uint32_t code[]={0x58000050,0xd61f0200};std::memcpy((void*)(image+at),code,8);std::memcpy((void*)(image+at+8),&function,8);
#elif defined(__x86_64__)
 unsigned char code[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};std::memcpy(code+2,&function,8);std::memcpy((void*)(image+at),code,sizeof code);
#endif
 __builtin___clear_cache((char*)(image+at),(char*)(image+at+24));
}
int main(){
 image=(uintptr_t)mmap(nullptr,0x3000000,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);assert((void*)image!=MAP_FAILED);
 stub(0xf535c0,(void*)native_string);stub(0xf0a290,(void*)native_string_end);stub(0x2941f70,(void*)channels);stub(0x2941f90,(void*)rate);stub(0x2941f80,(void*)frames);
 alignas(8) unsigned char copy[0xd0]{},properties[0x1280]{},things[0xc0]{};int program=1,pool_owner=2;Session s;s.copy=copy;s.loader=&s;
 FIELD(copy,0xc8,void*)=properties;FIELD(copy,0x78,void*)=things;FIELD(properties,0x1278,void*)=&pool_owner;FIELD(things,0xb8,void*)=&program;session.store(&s);
 const char*paths[]={"/tmp/Freeze-one.wav","/tmp/Freeze-two.wav"};uint64_t lengths[]={44100,44100};
 assert(rear_freeze_resources_begin(paths,lengths,2,project_epoch)&&rear_freeze_resources_poll()==2&&pool.size()==2);
 assert(rear_freeze_resources_finish(0)&&rear_freeze_resources_poll()==-1&&pool.empty()&&released==2);
 registered=0;fail_registration=2;assert(rear_freeze_resources_begin(paths,lengths,2,project_epoch));assert(rear_freeze_resources_poll()==-1&&pool.empty()&&released==4);fail_registration=0;
 assert(rear_freeze_resources_begin(paths,lengths,2,project_epoch)&&rear_freeze_resources_poll()==2);assert(rear_freeze_resources_finish(1)&&rear_freeze_resources_poll()==3&&pool.size()==2);
 for(auto*p:pool){release(p);}pool.clear();
 assert(rear_freeze_resources_begin(paths,lengths,2,project_epoch)&&rear_freeze_resources_poll()==2);rear_freeze_resources_context_dead(copy);++project_epoch;++s.epoch;
 assert(rear_freeze_resources_poll()==-1&&rear_freeze_resources_keep_files()&&pool.size()==2);for(auto*p:pool){release(p);}pool.clear();
 assert(released==8);munmap((void*)image,0x3000000);
 puts("PASS Freeze resources: production two-phase retention, no pad assignment, all-result rollback, second-file failure, commit retention and context death preserving files. Native ABI/queue fixtures; device Save As pending.");
}

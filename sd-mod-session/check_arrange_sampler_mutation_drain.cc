#include "src/arrange_sampler_mutation_drain.h"
#include <thread>
#include <atomic>
#include "src/arrange_sampler_model_gate.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace am_pattern;
namespace {
constexpr std::uintptr_t image=0x100000000ULL;
struct Region{std::uintptr_t address;const void* data;std::size_t size;};
struct Fixture {
    alignas(8) unsigned char project[0x1300]{},pool[0x80]{},track[5][0xc00]{},program[5][0xe00]{};
    std::uintptr_t list[5]{};
    char keys[2][128]={{'A',0},{'B',0}};
    unsigned char code[12]={0x5f,0x24,0x03,0xd5,0x00,0x60,0x01,0x91,0xc0,0x03,0x5f,0xd6};
    Region regions[16]{};
    std::size_t count=0,reads=0;
    SamplerRouteLifecycle lifecycle;
    bool authority=true;
    std::uint64_t epoch=0;
    template<class T> static void put(void* p,std::size_t off,T v){std::memcpy(static_cast<char*>(p)+off,&v,sizeof v);}
    static std::uintptr_t ptr(const void* p){return reinterpret_cast<std::uintptr_t>(p);}
    void region(const void* p,std::size_t n,std::uintptr_t address=0){assert(count<16);regions[count++]={address?address:ptr(p),p,n};}
    Fixture(){
        put(project,0,image+0x6ecc648);put(project,0x1288,ptr(pool));
        put(pool,0,image+0x6dbd208);put(pool,0x60,ptr(list));put(pool,0x68,ptr(list+5));
        for(unsigned i=0;i<5;++i){list[i]=ptr(track[i]);put(track[i],0,image+0x6ecf118);put(track[i],0xbb8,ptr(program[i]));region(track[i],sizeof track[i]);region(program[i],sizeof program[i]);}
        put(program[0],0,image+0x6ec6860);put(program[1],0,image+0x6ec6860);
        put(program[0],0xdc8,ptr(keys[0]));put(program[1],0xdc8,ptr(keys[1]));
        put(program[2],0,image+0x6ec4c80);put(program[3],0,image+0x6ec95f8);put(track[4],0xbb8,std::uintptr_t(0));
        region(project,sizeof project);region(pool,sizeof pool);region(list,sizeof list);region(keys,sizeof keys);region(code,sizeof code,image+0x2925db0);
        
    }
    static bool read(void* c,std::uintptr_t p,void* dst,std::size_t n){
        auto& f=*static_cast<Fixture*>(c);++f.reads;
        assert(!SamplerRouteLifecycle::lease_valid(&f.lifecycle,f.epoch));
        SamplerRouteLifecycle::Read denied(f.lifecycle,f.epoch);assert(!denied);
        assert(!f.lifecycle.begin_change());
        for(std::size_t i=0;i<f.count;++i){auto& r=f.regions[i];if(p>=r.address && p-r.address<=r.size && n<=r.size-(p-r.address)){
            std::memcpy(dst,static_cast<const char*>(r.data)+(p-r.address),n);return true;}}
        return false;
    }
    static bool valid(void* c,std::uint64_t e){auto& f=*static_cast<Fixture*>(c);return f.authority&&e==f.epoch;}
    SamplerNativeProjectRead source(){SamplerNativeProjectRead s{};s.image=image;s.project=project;s.epoch=epoch;s.read=read;s.read_context=this;s.lease_valid=valid;s.lease_context=this;return s;}
    std::uint64_t change(){return epoch=lifecycle.begin_change();}
};

}
extern "C" int voice_guard_audio_owned(void){return 1;}
extern "C" int voice_guard_strict_enabled(void){return 1;}
namespace {
struct Calls { unsigned count=0; void* owner=nullptr; void* known=nullptr; void* recovery=nullptr; bool allow_retire=false; SamplerRouteLifecycle* routes=nullptr; std::uint64_t epoch=0; };
bool kill(void* context,const SamplerVoiceToken& token,unsigned offset){
    auto& c=*static_cast<Calls*>(context);
    assert(offset==0 && SamplerRouteLifecycle::lease_valid(c.routes,c.epoch));
    void* p=reinterpret_cast<void*>(token.voice);assert(p==c.known || p==c.recovery);++c.count;
    if(c.allow_retire) am_sampler_retire_seen(c.owner,p);
    return true;
}
SamplerVoiceToken add(void* owner,void* voice){
    am_sampler_init_seen(voice);am_sampler_register_seen(owner,voice);
    am_sampler_registry_entry e{};assert(am_sampler_native_lookup(reinterpret_cast<std::uintptr_t>(voice),&e));
    SamplerVoiceToken t{};t.owner=e.owner;t.voice=e.voice;t.generation=e.generation;return t;
}
}
int main(){
    Fixture f;auto epoch=f.change();assert(f.lifecycle.publish(epoch,f.source()));
    ArrangeExecutor e{};SamplerNativeBackend b{};SamplerOwnedVoice storage[4]{};
    IndependentEventPlan plan{};plan.project_epoch=epoch;
    e.epoch=epoch;e.state=ArrangeExecutorState::Running;e.faulted=true;
    b.epoch=epoch;b.lease_valid=SamplerRouteLifecycle::lease_valid;b.lease_context=&f.lifecycle;
    b.route_lookup=SamplerRouteLifecycle::lookup;b.route_context=&f.lifecycle;
    int owner=0,known=0,recovery=0,foreign=0;
    Calls c{};c.owner=&owner;c.known=&known;c.recovery=&recovery;c.routes=&f.lifecycle;c.epoch=epoch;
    b.kill=kill;b.invoke_context=&c;
    auto api=arrange_sampler_native_backend();assert(arrange_sampler_configure_multi(e.sampler,plan,storage,4,api,&b));
    SamplerMutationDrain barrier(f.lifecycle,e,b,epoch);
    assert(!barrier.blocks_dispatch()&&!barrier.acknowledged()&&!barrier.service(128)&&!barrier.close_routes());
    std::thread control([&]{assert(barrier.request());assert(!barrier.request());assert(barrier.blocks_dispatch());assert(!barrier.close_routes());});control.join();
    assert(!barrier.service(128)); // no native owner
    am_sampler_registry reg{};am_sampler_registry_entry entries[8]{};
    assert(am_sampler_registry_init(&reg,entries,8,epoch));
    const auto old=am_sampler_render_enter(1);assert(am_sampler_ownership_arm());assert(am_sampler_native_bind_registry(&reg));
    auto t=add(&owner,&known);auto r=add(&owner,&recovery);auto x=add(&owner,&foreign);
    e.sampler.storage[0]=SamplerOwnedVoice(1,epoch,t);e.sampler.count=1;e.sampler.last_id=1;
    b.ownership_uncertain=true;b.recovery_pending=true;b.recovery_after=t.generation;b.recovery_through=r.generation;
    assert(!barrier.service(0)&&!barrier.service(8193));
    b.epoch=epoch+1;assert(!barrier.service(128));b.epoch=epoch;
    e.sampler.multi_backend.drained=nullptr;assert(!barrier.service(128));e.sampler.multi_backend=api;
    {SamplerRouteLifecycle::Read lease(f.lifecycle,epoch);assert(lease);assert(!barrier.service(128));}
    assert(c.count==0&&!barrier.acknowledged());
    assert(!barrier.service(128)&&c.count==1&&e.sampler.count==1&&!barrier.acknowledged());
    assert(!barrier.close_routes());
    puts("PASS request blocks new dispatch by contract; invalid authority, epoch, callbacks and pending tail cannot acknowledge");
    c.allow_retire=true;
    assert(barrier.service(128)&&c.count==3&&e.sampler.count==0&&!b.ownership_uncertain&&!b.recovery_pending);
    assert(e.state==ArrangeExecutorState::Fault&&barrier.acknowledged()&&barrier.blocks_dispatch());
    assert(!SamplerRouteLifecycle::lease_valid(&f.lifecycle,epoch));
    am_sampler_registry_entry remaining{};assert(am_sampler_native_lookup(x.voice,&remaining)&&reg.count==1);
    assert(!am_sampler_native_unbind_registry()); // foreign stock voice remains untouched
    assert(!barrier.service(128));
    std::uint64_t ticket=0;std::thread closer([&]{assert(barrier.acknowledged());ticket=barrier.close_routes();assert(ticket>epoch);assert(!barrier.close_routes());});closer.join();
    assert(f.lifecycle.drained(ticket));{SamplerRouteLifecycle::Read denied(f.lifecycle,epoch);assert(!denied);}
    puts("PASS explicit faulted stop retry, captured tail and recovery window drained; foreign voice untouched; close after lease exit");
    am_sampler_retire_seen(&owner,&foreign);assert(am_sampler_native_unbind_registry());am_sampler_ownership_disarm();am_sampler_render_leave(old);
}

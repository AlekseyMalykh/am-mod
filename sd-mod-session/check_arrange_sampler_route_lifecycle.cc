#include "src/arrange_sampler_route_lifecycle.h"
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
bool lookup(Fixture& f,const char* key,std::uint64_t e,void*& t,void*& p){InstrumentTarget target{};target.program_key=key;IndependentEvent event{};return SamplerRouteLifecycle::lookup(&f.lifecycle,target,event,e,&t,&p);}
}
int main(){
    Fixture f;void* t=nullptr;void* p=nullptr;
    auto e=f.change();assert(e&&f.lifecycle.drained(e));
    assert(!lookup(f,"A",e,t,p));assert(f.lifecycle.publish(e,f.source()));
    assert(!f.lifecycle.publish(e,f.source()));assert(!lookup(f,"A",e,t,p));
    f.authority=false;const auto reads=f.reads;
    {SamplerRouteLifecycle::Read lease(f.lifecycle,e);assert(lease);
     assert(lookup(f,"A",e,t,p)&&t==f.track[0]&&p==f.program[0]);
     assert(lookup(f,"B",e,t,p)&&t==f.track[1]&&p==f.program[1]);
     assert(!lookup(f,"A",e+1,t,p)&&!t&&!p);}
    assert(f.reads==reads);puts("PASS closed preparation, publish, two routes, RT lookup has no native reads or external preparation authority");
    std::atomic<unsigned> phase{0};
    std::thread audio([&]{SamplerRouteLifecycle::Read lease(f.lifecycle,e);assert(lease);phase.store(1);while(phase.load()!=2)std::this_thread::yield();
        void* x=nullptr;void* y=nullptr;assert(lookup(f,"A",e,x,y)&&x==f.track[0]);phase.store(3);});
    while(phase.load()!=1)std::this_thread::yield();
    auto e2=f.change();assert(e2>e&&!f.lifecycle.drained(e2));
    {SamplerRouteLifecycle::Read denied(f.lifecycle,e);assert(!denied);}
    f.authority=true;assert(!f.lifecycle.publish(e2,f.source()));assert(f.reads==reads);
    phase.store(2);audio.join();assert(phase.load()==3&&f.lifecycle.drained(e2));
    std::strcpy(f.keys[0],"C");auto old=f.source();auto e3=f.change();
    assert(!f.lifecycle.drained(e2)&&!f.lifecycle.publish(e2,old));assert(f.lifecycle.publish(e3,f.source()));
    {SamplerRouteLifecycle::Read stale(f.lifecycle,e);assert(!stale);SamplerRouteLifecycle::Read lease(f.lifecycle,e3);assert(lease);assert(!lookup(f,"A",e3,t,p));assert(lookup(f,"C",e3,t,p)&&t==f.track[0]);}
    puts("PASS close preserves active reader, no publish before drain, stale completion rejected, new table replaces old");
    auto e4=f.change();f.authority=false;assert(!f.lifecycle.publish(e4,f.source()));assert(!f.lifecycle.drained(e4));
    f.authority=true;assert(!f.lifecycle.publish(e4,f.source()));
    {SamplerRouteLifecycle::Read denied(f.lifecycle,e4);assert(!denied);}
    auto e5=f.change();f.code[0]=0;assert(!f.lifecycle.publish(e5,f.source()));
    {SamplerRouteLifecycle::Read denied(f.lifecycle,e5);assert(!denied);}
    f.code[0]=0x5f;auto e6=f.change();assert(f.lifecycle.publish(e6,f.source()));
    puts("PASS revoked authority, malformed model and consumed ticket stay closed; fresh ticket recovers");
    for(unsigned i=0;i<1000;++i){auto next=f.change();assert(f.lifecycle.drained(next));assert(f.lifecycle.publish(next,f.source()));
       std::thread reader([&]{SamplerRouteLifecycle::Read lease(f.lifecycle,next);assert(lease);void* x=nullptr;void* y=nullptr;assert(lookup(f,"C",next,x,y)&&x==f.track[0]);});reader.join();}
    assert(f.lifecycle.drained(f.change()));puts("PASS 1000 cross-thread publication/lookup cycles with synthetic model");
}

#include "src/arrange_sampler_native_project_routes.h"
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
    SamplerModelGate gate;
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
        assert(gate.publish(7));
    }
    static bool read(void* c,std::uintptr_t p,void* dst,std::size_t n){
        auto& f=*static_cast<Fixture*>(c);++f.reads;
        for(std::size_t i=0;i<f.count;++i){auto& r=f.regions[i];if(p>=r.address && p-r.address<=r.size && n<=r.size-(p-r.address)){
            std::memcpy(dst,static_cast<const char*>(r.data)+(p-r.address),n);return true;}}
        return false;
    }
    SamplerNativeProjectRead source(){SamplerNativeProjectRead s{};s.image=image;s.project=project;s.epoch=7;s.read=read;s.read_context=this;s.lease_valid=SamplerModelGate::lease_valid;s.lease_context=&gate;return s;}
    bool prepare(SamplerProjectRoutes& index){return arrange_sampler_prepare_native_project_routes(source(),index);}
};
bool lookup(SamplerProjectRoutes& index,const char* key,void*& t,void*& p){InstrumentTarget target{};target.program_key=key;IndependentEvent e{};return SamplerProjectRoutes::lookup(&index,target,e,7,&t,&p);}
}
int main(){
    {Fixture f;SamplerProjectRoutes index;void* t=nullptr;void* p=nullptr;assert(!f.prepare(index)&&!f.reads);
     {SamplerModelReadLease lease(f.gate,7);assert(lease);assert(f.prepare(index));assert(lookup(index,"A",t,p)&&t==f.track[0]&&p==f.program[0]);assert(lookup(index,"B",t,p)&&t==f.track[1]&&p==f.program[1]);assert(!lookup(index,"C",t,p)&&!t&&!p);}
     assert(!lookup(index,"A",t,p)&&!t&&!p);puts("PASS pinned layout, two DrumPrograms, ignores Audio/MIDI/null Program, no lease no reads");}
    {Fixture f;SamplerProjectRoutes index;SamplerModelReadLease lease(f.gate,7);assert(lease);std::strcpy(f.keys[1],"A");assert(f.prepare(index));void* t=nullptr;void* p=nullptr;assert(!lookup(index,"A",t,p)&&!t&&!p);puts("PASS duplicate Program Key fails closed at lookup");}
    for(unsigned fault=0;fault<13;++fault){Fixture f;SamplerProjectRoutes index;SamplerModelReadLease lease(f.gate,7);assert(lease);
      switch(fault){
      case 0:f.code[0]=0;break;
      case 1:Fixture::put(f.project,0,std::uintptr_t(1));break;
      case 2:Fixture::put(f.pool,0,std::uintptr_t(1));break;
      case 3:Fixture::put(f.pool,0x68,Fixture::ptr(f.list)-8);break;
      case 4:Fixture::put(f.pool,0x68,Fixture::ptr(f.list)+8*(max_routes+1));break;
      case 5:f.list[1]=f.list[0];break;
      case 6:Fixture::put(f.track[0],0,std::uintptr_t(1));break;
      case 7:Fixture::put(f.program[0],0,std::uintptr_t(1));break;
      case 8:Fixture::put(f.program[0],0xdc8,std::uintptr_t(8));break;
      case 9:std::memset(f.keys[0],'x',128);break;
      case 10:f.keys[0][0]=0;break;
      case 11:Fixture::put(f.pool,0x68,Fixture::ptr(f.list)+1);break;
      case 12:f.list[0]=8;break;
      }
      assert(!f.prepare(index));void* t=nullptr;void* p=nullptr;assert(!lookup(index,"A",t,p)&&!t&&!p);
    }
    puts("PASS 13 malformed image/model/list/Track/Program/key cases; no published route");
    {Fixture f;SamplerProjectRoutes index;auto s=f.source();SamplerModelReadLease lease(f.gate,7);assert(lease);s.epoch=8;assert(!arrange_sampler_prepare_native_project_routes(s,index)&&!f.reads);}
    puts("PASS stale epoch rejected before reading native memory");
}

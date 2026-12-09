#include "src/arrange_sampler_project_routes.h"
#include <cassert>
#include <cstdio>
using namespace am_pattern;
struct Lease { bool active=true; unsigned calls=0; unsigned invalidate_at=0; };
static bool valid(void* p,std::uint64_t epoch){
    auto& l=*static_cast<Lease*>(p); ++l.calls;
    return l.active && epoch==7 && l.calls!=l.invalidate_at;
}
static SamplerProjectRoute route(const char* key,void* t,void* p){
    SamplerProjectRoute r; r.key=key; r.track=t; r.program=p; return r;
}
int main(){
    int a=1,b=2,c=3,d=4,e=5; Lease lease;
    SamplerProjectRoute routes[]={route("B",&b,&d),route("A",&a,&c)};
    SamplerProjectRoutes table;
    assert(table.prepare(7,routes,2,valid,&lease));
    assert(!table.prepare(7,routes,2,valid,&lease));
    routes[0].key="changed"; // copied, not borrowed key storage
    InstrumentTarget target{}; IndependentEvent ev{};
    void* t=nullptr; void* p=nullptr; SamplerRouteLookup cb=SamplerProjectRoutes::lookup;
    target.program_key="A"; ev.note.track=99;
    assert(cb(&table,target,ev,7,&t,&p)&&t==&a&&p==&c);
    ev.note.track=1; assert(cb(&table,target,ev,7,&t,&p)&&t==&a&&p==&c);
    target.program_key="B"; assert(cb(&table,target,ev,7,&t,&p)&&t==&b&&p==&d);
    puts("PASS two programs; copied keys; Arrange row does not select native Track");
    auto reject=[&](std::uint64_t epoch){t=&a;p=&c;assert(!cb(&table,target,ev,epoch,&t,&p)&&!t&&!p);};
    reject(8); reject(0); lease.active=false; reject(7); lease.active=true;
    lease.invalidate_at=lease.calls+2; reject(7); lease.invalidate_at=0;
    target.program_key="unknown"; reject(7); target.program_key=unassigned_program_key; reject(7);
    target.program_key="A"; target.synth_track=3; reject(7); target.synth_track=0;
    target.pad=128; reject(7); target.pad=0; target.source_note=128; reject(7);target.source_note=0;
    puts("PASS stale/nonexistent epoch, revoked lease, invalid target; cleared outputs");
    SamplerProjectRoute ambiguous[]={route("A",&a,&c),route("A",&b,&c),route("B",&e,&d)};
    SamplerProjectRoutes other; assert(other.prepare(7,ambiguous,3,valid,&lease));
    t=&a;p=&c;assert(!cb(&other,target,ev,7,&t,&p)&&!t&&!p);
    target.program_key="B";assert(cb(&other,target,ev,7,&t,&p)&&t==&e&&p==&d);
    SamplerProjectRoute invalid[]={route("A",&a,&c),route("B",&a,&d)};
    SamplerProjectRoutes bad;assert(!bad.prepare(7,invalid,2,valid,&lease));
    invalid[1]=route("B",&b,&c);assert(!bad.prepare(7,invalid,2,valid,&lease));
    invalid[1]=route("B",nullptr,&d);assert(!bad.prepare(7,invalid,2,valid,&lease));
    assert(!bad.prepare(7,invalid,max_routes+1,valid,&lease));
    assert(!cb(&bad,target,ev,7,&t,&p)&&!t&&!p);
    puts("PASS ambiguous key refused; unrelated unique key works; inconsistent candidates rejected");
}

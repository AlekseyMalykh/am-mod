#include "src/arrange_sampler_model_gate.h"
#include "src/arrange_sampler_project_routes.h"
#include <cassert>
#include <cstdio>
#include <thread>
#include <atomic>
using namespace am_pattern;

static void deterministic(){
    SamplerModelGate gate,other;
    assert(gate.closed_and_drained());
    assert(!gate.publish(0));
    assert(!gate.publish(SamplerModelGate::max_epoch()+1));
    assert(gate.publish(7)); assert(other.publish(1));
    assert(!gate.publish(8));
    assert(!SamplerModelGate::lease_valid(&gate,7));
    SamplerProjectRoutes table;
    int track=1,program=2;
    SamplerProjectRoute route;route.key="A";route.track=&track;route.program=&program;
    assert(!table.prepare(7,&route,1,SamplerModelGate::lease_valid,&gate));
    {
        SamplerModelReadLease wrong(gate,6);assert(!wrong);
        SamplerModelReadLease lease(gate,7);assert(lease);
        SamplerModelReadLease nested(gate,7);assert(!nested);
        SamplerModelReadLease cross(other,1);assert(!cross);
        assert(table.prepare(7,&route,1,SamplerModelGate::lease_valid,&gate));
        InstrumentTarget target{};target.program_key="A";IndependentEvent ev{};
        void* t=nullptr;void* p=nullptr;
        assert(SamplerProjectRoutes::lookup(&table,target,ev,7,&t,&p));
        assert(t==&track && p==&program);
        std::thread writer([&]{
            assert(!SamplerModelGate::lease_valid(&gate,7));
            SamplerModelReadLease blocked(gate,7);assert(!blocked);
            gate.close();
            assert(!gate.closed_and_drained());assert(!gate.publish(8));
            SamplerModelReadLease closed(gate,7);assert(!closed);
        });writer.join();
        assert(SamplerModelGate::lease_valid(&gate,7));
        assert(!SamplerModelGate::lease_valid(&gate,8));
        assert(SamplerProjectRoutes::lookup(&table,target,ev,7,&t,&p));
    }
    assert(gate.closed_and_drained());
    assert(!SamplerModelGate::lease_valid(&gate,7));
    assert(!gate.publish(7));assert(!gate.publish(6));assert(gate.publish(8));
    {
        SamplerModelReadLease stale(gate,7);assert(!stale);
        SamplerModelReadLease lease(gate,8);assert(lease);
        InstrumentTarget target{};target.program_key="A";IndependentEvent ev{};
        void* t=&track;void* p=&program;
        assert(!SamplerProjectRoutes::lookup(&table,target,ev,7,&t,&p));assert(!t&&!p);
        assert(!SamplerProjectRoutes::lookup(&table,target,ev,8,&t,&p));assert(!t&&!p);
    }
    gate.close();assert(gate.closed_and_drained());
    assert(gate.publish(SamplerModelGate::max_epoch()));
    gate.close();assert(!gate.publish(1));assert(!gate.publish(SamplerModelGate::max_epoch()));
    other.close();assert(other.closed_and_drained());
    puts("PASS scoped/thread-affine lease, close/drain, route lookup, stale epoch and exhaustion");
}

static void stress(){
    SamplerModelGate gate;
    std::atomic<std::uint64_t> announced{0}, seen{0};
    std::atomic<bool> done{false};
    // Intentionally non-atomic model: publication and reader drain must
    // establish happens-before in both directions, not merely epoch equality.
    std::uint64_t model=0;
    constexpr std::uint64_t rounds=20000;
    std::thread reader([&]{
        while(!done.load(std::memory_order_acquire)){
            const auto epoch=announced.load(std::memory_order_acquire);
            SamplerModelReadLease lease(gate,epoch);
            if(!lease){std::this_thread::yield();continue;}
            assert(SamplerModelGate::lease_valid(&gate,epoch));
            assert(model==epoch);
            seen.store(epoch,std::memory_order_release);
            // Writer may close during this interval, but cannot touch model.
            std::this_thread::yield();
            assert(SamplerModelGate::lease_valid(&gate,epoch));
            assert(model==epoch);
        }
    });
    for(std::uint64_t epoch=1;epoch<=rounds;++epoch){
        gate.close();
        while(!gate.closed_and_drained())std::this_thread::yield();
        model=epoch;
        assert(gate.publish(epoch));
        announced.store(epoch,std::memory_order_release);
        while(seen.load(std::memory_order_acquire)!=epoch)std::this_thread::yield();
    }
    gate.close();while(!gate.closed_and_drained())std::this_thread::yield();
    done.store(true,std::memory_order_release);reader.join();
    assert(gate.closed_and_drained());
    puts("PASS 20000 cross-thread publish/read/close/drain cycles with synthetic model");
}
int main(){deterministic();stress();}

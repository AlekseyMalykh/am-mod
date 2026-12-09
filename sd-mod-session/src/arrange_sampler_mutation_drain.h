#ifndef AM_ARRANGE_SAMPLER_MUTATION_DRAIN_H
#define AM_ARRANGE_SAMPLER_MUTATION_DRAIN_H
#include "arrange_executor.h"
#include "arrange_sampler_backend.h"
#include "arrange_sampler_route_lifecycle.h"
#include <atomic>

namespace am_pattern {
// Experimental, one-shot barrier for one configured native executor/epoch.
// NOT a native owner or mutation hook. Keep all references alive; one serialized
// control owner and one serialized live audio owner. After request, audio must
// check blocks_dispatch() before every normal executor dispatch (an in-flight
// block may finish), call service on subsequent blocks, and never start new
// work for this session. No other close/publish/stop/reset/rebind calls may race.
// A drain acknowledgement covers Arrange-owned voices, NOT all stock voices or
// registry detach. Control must also prove native writer coverage, registry
// retirement/detach and lifecycle.drained(ticket) before any native mutation.
class SamplerMutationDrain {
public:
    SamplerMutationDrain(SamplerRouteLifecycle& routes,ArrangeExecutor& executor,
                         SamplerNativeBackend& backend,std::uint64_t epoch) noexcept
        : routes_(routes),executor_(executor),backend_(backend),epoch_(epoch) {}
    SamplerMutationDrain(const SamplerMutationDrain&)=delete;
    SamplerMutationDrain& operator=(const SamplerMutationDrain&)=delete;
    bool request() noexcept; // control, nonblocking
    bool blocks_dispatch() const noexcept;
    bool acknowledged() const noexcept;
    bool service(unsigned frames) noexcept; // audio only; no already-held model lease
    std::uint64_t close_routes() noexcept; // control only, once after acknowledgement
private:
    enum State : unsigned { Idle, Requested, Acknowledged, Closed };
    static_assert(ATOMIC_INT_LOCK_FREE==2,"always lock-free state required");
    std::atomic<unsigned> state_{Idle};
    SamplerRouteLifecycle& routes_;
    ArrangeExecutor& executor_;
    SamplerNativeBackend& backend_;
    const std::uint64_t epoch_;
};
}
#endif

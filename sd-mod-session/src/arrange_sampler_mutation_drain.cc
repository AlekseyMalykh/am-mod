#include "arrange_sampler_mutation_drain.h"
namespace am_pattern {
bool SamplerMutationDrain::request() noexcept {
    unsigned expected=Idle;
    return epoch_ && state_.compare_exchange_strong(expected,Requested);
}
bool SamplerMutationDrain::blocks_dispatch() const noexcept {
    return state_.load(std::memory_order_acquire)!=Idle;
}
bool SamplerMutationDrain::acknowledged() const noexcept {
    const auto s=state_.load(std::memory_order_acquire);
    return s==Acknowledged || s==Closed;
}
bool SamplerMutationDrain::service(unsigned frames) noexcept {
    if(state_.load(std::memory_order_acquire)!=Requested || !frames || frames>8192)
        return false;
    auto& e=executor_; auto& b=backend_;
    // Do not even touch owner-only state outside the live native authority.
    if(!am_sampler_native_dispatch_permitted() || !am_sampler_native_epoch_valid(epoch_)) return false;
    {
        SamplerRouteLifecycle::Read lease(routes_,epoch_);
        if(!lease || b.epoch!=epoch_ || e.epoch!=epoch_ || e.sampler.epoch!=epoch_ ||
           b.lease_valid!=SamplerRouteLifecycle::lease_valid || b.lease_context!=&routes_ ||
           b.route_lookup!=SamplerRouteLifecycle::lookup || b.route_context!=&routes_ ||
           b.dispatching || e.sampler.dispatching || !e.sampler.configured || !e.sampler.multi ||
           e.sampler.context!=&b) return false;
        const auto expected=arrange_sampler_native_backend();
        const auto& api=e.sampler.multi_backend;
        if(api.on!=expected.on || api.off!=expected.off || api.kill!=expected.kill ||
           api.reconcile!=expected.reconcile || api.drained!=expected.drained) return false;
        b.frames=frames;
        try {
            // Explicit stop retries even when executor.faulted is true. Unlike
            // normal process(), this cannot issue a new Note On.
            if(!arrange_executor_stop(e)) return false;
        } catch(...) { return false; }
        if(e.sampler.configured || e.sampler.count || e.scheduler.count || e.scheduler.pending_count ||
           e.scheduler.started || e.timeline.running || b.ownership_uncertain || b.recovery_pending ||
           !am_sampler_native_dispatch_permitted() || !am_sampler_native_epoch_valid(epoch_) ||
           !SamplerRouteLifecycle::lease_valid(&routes_,epoch_)) return false;
    } // lease must be released before the control thread sees acknowledgement
    state_.store(Acknowledged,std::memory_order_release);
    return true;
}
std::uint64_t SamplerMutationDrain::close_routes() noexcept {
    if(state_.load(std::memory_order_acquire)!=Acknowledged) return 0;
    const auto ticket=routes_.begin_change();
    if(ticket) state_.store(Closed,std::memory_order_release);
    return ticket;
}
}

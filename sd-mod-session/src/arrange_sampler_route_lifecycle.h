#ifndef AM_ARRANGE_SAMPLER_ROUTE_LIFECYCLE_H
#define AM_ARRANGE_SAMPLER_ROUTE_LIFECYCLE_H
#include "arrange_sampler_model_gate.h"
#include "arrange_sampler_native_project_routes.h"
#include <memory>

namespace am_pattern {
// Experimental publication coordinator. NOT a native lifetime owner.
// One externally serialized control owner must cover every native writer,
// including async completion and destruction; drain native voices separately
// BEFORE closing admission. No mutation until drained(ticket), no publication
// until every writer is done and the external preparation lease is held.
// Keep this object alive until all potential callers (not just readers) stop.
// No production hooks or native calls are installed by this module.
class SamplerRouteLifecycle {
public:
    SamplerRouteLifecycle() noexcept = default;
    ~SamplerRouteLifecycle() noexcept;
    SamplerRouteLifecycle(const SamplerRouteLifecycle&)=delete;
    SamplerRouteLifecycle& operator=(const SamplerRouteLifecycle&)=delete;
    // Control only. Invalidates previous tickets, closes without waiting.
    // 0 means refusal/exhaustion; no mutation authorized by a zero ticket.
    std::uint64_t begin_change() noexcept;
    bool drained(std::uint64_t ticket) const noexcept;
    // Control only, after all writers finish. source.epoch must equal ticket.
    // source.lease_valid is external authority for preparation, not RT.
    // A started preparation consumes the ticket even on failure.
    bool publish(std::uint64_t ticket,const SamplerNativeProjectRead& source) noexcept;
    class Read {
    public:
        Read(SamplerRouteLifecycle& owner,std::uint64_t epoch) noexcept : lease_(owner.gate_,epoch) {}
        explicit operator bool() const noexcept { return bool(lease_); }
    private:
        SamplerModelReadLease lease_;
    };
    // RT callbacks: context is the stable coordinator, not a replaceable table.
    static bool lease_valid(void*,std::uint64_t) noexcept;
    static bool lookup(void*,const InstrumentTarget&,const IndependentEvent&,
                       std::uint64_t,void**,void**) noexcept;
private:
    static bool index_valid(void*,std::uint64_t) noexcept;
    SamplerModelGate gate_;
    std::unique_ptr<SamplerProjectRoutes> table_;
    std::uint64_t serial_=0,pending_=0;
    bool busy_=false;
};
}
#endif

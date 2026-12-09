#ifndef AM_ARRANGE_SAMPLER_PROJECT_ROUTES_H
#define AM_ARRANGE_SAMPLER_PROJECT_ROUTES_H
#include "arrange_sampler_resolve.h"

namespace am_pattern {
// Experimental control-side route index. NOT a native lifetime owner.
// Candidates must already be validated as members of the same native project,
// with confirmed Track/Program types and exact keys, under an actual lease.
// The owner must keep the table and native objects alive for each admitted
// dispatch; close admission and drain readers before mutation/destruction.
// No publication or real native provider is implemented here.
struct SamplerProjectRoute {
    std::string key;
    void* track=nullptr;
    void* program=nullptr;
};
class SamplerProjectRoutes {
public:
    using LeaseValid=bool(*)(void*,std::uint64_t);
    SamplerProjectRoutes()=default;
    SamplerProjectRoutes(const SamplerProjectRoutes&)=delete;
    SamplerProjectRoutes& operator=(const SamplerProjectRoutes&)=delete;
    // Build once, off RT. Failure leaves empty/unpublished object. All lease
    // calls must be nonthrowing; validity checks alone do not pin objects.
    bool prepare(std::uint64_t epoch, const SamplerProjectRoute* entries,
                 std::size_t count, LeaseValid valid, void* context);
    // SamplerRouteLookup-compatible. No allocations, locks or native reads.
    static bool lookup(void*,const InstrumentTarget&,const IndependentEvent&,
                       std::uint64_t,void**,void**) noexcept;
private:
    std::uint64_t epoch_=0;
    LeaseValid valid_=nullptr;
    void* context_=nullptr;
    std::vector<SamplerProjectRoute> routes_;
};
}
#endif

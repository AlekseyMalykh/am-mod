#ifndef AM_ARRANGE_SAMPLER_NATIVE_PROJECT_ROUTES_H
#define AM_ARRANGE_SAMPLER_NATIVE_PROJECT_ROUTES_H
#include "arrange_sampler_project_routes.h"

namespace am_pattern {
// OFF-RT, experimental, pinned MPC Sample 1.3.0 layout decoder.
// A real owner must supply a verified Project belonging to the dispatch engine,
// authenticated image, readable memory, and a lifetime lease covering ALL reads.
// The reader must copy exactly n bytes or return false; it must never dereference
// untrusted addresses without its own guarantee of readability/lifetime.
// This interface does not discover the owner, acquire a lease, publish a table,
// pin native objects, or install hooks. No selected Track fallback.
struct SamplerNativeProjectRead {
    std::uintptr_t image=0;
    void* project=nullptr;
    std::uint64_t epoch=0;
    SamplerProjectRoutes::LeaseValid lease_valid=nullptr;
    void* lease_context=nullptr;
    bool (*read)(void*,std::uintptr_t,void*,std::size_t)=nullptr;
    void* read_context=nullptr;
};
// Builds once under the supplied lease. The callback/context used to validate
// the lease must remain alive for every subsequent lookup. The model owner
// must retain all table and native object lifetimes until readers drain.
// Known Audio/MIDI and null Program tracks are ignored; unknown types fail
// closed. Empty sampler index and malformed project fail without publication.
bool arrange_sampler_prepare_native_project_routes(
    const SamplerNativeProjectRead&, SamplerProjectRoutes&) noexcept;
}
#endif

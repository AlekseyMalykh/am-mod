
#ifndef AM_ARRANGE_SAMPLER_BACKEND_H
#define AM_ARRANGE_SAMPLER_BACKEND_H

#include "arrange_sampler_track_event.h"

namespace am_pattern {

struct SamplerNativeBackend {
    std::uintptr_t image=0;
    void* engine=nullptr;
    std::uint64_t epoch=0;
    unsigned frames=0;

    am_midi_choice_get get=nullptr;

    SamplerTriggerInvoke trigger=nullptr;
    SamplerReleaseInvoke release=nullptr;
    SamplerReleaseInvoke kill=nullptr;

    void* invoke_context=nullptr;

    am_sampler_registry_entry* captured=nullptr;
    std::size_t capture_capacity=0;

    bool faulted=false;
    bool ownership_uncertain=false;
    bool recovery_pending=false;
    std::uint64_t recovery_after=0;
    std::uint64_t recovery_through=0;
    bool dispatching=false;

    // Must be supplied by a verified native lifetime owner.
    // Strict Guard alone is not sufficient.
    bool (*lease_valid)(void*,std::uint64_t)=nullptr;
    void* lease_context=nullptr;

    // Explicit project-owned route, never the selected Track fallback.
    SamplerRouteLookup route_lookup=nullptr;
    void* route_context=nullptr;
};

SamplerMultiBackend arrange_sampler_native_backend();

}

#endif

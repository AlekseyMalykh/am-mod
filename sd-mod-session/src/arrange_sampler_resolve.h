#ifndef AM_ARRANGE_SAMPLER_RESOLVE_H
#define AM_ARRANGE_SAMPLER_RESOLVE_H

#include "arrange_event_plan.h"

namespace am_pattern {

struct SamplerResolvedPad {
    void* program=nullptr;
    void* instrument=nullptr;

    unsigned pad=0;
    unsigned midi_note=0;

    std::uint64_t epoch=0;
    bool occupied=false;
};

/*
 * Borrowed native objects.
 * Caller must hold a valid project/model lifetime lease.
 * No object lifetime extension is performed here.
 */


struct SamplerResolvedTrack {
    void* engine=nullptr;
    void* things=nullptr;
    void* track=nullptr;
    void* output=nullptr;
    SamplerResolvedPad pad{};
};

/* Borrowed objects, valid only under a verified
 * project/model lifetime lease.
 */
bool arrange_sampler_resolve_track(
    std::uintptr_t image,
    void* engine,
    const InstrumentTarget& target,
    std::uint64_t epoch,
    SamplerResolvedTrack& out
);

// Route provider must return borrowed objects owned by the same verified
// model lease. It must not consult the selected UI Track as a fallback.
using SamplerRouteLookup = bool(*)(void*, const InstrumentTarget&,
    const IndependentEvent&, std::uint64_t, void**, void**);

bool arrange_sampler_resolve_explicit_track(
    std::uintptr_t image, void* engine, void* track, void* program,
    const InstrumentTarget& target, std::uint64_t epoch,
    SamplerResolvedTrack& out);

bool arrange_sampler_resolve_pad(
    std::uintptr_t image,
    void* program,
    const InstrumentTarget& target,
    std::uint64_t epoch,
    SamplerResolvedPad& out
);

}

#endif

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

bool arrange_sampler_resolve_pad(
    std::uintptr_t image,
    void* program,
    const InstrumentTarget& target,
    std::uint64_t epoch,
    SamplerResolvedPad& out
);

}

#endif

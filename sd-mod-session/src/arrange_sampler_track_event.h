#ifndef AM_ARRANGE_SAMPLER_TRACK_EVENT_H
#define AM_ARRANGE_SAMPLER_TRACK_EVENT_H

#include "arrange_sampler_command.h"

namespace am_pattern {

constexpr std::uintptr_t sampler_track_dispatch=
    0x29cb250u;

/* Candidate stock ABI. Not invoked by this module. */
using SamplerTrackDispatch=void(*)(
    void* track,
    std::uint64_t offset,
    const step_event*
);

bool arrange_sampler_track_event(
    const IndependentEvent&,
    const InstrumentTarget&,
    const SamplerResolvedPad&,
    am_midi_choice_get,
    step_event&
);

}

#endif

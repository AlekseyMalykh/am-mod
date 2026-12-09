#ifndef AM_ARRANGE_SAMPLER_TRACK_EVENT_H
#define AM_ARRANGE_SAMPLER_TRACK_EVENT_H

#include "arrange_sampler_command.h"
#include "arrange_sampler_native.h"
#include "arrange_sampler_adapter.h"



namespace am_pattern {

constexpr std::uintptr_t sampler_track_dispatch=
    0x29cb250u;

/* Candidate stock ABI. Not invoked by this module. */
using SamplerTrackDispatch=void(*)(
    void* track,
    std::uint64_t offset,
    const step_event*
);


struct SamplerPreparedTrigger {
    SamplerResolvedTrack binding{};
    step_event event{};
};

/* Caller must hold a valid native model lifetime lease.
 * Preparation does not trigger native playback.
 */

using SamplerTriggerInvoke=bool(*)(
    void* context,
    const SamplerPreparedTrigger&,
    unsigned offset
);

/* Experimental synchronous dispatch.
 * Caller owns native model lifetime and serialization.
 * Failure may leave captured native voices.
 */

using SamplerReleaseInvoke=bool(*)(
    void* context,
    const SamplerVoiceToken&,
    unsigned offset
);

/* Requires a verified native object lifetime lease
 * spanning validation and the entire invocation.
 */
SamplerOffResult arrange_sampler_dispatch_release(
    const SamplerVoiceToken& token,
    std::uint64_t epoch,
    unsigned offset,
    unsigned frames,
    SamplerReleaseInvoke invoke,
    void* context
);

bool arrange_sampler_dispatch_trigger(
    const SamplerPreparedTrigger& trigger,
    unsigned offset,
    unsigned frames,
    SamplerTriggerInvoke invoke,
    void* context,
    am_sampler_registry_entry* captured,
    std::size_t capacity,
    std::size_t& count
);

bool arrange_sampler_prepare_trigger(
    std::uintptr_t image,
    void* engine,
    const InstrumentTarget& target,
    const IndependentEvent& event,
    std::uint64_t epoch,
    am_midi_choice_get get,
    SamplerPreparedTrigger& out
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

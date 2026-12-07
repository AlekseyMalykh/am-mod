#ifndef AM_ARRANGE_SAMPLER_COMMAND_H
#define AM_ARRANGE_SAMPLER_COMMAND_H

#include "arrange_event_plan.h"
#include "arrange_sampler_resolve.h"

extern "C" {
#include "midi_event.h"
}

namespace am_pattern {

struct SamplerNativeCommand {
    alignas(8) unsigned char bytes[44]{};
};

/*
 * Known-field command encoding.
 * Unknown native fields are not yet established.
 * Output must not be dispatched to stock Sampler
 * until the remaining ABI is verified.
 */

bool arrange_sampler_build_command(
    const IndependentEvent&,
    const InstrumentTarget&,
    const SamplerResolvedPad&,
    unsigned channel,
    am_midi_choice_get,
    SamplerNativeCommand&
);

}

#endif

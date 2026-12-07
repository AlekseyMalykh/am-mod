#include "arrange_sampler_command.h"
#include <cstring>

namespace am_pattern {

bool arrange_sampler_build_command(
    const IndependentEvent& event,
    const InstrumentTarget& target,
    const SamplerResolvedPad& pad,
    unsigned channel,
    am_midi_choice_get get,
    SamplerNativeCommand& out
){
    if(!pad.program || !pad.instrument ||
       !pad.epoch || pad.pad>=128 ||
       pad.midi_note>=128 || channel>=16 ||
       target.synth_track ||
       target.pad!=pad.pad ||
       target.source_note>=128)
        return false;

    am_midi_event source{};

    if(!am_midi_event_copy(
        &event.note.native,get,
        AM_MIDI_EVENT_NOTE_ON,&source))
        return false;

    if(source.off || source.muted ||
       source.source_note!=target.source_note)
        return false;

    SamplerNativeCommand command{};

    const auto* data=event.note.native.data;

    command.bytes[0]=
        static_cast<unsigned char>(pad.midi_note);

    const std::uint32_t native_channel=channel;

    std::memcpy(
        command.bytes+4,&native_channel,4
    );

    // Velocity, packed mask and all 16 choice bytes.
    std::memcpy(command.bytes+8,data,4);
    std::memcpy(command.bytes+12,data+4,18);

    // Independent scheduler owns probability,
    // ratchet expansion and gate timing.

    am_midi_event decoded{};

    if(!am_midi_command_copy(
        command.bytes,&source,get,&decoded))
        return false;

    if(decoded.tune!=source.tune ||
       decoded.slice!=source.slice)
        return false;

    out=command;

    return true;
}

}

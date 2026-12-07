#include "arrange_sampler_track_event.h"

namespace am_pattern {

bool arrange_sampler_track_event(
    const IndependentEvent& event,
    const InstrumentTarget& target,
    const SamplerResolvedPad& pad,
    am_midi_choice_get get,
    step_event& out
){
    if(!pad.program || !pad.instrument ||
       !pad.epoch || target.synth_track ||
       target.pad!=pad.pad ||
       pad.pad>=128 || pad.midi_note>=128)
        return false;

    am_midi_event source{};

    if(!am_midi_event_copy(
        &event.note.native,get,
        AM_MIDI_EVENT_NOTE_ON,&source))
        return false;

    if(source.off || source.muted ||
       source.source_note!=target.source_note)
        return false;

    step_event value=event.note.native;

    value.time=0;
    value.type&=~0x100u;

    // Destination MIDI mapping.
    value.data[32]=
        static_cast<unsigned char>(pad.midi_note);

    // Independent scheduler has already accepted
    // probability and expanded ratchet occurrences.
    value.data[34]=100;
    value.data[36]&=0xf8u;

    am_midi_event decoded{};

    if(!am_midi_event_copy(
        &value,get,
        AM_MIDI_EVENT_NOTE_ON,&decoded))
        return false;

    if(decoded.probability!=100 ||
       decoded.repeats!=1 ||
       decoded.source_note!=pad.midi_note ||
       decoded.tune!=source.tune ||
       decoded.slice!=source.slice)
        return false;

    out=value;

    return true;
}

}

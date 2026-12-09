#include "arrange_sampler_track_event.h"

namespace am_pattern {




SamplerOffResult arrange_sampler_dispatch_release(
    const SamplerVoiceToken& token,
    std::uint64_t epoch,
    unsigned offset,
    unsigned frames,
    SamplerReleaseInvoke invoke,
    void* context
){
    if(!invoke || !frames || offset>=frames ||
       !token.owner || !token.voice ||
       !token.generation ||
       !am_sampler_native_epoch_valid(epoch))
        return SamplerOffResult::Retry;

    am_sampler_registry_entry entry{};

    entry.voice=token.voice;
    entry.owner=token.owner;
    entry.generation=token.generation;
    entry.epoch=epoch;

    if(!am_sampler_native_token_valid(&entry))
        return SamplerOffResult::Retired;

    bool accepted=false;

    try {
        accepted=invoke(
            context,token,offset
        );
    } catch(...) {
        accepted=false;
    }

    if(!am_sampler_native_epoch_valid(epoch))
        return SamplerOffResult::Retry;

    if(!am_sampler_native_token_valid(&entry))
        return SamplerOffResult::Retired;

    return accepted
        ? SamplerOffResult::Releasing
        : SamplerOffResult::Retry;
}

bool arrange_sampler_dispatch_trigger(
    const SamplerPreparedTrigger& trigger,
    unsigned offset,
    unsigned frames,
    SamplerTriggerInvoke invoke,
    void* context,
    am_sampler_registry_entry* captured,
    std::size_t capacity,
    std::size_t& count
){
    count=0;

    if(!invoke || !captured || !capacity ||
       !frames || offset>=frames ||
       !trigger.binding.track ||
       !trigger.binding.output ||
       !trigger.binding.pad.program ||
       !trigger.binding.pad.instrument ||
       !am_sampler_native_epoch_valid(
           trigger.binding.pad.epoch
       ))
        return false;

    if(!am_sampler_native_capture_begin())
        return false;

    bool accepted=false;

    try {
        accepted=invoke(
            context,trigger,offset
        );
    } catch(...) {
        accepted=false;
    }

    const bool complete=
        am_sampler_native_capture_end(
            captured,capacity,&count
        )!=0;

    return accepted && complete;
}

bool arrange_sampler_prepare_trigger(
    std::uintptr_t image,
    void* engine,
    const InstrumentTarget& target,
    const IndependentEvent& event,
    std::uint64_t epoch,
    am_midi_choice_get get,
    SamplerPreparedTrigger& out
){
    out=SamplerPreparedTrigger{};

    SamplerPreparedTrigger prepared;

    if(!arrange_sampler_resolve_track(
        image,engine,target,epoch,
        prepared.binding
    ))
        return false;

    if(!arrange_sampler_track_event(
        event,target,prepared.binding.pad,
        get,prepared.event
    ))
        return false;

    out=prepared;

    return true;
}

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

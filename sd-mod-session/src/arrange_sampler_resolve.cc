#include "arrange_sampler_resolve.h"
#include <cstring>

namespace am_pattern {

template<class T>
static T native_field(
    const void* object,
    std::size_t offset
){
    T value;
    std::memcpy(
        &value,
        static_cast<const char*>(object)+offset,
        sizeof(value)
    );

    return value;
}


bool arrange_sampler_resolve_track(
    std::uintptr_t image,
    void* engine,
    const InstrumentTarget& target,
    std::uint64_t epoch,
    SamplerResolvedTrack& out
){
    out=SamplerResolvedTrack{};

    if(!image || !engine || !epoch ||
       target.synth_track ||
       target.program_key.empty())
        return false;

    void* things=native_field<void*>(
        engine,0x3c0
    );

    if(!things)
        return false;

    void* program=native_field<void*>(
        things,0xb8
    );

    void* track=native_field<void*>(
        things,0x140
    );

    if(!program || !track)
        return false;

    if(native_field<void*>(
        track,0xbb8
    )!=program)
        return false;

    SamplerResolvedPad pad;

    if(!arrange_sampler_resolve_pad(
        image,program,target,epoch,pad
    ))
        return false;

    SamplerResolvedTrack resolved;

    resolved.engine=engine;
    resolved.things=things;
    resolved.track=track;
    resolved.output=
        static_cast<char*>(track)+0x228;

    resolved.pad=pad;

    out=resolved;

    return true;
}

bool arrange_sampler_resolve_explicit_track(
    std::uintptr_t image, void* engine, void* track, void* program,
    const InstrumentTarget& target, std::uint64_t epoch,
    SamplerResolvedTrack& out){
    out=SamplerResolvedTrack{};
    if(!image || !engine || !track || !program || !epoch ||
       target.synth_track || target.program_key.empty()) return false;
    if(native_field<void*>(track,0xbb8)!=program) return false;
    SamplerResolvedPad pad{};
    if(!arrange_sampler_resolve_pad(image,program,target,epoch,pad)) return false;
    out.engine=engine;
    out.track=track;
    out.output=static_cast<char*>(track)+0x228;
    out.pad=pad;
    return true;
}

bool arrange_sampler_resolve_pad(
    std::uintptr_t image,
    void* program,
    const InstrumentTarget& target,
    std::uint64_t epoch,
    SamplerResolvedPad& out
){
    if(!image || !program || !epoch ||
       target.pad>=128 ||
       target.source_note>=128 ||
       target.synth_track)
        return false;

    const char* key=
        native_field<const char*>(program,0xdc8);

    if(!key)
        return false;

    const std::size_t length=strnlen(key,128);

    if(!length || length>=128)
        return false;

    // Unresolved or foreign program routes are not
    // silently redirected to the selected program.
    if(target.program_key.empty() ||
       target.program_key.size()!=length ||
       std::memcmp(
           target.program_key.data(),key,length))
        return false;

    const int note=native_field<int>(
        program,0x12a8+target.pad*4
    );

    if(note<0 || note>=128)
        return false;

    if(native_field<int>(
        program,0x14a8+unsigned(note)*4
    )!=int(target.pad))
        return false;

    using GetInstrument=void*(*)(void*,int);
    using Occupied=int(*)(void*);

    auto get=reinterpret_cast<GetInstrument>(
        image+0x286bbe0
    );

    auto occupied=reinterpret_cast<Occupied>(
        image+0x2804760
    );

    void* instrument=get(
        program,int(target.pad)
    );

    if(!instrument ||
       native_field<void*>(
           instrument,0x2310)!=program)
        return false;

    SamplerResolvedPad resolved;

    resolved.program=program;
    resolved.instrument=instrument;
    resolved.pad=target.pad;
    resolved.midi_note=unsigned(note);
    resolved.epoch=epoch;
    resolved.occupied=occupied(instrument)!=0;

    out=resolved;

    return true;
}

}

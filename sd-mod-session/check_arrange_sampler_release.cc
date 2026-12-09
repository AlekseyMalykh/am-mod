
#include "arrange_sampler_track_event.h"
#include <cassert>
#include <cstdio>

using namespace am_pattern;

static unsigned calls;
static unsigned received_offset;
static unsigned mode;
static int guarded=1;

extern "C" int voice_guard_audio_owned(void){
    return guarded;
}

extern "C" int voice_guard_strict_enabled(void){
    return 1;
}

static SamplerVoiceToken create_voice(
    uintptr_t owner,
    uintptr_t voice
){
    am_sampler_init_seen((void*)voice);
    am_sampler_register_seen(
        (void*)owner,(void*)voice
    );

    am_sampler_registry_entry entry{};

    assert(am_sampler_native_lookup(
        voice,&entry
    ));

    SamplerVoiceToken token{};

    token.owner=entry.owner;
    token.voice=entry.voice;
    token.generation=entry.generation;

    return token;
}

static bool invoke(
    void*,
    const SamplerVoiceToken& token,
    unsigned offset
){
    ++calls;
    received_offset=offset;

    if(mode==1)
        return false;

    if(mode==2){
        am_sampler_retire_seen(
            (void*)500,(void*)token.voice
        );
    }

    return true;
}

int main(){
    am_sampler_registry registry{};
    am_sampler_registry_entry entries[16];

    assert(am_sampler_registry_init(
        &registry,entries,16,7
    ));

    unsigned previous=am_sampler_render_enter(1);

    assert(am_sampler_ownership_arm());
    assert(am_sampler_native_bind_registry(
        &registry
    ));

    const auto first=create_voice(100,1000);
    const auto second=create_voice(100,2000);

    auto release=[&](
        const SamplerVoiceToken& token,
        unsigned offset,
        uint64_t epoch=7
    ){
        return arrange_sampler_dispatch_release(
            token,epoch,offset,128,
            invoke,nullptr
        );
    };

    assert(release(first,128)==
        SamplerOffResult::Retry);

    assert(release(first,0,6)==
        SamplerOffResult::Retry);

    guarded=0;

    assert(release(first,0)==
        SamplerOffResult::Retry);

    guarded=1;

    assert(calls==0);

    puts("PASS Invalid Release rejected");

    assert(release(first,63)==
        SamplerOffResult::Releasing);

    assert(calls==1);
    assert(received_offset==63);
    assert(registry.count==2);

    puts("PASS Release tail remains registered");

    mode=1;

    assert(release(second,31)==
        SamplerOffResult::Retry);

    assert(registry.count==2);

    puts("PASS Retry preserves Voice ownership");

    mode=2;

    assert(release(second,17)==
        SamplerOffResult::Retired);

    assert(registry.count==1);

    puts("PASS Synchronous retirement");

    unsigned before=calls;

    assert(release(second,20)==
        SamplerOffResult::Retired);

    assert(calls==before);

    puts("PASS Repeated stale Release ignored");

    auto replacement=create_voice(100,1000);

    assert(replacement.generation>
           first.generation);

    before=calls;

    assert(release(first,0)==
        SamplerOffResult::Retired);

    assert(calls==before);

    puts("PASS Reused address protected");

    assert(release(replacement,127)==
        SamplerOffResult::Retired);

    assert(registry.count==0);

    assert(am_sampler_native_unbind_registry());

    am_sampler_ownership_disarm();
    am_sampler_render_leave(previous);

    puts("PASS Individual Native Release Dispatch");

    return 0;
}

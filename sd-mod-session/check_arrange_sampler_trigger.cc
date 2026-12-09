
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

static bool invoke(
    void*,
    const SamplerPreparedTrigger&,
    unsigned offset
){
    ++calls;
    received_offset=offset;

    if(mode==3)
        return true;

    uintptr_t voice=1000+calls*16;

    am_sampler_init_seen((void*)voice);
    am_sampler_register_seen(
        (void*)100,(void*)voice
    );

    if(mode==1)
        return false;

    if(mode==2)
        throw 1;

    ++voice;

    am_sampler_init_seen((void*)voice);
    am_sampler_register_seen(
        (void*)100,(void*)voice
    );

    return true;
}

int main(){
    am_sampler_registry registry{};
    am_sampler_registry_entry entries[32];
    am_sampler_registry_entry captured[32];

    assert(am_sampler_registry_init(
        &registry,entries,32,7
    ));

    auto previous=am_sampler_render_enter(1);

    assert(am_sampler_ownership_arm());
    assert(am_sampler_native_bind_registry(&registry));

    SamplerPreparedTrigger trigger{};

    trigger.binding.track=(void*)100;
    trigger.binding.output=(void*)200;
    trigger.binding.pad.program=(void*)300;
    trigger.binding.pad.instrument=(void*)400;
    trigger.binding.pad.epoch=7;

    std::size_t count=0;

    auto dispatch=[&](unsigned offset){
        return arrange_sampler_dispatch_trigger(
            trigger,offset,128,
            invoke,nullptr,captured,32,count
        );
    };

    assert(!dispatch(128));
    assert(calls==0);

    guarded=0;
    assert(!dispatch(0));
    assert(calls==0);
    guarded=1;


    trigger.binding.pad.epoch=6;

    assert(!dispatch(32));
    assert(calls==0);
    assert(count==0);

    trigger.binding.pad.epoch=7;

    puts("PASS Stale project trigger rejected");

    puts("PASS Invalid dispatch rejected");

    assert(dispatch(63));
    assert(received_offset==63);
    assert(count==2);

    puts("PASS Trigger offset and multi-voice capture");

    mode=1;

    assert(!dispatch(17));
    assert(count==1);

    puts("PASS Partial failure retains captured voice");

    mode=2;

    assert(!dispatch(31));
    assert(count==1);

    puts("PASS Exception retains captured voice");

    mode=3;

    assert(dispatch(127));
    assert(count==0);

    puts("PASS Capture scope recovered after exception");

    while(registry.count){
        auto voice=registry.entries[0].voice;
        am_sampler_retire_seen(
            (void*)500,(void*)voice
        );
    }

    assert(am_sampler_native_unbind_registry());

    am_sampler_ownership_disarm();
    am_sampler_render_leave(previous);

    puts("PASS Native Trigger Dispatch");

    return 0;
}

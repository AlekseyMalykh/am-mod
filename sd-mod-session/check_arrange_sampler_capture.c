
#include "arrange_sampler_native.h"
#include <assert.h>
#include <stdio.h>

static int guarded=1;
static int strict=1;

int voice_guard_audio_owned(void){
    return guarded;
}

int voice_guard_strict_enabled(void){
    return strict;
}

static void create_voice(uintptr_t owner,uintptr_t voice){
    am_sampler_init_seen((void*)voice);
    am_sampler_register_seen((void*)owner,(void*)voice);
}

int main(void){
    am_sampler_registry registry={0};
    am_sampler_registry_entry entries[16];
    am_sampler_registry_entry captured[16];
    size_t count=0;

    assert(am_sampler_registry_init(
        &registry,entries,16,7
    ));

    assert(!am_sampler_native_capture_begin());

    unsigned previous=am_sampler_render_enter(1);

    assert(am_sampler_ownership_arm());
    assert(am_sampler_native_bind_registry(&registry));

    strict=0;
    assert(!am_sampler_native_capture_begin());
    strict=1;

    guarded=0;
    assert(!am_sampler_native_capture_begin());
    guarded=1;

    puts("PASS Capture requires strict guarded ownership");

    create_voice(100,1000);

    assert(am_sampler_native_capture_begin());
    assert(!am_sampler_native_capture_begin());
    assert(!am_sampler_native_unbind_registry());

    create_voice(100,2000);
    create_voice(100,3000);

    assert(am_sampler_native_capture_end(
        captured,16,&count
    ));

    assert(count==2);

    for(size_t i=0;i<count;++i){
        assert(captured[i].voice!=1000);
        assert(captured[i].owner==100);
        assert(captured[i].epoch==7);
    }

    assert(captured[0].voice!=captured[1].voice);

    puts("PASS Multi-Voice Capture excludes existing voices");

    assert(am_sampler_native_capture_begin());

    assert(am_sampler_native_capture_end(
        captured,16,&count
    ));

    assert(count==0);

    puts("PASS Zero-Voice Capture");

    am_sampler_registry_entry old;
    assert(am_sampler_native_lookup(2000,&old));

    assert(am_sampler_native_capture_begin());

    create_voice(100,2000);

    assert(am_sampler_native_capture_end(
        captured,16,&count
    ));

    assert(count==1);
    assert(captured[0].voice==2000);
    assert(captured[0].generation>old.generation);

    puts("PASS Reused address receives new generation");

    assert(am_sampler_native_capture_begin());

    create_voice(100,4000);
    am_sampler_retire_seen((void*)500,(void*)4000);

    assert(am_sampler_native_capture_end(
        captured,16,&count
    ));

    assert(count==0);

    puts("PASS Retired voice excluded from Capture");

    assert(am_sampler_native_capture_begin());

    create_voice(100,5000);
    create_voice(100,6000);

    assert(!am_sampler_native_capture_end(
        captured,1,&count
    ));

    assert(count==1);
    assert(registry.count==5);

    puts("PASS Capture overflow reported");

    assert(am_sampler_native_capture_begin());

    am_sampler_init_seen((void*)7000);

    assert(!am_sampler_native_capture_end(
        captured,16,&count
    ));

    assert(count==0);

    puts("PASS Incomplete registration rejected");

    unsigned live=am_sampler_render_enter(2);

    assert(!am_sampler_native_capture_begin());

    am_sampler_render_leave(live);

    puts("PASS Offline Capture rejected");

    while(registry.count){
        uintptr_t voice=registry.entries[0].voice;
        am_sampler_retire_seen((void*)500,(void*)voice);
    }

    assert(am_sampler_native_unbind_registry());

    am_sampler_ownership_disarm();
    am_sampler_render_leave(previous);

    assert(!am_sampler_ownership_valid());

    puts("PASS Native Voice Capture Lifecycle");

    return 0;
}

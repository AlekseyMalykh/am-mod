#include "arrange_sampler_native.h"
#include <assert.h>
#include <stdio.h>

static _Thread_local int guarded;

int voice_guard_audio_owned(void){
    return guarded;
}

int main(void){
    am_sampler_registry registry={0};
    am_sampler_registry_entry entries[8];
    am_sampler_registry_entry old,current;

    assert(am_sampler_registry_init(
        &registry,entries,8,1
    ));

    assert(!am_sampler_native_bind_registry(
        &registry
    ));

    guarded=1;

    unsigned previous=
        am_sampler_render_enter(1);

    assert(am_sampler_ownership_arm());

    assert(am_sampler_native_bind_registry(
        &registry
    ));

    assert(!am_sampler_native_bind_registry(
        &registry
    ));

    puts("PASS explicit registry activation");

    // Retirement of a pre-existing native voice.
    am_sampler_retire_seen(
        (void*)100,(void*)999
    );

    assert(registry.count==0);
    assert(am_sampler_ownership_valid());

    // Native voice initialization.
    am_sampler_init_seen((void*)1000);

    assert(registry.count==1);

    assert(!am_sampler_native_lookup(
        1000,&old
    ));

    // Native voice registration.
    am_sampler_register_seen(
        (void*)100,(void*)1000
    );

    assert(am_sampler_native_lookup(
        1000,&old
    ));

    assert(old.owner==100);
    assert(old.epoch==1);

    puts("PASS Init/Register produces complete token");

    // A second independent voice.
    am_sampler_init_seen((void*)2000);

    am_sampler_register_seen(
        (void*)100,(void*)2000
    );

    assert(registry.count==2);

    // Cannot detach a populated registry.
    assert(!am_sampler_native_unbind_registry());

    am_sampler_ownership_disarm();

    assert(am_sampler_ownership_valid());

    puts("PASS ownership retained while registry bound");

    // Reuse a native voice address.
    am_sampler_init_seen((void*)1000);

    am_sampler_register_seen(
        (void*)100,(void*)1000
    );

    assert(am_sampler_native_lookup(
        1000,&current
    ));

    assert(current.generation>old.generation);

    assert(!am_sampler_registry_retire_exact(
        &registry,&old
    ));

    assert(registry.count==2);

    puts("PASS native address reuse invalidates old token");

    // Native retirement.
    am_sampler_retire_seen(
        (void*)300,(void*)1000
    );

    assert(registry.count==1);

    assert(!am_sampler_native_lookup(
        1000,&current
    ));

    assert(am_sampler_native_lookup(
        2000,&current
    ));

    am_sampler_retire_seen(
        (void*)300,(void*)2000
    );

    assert(registry.count==0);

    puts("PASS Native Retire preserves other voices");

    assert(am_sampler_native_unbind_registry());

    am_sampler_ownership_disarm();

    assert(!am_sampler_ownership_valid());

    // Hooks remain observational after unbinding.
    am_sampler_init_seen((void*)3000);

    am_sampler_register_seen(
        (void*)100,(void*)3000
    );

    assert(registry.count==0);

    assert(am_sampler_ownership_violations()==0);

    am_sampler_render_leave(previous);

    guarded=0;

    puts("PASS clean detach and observational mode");
    puts("PASS Native Registry Integration");

    return 0;
}

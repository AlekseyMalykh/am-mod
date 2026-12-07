#include "arrange_sampler_native.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>

static _Thread_local int guarded;

int voice_guard_audio_owned(void){
    return guarded;
}

static void* foreign_operation(void* unused){
    (void)unused;

    assert(!am_sampler_ownership_valid());
    assert(!am_sampler_ownership_arm());

    am_sampler_retire_seen(
        (void*)100,(void*)200
    );

    return NULL;
}

int main(void){
    assert(!am_sampler_ownership_arm());

    unsigned previous=am_sampler_render_enter(2);

    guarded=1;

    assert(!am_sampler_ownership_arm());

    am_sampler_render_leave(previous);

    puts("PASS offline ownership rejected");

    previous=am_sampler_render_enter(1);

    guarded=0;
    assert(!am_sampler_ownership_arm());

    guarded=1;
    assert(am_sampler_ownership_arm());
    assert(am_sampler_ownership_valid());
    assert(!am_sampler_ownership_arm());

    am_sampler_init_seen((void*)200);
    am_sampler_register_seen(
        (void*)100,(void*)200
    );

    assert(am_sampler_ownership_valid());
    assert(am_sampler_ownership_violations()==0);

    puts("PASS protected live ownership");

    pthread_t thread;

    assert(!pthread_create(
        &thread,NULL,foreign_operation,NULL
    ));

    assert(!pthread_join(thread,NULL));

    assert(am_sampler_ownership_violations()==1);
    assert(!am_sampler_ownership_valid());

    puts("PASS foreign lifecycle violation detected");

    am_sampler_ownership_disarm();

    assert(!am_sampler_ownership_arm());
    assert(!am_sampler_ownership_valid());

    am_sampler_render_leave(previous);
    guarded=0;

    puts("PASS fault prevents ownership restart");
    puts("PASS Native Ownership Fence");

    return 0;
}

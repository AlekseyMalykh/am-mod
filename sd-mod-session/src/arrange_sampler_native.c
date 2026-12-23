#include "arrange_sampler_native.h"
#include <stdatomic.h>

void* am_sampler_init_original;
void* am_sampler_register_original;
void* am_sampler_retire_original;

static _Atomic uint64_t initialized;
static _Atomic uint64_t registered;
static _Atomic uint64_t retired;
static _Atomic uint64_t invalid;

static _Atomic uint64_t thread_sequence;
static _Atomic uint64_t first_thread;
static _Atomic uint64_t foreign_init;
static _Atomic uint64_t foreign_register;
static _Atomic uint64_t foreign_retire;

static _Thread_local uint64_t thread_id;
static _Thread_local unsigned render_context;

static _Atomic uint64_t live_blocks;
static _Atomic uint64_t live_thread;
static _Atomic uint64_t live_thread_changes;
static _Atomic uint64_t context_counts[3][3];

static uint64_t current_thread(void){
    if(!thread_id)
        thread_id=atomic_fetch_add_explicit(
            &thread_sequence,1,memory_order_relaxed
        )+1;

    return thread_id;
}

unsigned am_sampler_render_enter(unsigned context){
    unsigned previous=render_context;

    render_context=context<=2?context:0;

    if(render_context==1 && previous!=1){
        uint64_t id=current_thread();

        uint64_t old=atomic_exchange_explicit(
            &live_thread,id,memory_order_relaxed
        );

        if(old && old!=id)
            atomic_fetch_add_explicit(
                &live_thread_changes,1,
                memory_order_relaxed
            );

        atomic_fetch_add_explicit(
            &live_blocks,1,memory_order_relaxed
        );
    }

    return previous;
}

void am_sampler_render_leave(unsigned previous){
    render_context=previous;
}

static void observe_context(unsigned operation){
    atomic_fetch_add_explicit(
        &context_counts[render_context][operation],
        1,memory_order_relaxed
    );
}

static void observe_thread(_Atomic uint64_t* foreign){
    if(!thread_id){
        thread_id=atomic_fetch_add_explicit(
            &thread_sequence,1,memory_order_relaxed
        )+1;
    }

    uint64_t expected=0;

    atomic_compare_exchange_strong_explicit(
        &first_thread,&expected,thread_id,
        memory_order_relaxed,
        memory_order_relaxed
    );

    uint64_t owner=atomic_load_explicit(
        &first_thread,memory_order_relaxed
    );

    if(owner!=thread_id)
        atomic_fetch_add_explicit(
            foreign,1,memory_order_relaxed
        );
}

static _Thread_local am_sampler_registry*
    native_registry;

static _Atomic uint64_t ownership_owner;
static _Atomic uint64_t ownership_violations;
static _Atomic unsigned ownership_fault;

static _Thread_local unsigned capture_active;
static _Thread_local uint64_t capture_generation;
static _Thread_local uint64_t capture_epoch;
static _Thread_local am_sampler_registry* capture_registry;


extern int voice_guard_audio_owned(void)
    __attribute__((weak));


extern int voice_guard_strict_enabled(void)
    __attribute__((weak));

int am_sampler_native_dispatch_permitted(void){
    return voice_guard_strict_enabled &&
           voice_guard_strict_enabled() &&
           am_sampler_ownership_valid();
}

static int protected_live_context(void){
    return render_context==1 &&
           voice_guard_audio_owned &&
           voice_guard_audio_owned();
}

int am_sampler_ownership_arm(void){
    if(!protected_live_context() ||
       atomic_load_explicit(
           &ownership_fault,memory_order_acquire))
        return 0;

    uint64_t expected=0;
    uint64_t id=current_thread();

    if(!atomic_compare_exchange_strong(
        &ownership_owner,&expected,id))
        return 0;

    if(atomic_load_explicit(
        &ownership_fault,memory_order_acquire)){
        atomic_store_explicit(
            &ownership_owner,0,
            memory_order_release
        );
        return 0;
    }

    return 1;
}

void am_sampler_ownership_disarm(void){
    if(native_registry)
        return;

    if(atomic_load(&ownership_owner)!=current_thread())
        return;

    atomic_store(&ownership_owner,0);
}

int am_sampler_ownership_valid(void){
    uint64_t owner=atomic_load(&ownership_owner);

    return owner &&
           owner==current_thread() &&
           protected_live_context() &&
           !atomic_load(&ownership_fault);
}

uint64_t am_sampler_ownership_violations(void){
    return atomic_load(&ownership_violations);
}



int am_sampler_native_bind_registry(
    am_sampler_registry* registry
){
    if(!am_sampler_ownership_valid() ||
       !registry || !registry->entries ||
       !registry->capacity || !registry->epoch ||
       registry->count || native_registry)
        return 0;

    native_registry=registry;
    return 1;
}

int am_sampler_native_unbind_registry(void){
    if(capture_active)
        return 0;

    if(!native_registry)
        return 1;

    if(!protected_live_context() ||
       atomic_load(&ownership_owner)!=current_thread())
        return 0;

    if(native_registry->count)
        return 0;

    native_registry=NULL;
    return 1;
}


/* Emergency detach after ownership failure.
 *
 * Does not dereference native voices.
 * Does not release native voices.
 * Does not restore dispatch permission.
 * Caller-owned registry storage remains unchanged.
 */
int am_sampler_native_abandon_registry(void){
    if(!protected_live_context())
        return 0;

    if(atomic_load_explicit(
        &ownership_owner,memory_order_acquire
    )!=current_thread())
        return 0;

    if(!atomic_load_explicit(
        &ownership_fault,memory_order_acquire
    ))
        return 0;

    capture_active=0;
    capture_registry=NULL;
    native_registry=NULL;

    atomic_store_explicit(
        &ownership_owner,0,
        memory_order_release
    );

    return 1;
}

int am_sampler_native_lookup(
    uintptr_t voice,
    am_sampler_registry_entry* out
){
    if(!native_registry ||
       !am_sampler_ownership_valid())
        return 0;

    return am_sampler_registry_lookup(
        native_registry,voice,out
    );
}



int am_sampler_native_epoch_valid(uint64_t epoch){
    return epoch &&
           am_sampler_native_dispatch_permitted() &&
           native_registry &&
           native_registry->epoch==epoch;
}


/* Validate the exact token without dereferencing Voice.
 * This is not a native object lifetime lease.
 */
int am_sampler_native_token_valid(
    const am_sampler_registry_entry* token
){
    if(!token ||
       !am_sampler_native_epoch_valid(token->epoch))
        return 0;

    return am_sampler_registry_valid(
        native_registry,
        token->voice,
        token->owner,
        token->generation,
        token->epoch
    );
}

int am_sampler_native_generation(uint64_t epoch, uint64_t* out){
    if(!out || capture_active || !am_sampler_native_epoch_valid(epoch))
        return 0;
    *out=native_registry->generation;
    return 1;
}

int am_sampler_native_window_next(uint64_t epoch, uint64_t after,
    uint64_t through, am_sampler_registry_entry* out){
    if(!out || capture_active || after>through ||
       !am_sampler_native_epoch_valid(epoch) ||
       through>native_registry->generation)
        return -1;
    int found=0;
    for(size_t i=0;i<native_registry->count;++i){
        const am_sampler_registry_entry e=native_registry->entries[i];
        if(e.generation<=after || e.generation>through) continue;
        if(!e.owner || !e.voice || e.epoch!=epoch) return -1;
        if(!found || e.generation<out->generation){
            *out=e;
            found=1;
        }
    }
    return found;
}

int am_sampler_native_capture_begin(void){
    if(capture_active ||
       !native_registry ||
       !am_sampler_native_dispatch_permitted())
        return 0;

    capture_registry=native_registry;
    capture_generation=native_registry->generation;
    capture_epoch=native_registry->epoch;
    capture_active=1;

    return 1;
}

int am_sampler_native_capture_end(
    am_sampler_registry_entry* out,
    size_t capacity,
    size_t* count
){
    if(!capture_active)
        return 0;

    capture_active=0;

    am_sampler_registry* registry=capture_registry;
    capture_registry=NULL;

    if(!count)
        return 0;

    *count=0;

    if(!out || !capacity ||
       !am_sampler_native_dispatch_permitted() ||
       !native_registry ||
       native_registry!=registry ||
       registry->epoch!=capture_epoch)
        return 0;

    int complete=1;

    for(size_t i=0;i<registry->count;++i){
        const am_sampler_registry_entry e=
            registry->entries[i];

        if(e.generation<=capture_generation)
            continue;

        if(!e.owner || !e.voice ||
           e.epoch!=capture_epoch){
            complete=0;
            continue;
        }

        if(*count>=capacity){
            complete=0;
            continue;
        }

        out[(*count)++]=e;
    }

    return complete;
}

static void registry_fault(void){
    atomic_store_explicit(
        &ownership_fault,1,memory_order_release
    );
}

static void registry_init_seen(void* voice){
    if(!native_registry ||
       !am_sampler_ownership_valid())
        return;

    if(!am_sampler_registry_begin(
        native_registry,(uintptr_t)voice))
        registry_fault();
}

static void registry_register_seen(
    void* owner,void* voice
){
    if(!native_registry ||
       !am_sampler_ownership_valid())
        return;

    if(!am_sampler_registry_bind(
        native_registry,
        (uintptr_t)voice,
        (uintptr_t)owner))
        registry_fault();
}

static void registry_retire_seen(void* voice){
    if(!native_registry ||
       !am_sampler_ownership_valid())
        return;

    /* Unknown voices may predate registry binding. */
    am_sampler_registry_retire(
        native_registry,(uintptr_t)voice
    );
}

static void observe_ownership(void){
    uint64_t owner=atomic_load_explicit(
        &ownership_owner,memory_order_acquire
    );

    if(!owner)
        return;

    if(owner==current_thread() &&
       protected_live_context())
        return;

    atomic_store_explicit(
        &ownership_fault,1,memory_order_release
    );

    atomic_fetch_add_explicit(
        &ownership_violations,1,
        memory_order_relaxed
    );
}

extern void am_arrange_pad_initialized(void*) __attribute__((weak));
extern void am_arrange_pad_registered(void*,void*) __attribute__((weak));
extern void am_arrange_pad_retired(void*) __attribute__((weak));
void am_sampler_init_seen(void* voice){
    if(am_arrange_pad_initialized)am_arrange_pad_initialized(voice);
    observe_ownership();
    registry_init_seen(voice);
    observe_thread(&foreign_init);
    observe_context(0);
    atomic_fetch_add_explicit(
        voice ? &initialized : &invalid,
        1,memory_order_relaxed
    );
}

void am_sampler_register_seen(void* owner,void* voice){
    if(am_arrange_pad_registered)am_arrange_pad_registered(owner,voice);
    observe_ownership();
    registry_register_seen(owner,voice);
    observe_thread(&foreign_register);
    observe_context(1);
    atomic_fetch_add_explicit(
        owner && voice ? &registered : &invalid,
        1,memory_order_relaxed
    );
}

void am_sampler_retire_seen(void* pool,void* voice){
    if(am_arrange_pad_retired)am_arrange_pad_retired(voice);
    observe_ownership();
    registry_retire_seen(voice);
    observe_thread(&foreign_retire);
    observe_context(2);
    atomic_fetch_add_explicit(
        pool && voice ? &retired : &invalid,
        1,memory_order_relaxed
    );
}

void am_sampler_native_read(am_sampler_native_stats* out){
    if(!out) return;

    out->initialized=atomic_load_explicit(
        &initialized,memory_order_relaxed
    );

    out->registered=atomic_load_explicit(
        &registered,memory_order_relaxed
    );

    out->retired=atomic_load_explicit(
        &retired,memory_order_relaxed
    );

    out->invalid=atomic_load_explicit(
        &invalid,memory_order_relaxed
    );

    out->first_thread=atomic_load_explicit(
        &first_thread,memory_order_relaxed
    );

    out->threads_seen=atomic_load_explicit(
        &thread_sequence,memory_order_relaxed
    );

    out->foreign_init=atomic_load_explicit(
        &foreign_init,memory_order_relaxed
    );

    out->foreign_register=atomic_load_explicit(
        &foreign_register,memory_order_relaxed
    );

    out->foreign_retire=atomic_load_explicit(
        &foreign_retire,memory_order_relaxed
    );

    out->live_blocks=atomic_load_explicit(
        &live_blocks,memory_order_relaxed
    );

    out->live_thread=atomic_load_explicit(
        &live_thread,memory_order_relaxed
    );

    out->live_thread_changes=atomic_load_explicit(
        &live_thread_changes,memory_order_relaxed
    );

    out->other_init=atomic_load_explicit(
        &context_counts[0][0],
        memory_order_relaxed
    );

    out->other_register=atomic_load_explicit(
        &context_counts[0][1],
        memory_order_relaxed
    );

    out->other_retire=atomic_load_explicit(
        &context_counts[0][2],
        memory_order_relaxed
    );

    out->live_init=atomic_load_explicit(
        &context_counts[1][0],
        memory_order_relaxed
    );

    out->live_register=atomic_load_explicit(
        &context_counts[1][1],
        memory_order_relaxed
    );

    out->live_retire=atomic_load_explicit(
        &context_counts[1][2],
        memory_order_relaxed
    );

    out->offline_init=atomic_load_explicit(
        &context_counts[2][0],
        memory_order_relaxed
    );

    out->offline_register=atomic_load_explicit(
        &context_counts[2][1],
        memory_order_relaxed
    );

    out->offline_retire=atomic_load_explicit(
        &context_counts[2][2],
        memory_order_relaxed
    );

}

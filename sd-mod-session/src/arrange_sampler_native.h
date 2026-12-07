#ifndef AM_ARRANGE_SAMPLER_NATIVE_H
#define AM_ARRANGE_SAMPLER_NATIVE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern void* am_sampler_init_original;
extern void* am_sampler_register_original;
extern void* am_sampler_retire_original;

void am_sampler_init_stub(void);
void am_sampler_register_stub(void);
void am_sampler_retire_stub(void);

/* Live-owner observation fence.
 * Not a lock and not a native object lifetime guarantee.
 */
#include "arrange_sampler_registry.h"

/* Caller-owned storage must remain alive until unbind.
 * Registry mutation is restricted to the armed owner.
 */
int am_sampler_native_bind_registry(
    am_sampler_registry*
);

int am_sampler_native_unbind_registry(void);

int am_sampler_native_lookup(
    uintptr_t voice,
    am_sampler_registry_entry*
);

int am_sampler_ownership_arm(void);
void am_sampler_ownership_disarm(void);
int am_sampler_ownership_valid(void);
uint64_t am_sampler_ownership_violations(void);

void am_sampler_init_seen(void* voice);
void am_sampler_register_seen(void* owner,void* voice);
void am_sampler_retire_seen(void* pool,void* voice);

typedef struct {
    uint64_t initialized;
    uint64_t registered;
    uint64_t retired;
    uint64_t invalid;
    uint64_t first_thread;
    uint64_t threads_seen;
    uint64_t foreign_init;
    uint64_t foreign_register;
    uint64_t foreign_retire;
    uint64_t live_blocks;
    uint64_t live_init;
    uint64_t live_register;
    uint64_t live_retire;
    uint64_t offline_init;
    uint64_t offline_register;
    uint64_t offline_retire;
    uint64_t other_init;
    uint64_t other_register;
    uint64_t other_retire;
    uint64_t live_thread;
    uint64_t live_thread_changes;
} am_sampler_native_stats;

void am_sampler_native_read(am_sampler_native_stats*);
unsigned am_sampler_render_enter(unsigned context);
void am_sampler_render_leave(unsigned previous);

#ifdef __cplusplus
}
#endif

#endif

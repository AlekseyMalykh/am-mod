#ifndef AM_ARRANGE_SAMPLER_REGISTRY_H
#define AM_ARRANGE_SAMPLER_REGISTRY_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uintptr_t voice;
    uintptr_t owner;
    uint64_t generation;
    uint64_t epoch;
} am_sampler_registry_entry;

typedef struct {
    am_sampler_registry_entry* entries;
    size_t capacity;
    size_t count;
    uint64_t generation;
    uint64_t epoch;
} am_sampler_registry;

int am_sampler_registry_init(
    am_sampler_registry*,
    am_sampler_registry_entry*,
    size_t,
    uint64_t
);

uint64_t am_sampler_registry_begin(
    am_sampler_registry*,
    uintptr_t
);

int am_sampler_registry_bind(
    am_sampler_registry*,
    uintptr_t,
    uintptr_t
);

int am_sampler_registry_retire(
    am_sampler_registry*,
    uintptr_t
);

/* All operations require the same serialized owner.
 * Lookup returns a value copy, not a borrowed storage pointer.
 * A valid token alone does not pin the native object.
 */
int am_sampler_registry_lookup(
    const am_sampler_registry*,
    uintptr_t,
    am_sampler_registry_entry*
);

int am_sampler_registry_retire_exact(
    am_sampler_registry*,
    const am_sampler_registry_entry*
);

int am_sampler_registry_valid(
    const am_sampler_registry*,
    uintptr_t,
    uintptr_t,
    uint64_t,
    uint64_t
);

#ifdef __cplusplus
}
#endif

#endif

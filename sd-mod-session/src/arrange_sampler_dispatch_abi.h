#ifndef AM_ARRANGE_SAMPLER_DISPATCH_ABI_H
#define AM_ARRANGE_SAMPLER_DISPATCH_ABI_H

#include <stdint.h>

#define AM_SAMPLER_INSTRUMENT_DISPATCH 0x286d230u
#define AM_SAMPLER_VOICE_DISPATCH      0x286d0a0u
#define AM_SAMPLER_VOICE_CREATE        0x2227090u
#define AM_SAMPLER_VOICE_ALLOCATE      0x222a3a0u
#define AM_SAMPLER_VOICE_RELEASE       0x221abc0u
#define AM_SAMPLER_VOICE_FADE          0x221af60u
#define AM_SAMPLER_ACCEPTED_COMMAND    0x1e1e2b0u

#define AM_SAMPLER_COMMAND_BYTES 44u

#define AM_SAMPLER_RELEASE_WORDS { \
    0xd503233fu, \
    0xa9bc7bfdu, \
    0x910003fdu, \
    0xa90153f3u \
}

#define AM_SAMPLER_FADE_WORDS { \
    0xd503245fu, \
    0xb9490803u, \
    0x6b01007fu, \
    0x540001e3u \
}

/*
 * Candidate signatures derived from stock ARM64 code.
 * Object lifetime and execution context must be established
 * separately before invoking these functions.
 */

typedef void (*am_sampler_voice_release_fn)(
    void* voice,
    uint32_t offset
);

typedef void (*am_sampler_voice_fade_fn)(
    void* voice,
    uint32_t offset,
    uint32_t flags,
    float fade
);

#endif

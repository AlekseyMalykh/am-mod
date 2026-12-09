#ifndef VOICE_GUARD_H
#define VOICE_GUARD_H
#include <stdint.h>
/* Serialise native release-all-voices with the live audio render. */
int voice_guard_install(uintptr_t base);
void voice_guard_lock(void);
void voice_guard_unlock(void);
void voice_guard_stats(unsigned out[3]);

/* True only inside the guarded live render on this thread. */
int voice_guard_audio_owned(void);

/* Strict serialization must be installed before
 * experimental native dispatch can be enabled.
 */
int voice_guard_strict_enabled(void);


/* Changes when Release All bypasses render serialization. */
uint64_t voice_guard_lifetime_generation(void);

/* Number of active unguarded Release All operations.
 * Zero does not constitute a native lifetime lease.
 */
unsigned voice_guard_lifetime_unsafe_active(void);


#endif

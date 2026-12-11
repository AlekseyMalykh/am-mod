#ifndef AM_ARRANGE_MUSIC_OWNER_H
#define AM_ARRANGE_MUSIC_OWNER_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Pinned live music phase, after native command drain and before voice render.
 * Fresh pointers are valid only synchronously inside this callback. This is
 * not permission to retain a Track/Program or to use it from another thread.
 * Model mutation coverage must be established separately before dispatch. */
struct am_arrange_music_block {
 void *engine,*clock,*owner;
 uint64_t frame;
 unsigned frames,rate;
};
int am_arrange_music_owner_supported(uintptr_t image);
void am_arrange_music_owner_bind(uintptr_t image);
void am_arrange_music_owner_clock(void*clock,void*owner,unsigned frames);
void am_arrange_music_owner_stats(unsigned out[4]);
/* Compare the live render thread with the preceding music phase. Observation
 * only; matching threads does not establish model writer coverage. */
void am_arrange_music_owner_render(void);
void am_arrange_music_owner_threads(unsigned out[3]);
/* Optional synchronous observers. No allocations or blocking. */
void am_arrange_music_owner_before(const struct am_arrange_music_block*) __attribute__((weak));
void am_arrange_music_owner_after(const struct am_arrange_music_block*) __attribute__((weak));
#ifdef __cplusplus
}
#endif
#endif

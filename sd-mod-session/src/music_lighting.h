#ifndef MPC_MUSIC_LIGHTING_H
#define MPC_MUSIC_LIGHTING_H
#include <stdint.h>
void music_lighting_init(uintptr_t base);
void music_lighting_created(void *layer);
void music_lighting_destroyed(void *layer);
void music_lighting_tick(void);
/* Ask the native layer for a full RefreshAll on the next tick, e.g. after a
 * mod workflow released the pads or a native transition settled. */
void music_lighting_request_refresh(void);
/* UI owner: live native state, independent of lighting refresh callbacks. */
int music_lighting_levels_state(unsigned *enabled,unsigned *mode,unsigned *origin);
/* UI owner only: Sample-matching Tune palette or only existing Chop slices.
 * Returns native mode1/8; zero when no performance layout owns the pads. */
unsigned music_lighting_sample_palette(unsigned source,unsigned bank,unsigned slices,uint64_t lights[16]);
/* UI owner: publish the same source pad used by the native Sample keyboard. */
int music_lighting_source_select(unsigned source);
int music_lighting_chop_toggle(void);
int music_lighting_levels_tune_toggle(void); /* UI owner: native properties, independent of active screen. */
#endif

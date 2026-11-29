#ifndef MPC_MOD_FX_ADDON_H
#define MPC_MOD_FX_ADDON_H
/* Optional external Mixer effects (am_fx_addon.h). Without add-on folders every function
 * reports "none" and Am MOD behaves as before. Ids AM_FX_ADDON_ID_FIRST..LAST are reserved
 * for add-ons; a stage with such an id is a normal FX_STAGE_NATIVE stage in the project. */
#include <stddef.h>
#include <stdint.h>
#include "fx_catalog.h"
#ifdef __cplusplus
extern "C" {
#endif
struct resample_painter;
struct mixer_fx_monitor;

/* Weak: test builds without fx_addon.c still link; callers use FX_ADDON_ID(id). */
#define FX_ADDON_WEAK __attribute__((weak))
#define FX_ADDON_ID(id) (fx_addon_is && fx_addon_is(id))
int fx_addon_is(uint32_t id) FX_ADDON_WEAK;         /* id range only; any thread */
/* Control/UI thread. Loads <dir>/<name>/addon.so once (dir: $AM_MOD_ADDON_DIR, else the
 * launcher's RAM copy /run/mpc-trial-app/addons). Safe to call repeatedly. */
void fx_addon_load(void) FX_ADDON_WEAK;
unsigned fx_addon_count(void) FX_ADDON_WEAK;        /* loaded effects, Add Effect order */
const struct fx_catalog_entry *fx_addon_entry_at(unsigned) FX_ADDON_WEAK;
/* Loaded entry, or a "Missing add-on" placeholder that keeps the project's settings. */
const struct fx_catalog_entry *fx_addon_find(uint32_t id) FX_ADDON_WEAK;
int fx_addon_loaded(uint32_t id) FX_ADDON_WEAK;
/* Knob pages of an add-on entry: 1 and fills out when the add-on gave a layout. */
int fx_addon_layout(const struct fx_catalog_entry *, unsigned *pages, const char *const **page_names,
                    const signed char **cells) FX_ADDON_WEAK;
/* fx_own-compatible instance: the object starts with its uint32_t id like struct fx_own. */
void *fx_addon_create(uint32_t id, double rate, const float *normalized) FX_ADDON_WEAK;
void fx_addon_update(void *, const float *normalized) FX_ADDON_WEAK;
void fx_addon_destroy(void *) FX_ADDON_WEAK;
float fx_addon_process(void *, float *samples, size_t frames) FX_ADDON_WEAK; /* audio thread */
int fx_addon_value_text(uint32_t id, unsigned index, float normalized, char *out, size_t size) FX_ADDON_WEAK;
void fx_addon_set_page(unsigned page) __attribute__((weak));
int fx_addon_paint(const struct resample_painter *, uint32_t id, const float *normalized, int bypass,
                   const struct mixer_fx_monitor *, double rate, uint64_t now_ms, int x, int y, int w, int h) FX_ADDON_WEAK;
#ifdef __cplusplus
}
#endif
#endif

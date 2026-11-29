/* Am MOD external effect add-ons, ABI 1.
 *
 * An add-on is a shared library that the Mixer loads at start from
 *     <card>/AmMod/Addons/<name>/addon.so
 * (the launcher copies the whole <name> folder to RAM first, so a noexec card mount does not
 * matter). It is optional: without it Am MOD behaves exactly as before. Add-ons are not part
 * of the Am MOD release and are not stored in its repository.
 *
 * The library exports one function, am_fx_addon_v1(), returning a description that stays
 * valid until the process ends. Am MOD never unloads an add-on.
 *
 * Threads: create/destroy/update and paint/value_text run on the control/UI thread.
 * process runs on the audio thread only: no allocation, locks, syscalls or logging there.
 *
 * Parameters are stored by Am MOD as normalized floats 0..1 (32 per effect) inside the
 * project, under the effect id. Ids must be in AM_FX_ADDON_ID_FIRST..LAST and must never
 * change between versions of an add-on, or saved projects lose the effect.
 * A project that uses an effect whose add-on is missing keeps its settings and passes
 * audio through unchanged. */
#ifndef AM_FX_ADDON_H
#define AM_FX_ADDON_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define AM_FX_ADDON_ABI 1u
#define AM_FX_ADDON_ID_FIRST 0x41580000u      /* "AX" */
#define AM_FX_ADDON_ID_LAST  0x4158ffffu
#define AM_FX_ADDON_PARAMETERS 32u
#define AM_FX_ADDON_PAGES 8u                  /* knob pages, 6 cells each: K1-K3, Shift+K1-K3 */
#define AM_FX_ADDON_MAX_EFFECTS 64u

/* Same layout as Am MOD's resample_painter: colours are 0xAARRGGBB, coordinates are screen
 * pixels (320 x 240). text: size is the font height in pixels, centre != 0 centres in w. */
struct am_fx_painter {
    void *user;
    void (*rect)(void *user, int x, int y, int w, int h, uint32_t colour);
    void (*text)(void *user, const char *s, int x, int y, int w, int h, unsigned size, uint32_t colour, int centre);
};

/* What the Mixer measured around the open effect (may be NULL: no audio yet). */
struct am_fx_monitor {
    float input_peak, output_peak, gain_reduction_db;
    const float *input_pcm, *pcm;   /* mono snapshots, before and after the effect */
    unsigned frames;
};

struct am_fx_addon_effect {
    uint32_t id;                         /* AM_FX_ADDON_ID_FIRST..LAST, unique, stable */
    const char *name;                    /* "HS Saturator" */
    const char *category;                /* Add Effect filter, e.g. "HS Effects" */
    unsigned count;                      /* parameters used, <= AM_FX_ADDON_PARAMETERS */
    const char *parameter[AM_FX_ADDON_PARAMETERS];   /* short knob labels */
    float defaults[AM_FX_ADDON_PARAMETERS];          /* normalized */
    /* Optional knob pages. pages == 0: parameters in order, six per page. */
    unsigned pages;
    const char *page[AM_FX_ADDON_PAGES];
    signed char cell[AM_FX_ADDON_PAGES * 6];          /* parameter index or -1 (blank) */
};

struct am_fx_addon {
    unsigned abi;                        /* AM_FX_ADDON_ABI */
    const char *name;                    /* for the log */
    unsigned effect_count;
    const struct am_fx_addon_effect *effects;
    void *(*create)(uint32_t id, double rate, const float *normalized);
    void (*update)(void *instance, const float *normalized);
    void (*destroy)(void *instance);
    /* Interleaved stereo, in place. Returns the lowest linear gain applied (1 = none). */
    float (*process)(void *instance, float *samples, size_t frames);
    /* Optional: knob read-out ("6.0 dB"). Return 0 to let Am MOD show a percentage. */
    int (*value_text)(uint32_t id, unsigned index, float normalized, char *out, size_t size);
    /* Optional: picture for the "Illustrated" FX view inside x, y, w, h. bypass != 0: the
     * effect is bypassed (Am MOD dims the colours itself). Return 0 to use the Classic view. */
    int (*paint)(uint32_t id, const float *normalized, int bypass, const struct am_fx_monitor *monitor,
                 double rate, uint64_t now_ms, const struct am_fx_painter *painter,
                 int x, int y, int w, int h);
};

/* Optional second export: the Mixer calls it before paint with the knob page now shown for
 * the effect (0 = first page), so a picture can mark what the knobs edit. */
typedef void (*am_fx_addon_page_fn)(uint32_t id, unsigned page);
void am_fx_addon_page_v1(uint32_t id, unsigned page);

typedef const struct am_fx_addon *(*am_fx_addon_entry)(void);
const struct am_fx_addon *am_fx_addon_v1(void);

#ifdef __cplusplus
}
#endif
#endif

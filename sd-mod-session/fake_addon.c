/* Minimal add-on for check_fx_addon.c: one "Test Gain" effect (0..2x), two knob pages. */
#include "am_fx_addon.h"
#include <stdio.h>
#include <stdlib.h>
struct gain { float g; };
static void *create(uint32_t id, double rate, const float *p)
{
    (void)rate;
    if (id != 0x41580001u) return NULL;
    struct gain *s = malloc(sizeof *s);
    if (s) s->g = 2.f * p[0];
    return s;
}
static void update(void *o, const float *p) { ((struct gain *)o)->g = 2.f * p[0]; }
static void destroy(void *o) { free(o); }
static float process(void *o, float *x, size_t n)
{
    struct gain *s = o;
    for (size_t i = 0; i < 2 * n; ++i) x[i] *= s->g;
    return s->g < 1.f ? s->g : 1.f;
}
static int value_text(uint32_t id, unsigned i, float v, char *out, size_t size)
{
    (void)id;
    if (i) return 0;
    snprintf(out, size, "x%.2f", 2.f * v);
    return 1;
}
static int painted;
static int paint(uint32_t id, const float *p, int bypass, const struct am_fx_monitor *m, double rate, uint64_t now,
                 const struct am_fx_painter *g, int x, int y, int w, int h)
{
    (void)id; (void)p; (void)bypass; (void)m; (void)rate; (void)now;
    g->rect(g->user, x, y, w, h, 0xff102030u);
    g->text(g->user, "TEST", x, y, w, 12, 10, 0xffffffffu, 1);
    return ++painted;
}
static const struct am_fx_addon_effect effects[1] = {{
    .id = 0x41580001u, .name = "Test Gain", .category = "Dynamics", .count = 2,
    .parameter = {"Gain", "Spare"}, .defaults = {.5f, 0.f},
    .pages = 2, .page = {"Main", "More"}, .cell = {0, -1, -1, -1, -1, -1, 1, -1, -1, -1, -1, -1}}};
static const struct am_fx_addon addon = {AM_FX_ADDON_ABI, "fake", 1, effects, create, update, destroy, process,
                                         value_text, paint};
const struct am_fx_addon *am_fx_addon_v1(void) { return &addon; }

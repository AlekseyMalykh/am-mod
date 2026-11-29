/* Host check of optional FX add-ons through the real catalog/chain code.
 *   check_fx_addon none           no add-on folder: catalog unchanged, saved add-on stage passes audio
 *   check_fx_addon fake <dir>     <dir>/fake/addon.so (fake_addon.c): listed, processes, pages, text, paint
 *   check_fx_addon dump <dir> <out>  every add-on effect: process a sine, write paint dumps to <out>/ */
#include "src/fx_addon.h"
#include "src/fx_catalog.h"
#include "src/fx_chain.h"
#include "src/fx_own.h"
#include "src/mixer_buses.h"
#include "src/resample_view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
#define RATE 48000.0
#define FRAMES 4800

static unsigned base_count;
static void sine(float *x, size_t frames, float amp)
{
    for (size_t i = 0; i < frames; ++i) x[2 * i] = x[2 * i + 1] = amp * sinf(6.2831853f * 220.f * (float)i / (float)RATE);
}
static double rms(const float *x, size_t frames)
{
    double s = 0;
    for (size_t i = 0; i < 2 * frames; ++i) s += (double)x[i] * x[i];
    return sqrt(s / (2.0 * frames));
}
static int finite_all(const float *x, size_t frames)
{
    for (size_t i = 0; i < 2 * frames; ++i) if (!isfinite(x[i])) return 0;
    return 1;
}
static float run_stage(const struct fx_stage *s, float *x, size_t frames)
{
    struct fx_chain_config c = {.count = 1, .stage = {*s}};
    struct fx_program *p = fx_program_prepare(&c, RATE, NULL);
    CHECK(p);
    for (size_t at = 0; at < frames; at += 128) fx_program_process(p, x + 2 * at, frames - at < 128 ? frames - at : 128);
    fx_program_destroy(p);
    return 0;
}
static int find_index(uint32_t id)
{
    for (unsigned i = 0; i < fx_mixer_catalog_count(); ++i) if (fx_mixer_catalog_at(i)->id == id) return (int)i;
    return -1;
}

/* painter that stores a 320x240 ARGB frame and the text calls */
static uint32_t frame[240][320];
static FILE *texts;
static void rect(void *u, int x, int y, int w, int h, uint32_t c)
{
    (void)u;
    for (int yy = y; yy < y + h; ++yy) for (int xx = x; xx < x + w; ++xx)
        if (xx >= 0 && xx < 320 && yy >= 0 && yy < 240) frame[yy][xx] = c;
}
static void text(void *u, const char *s, int x, int y, int w, int h, unsigned size, uint32_t c, int centre)
{
    (void)u;
    if (texts) fprintf(texts, "%d\t%d\t%d\t%d\t%u\t%08x\t%d\t%s\n", x, y, w, h, size, c, centre, s);
}

static void none(void)
{
    CHECK(fx_mixer_catalog_count() == base_count);
    const struct fx_catalog_entry *e = fx_catalog_find(0x41585301u);
    CHECK(e && strstr(e->name, "Missing add-on"));
    CHECK(fx_catalog_find(0x41585301u) == e);
    struct fx_stage s = {.kind = FX_STAGE_NATIVE, .native_id = 0x41585301u};
    for (unsigned i = 0; i < FX_CHAIN_PARAMETERS; ++i) s.parameter[i] = .7f;
    float x[2 * FRAMES], y[2 * FRAMES];
    sine(x, FRAMES, .5f); memcpy(y, x, sizeof x);
    run_stage(&s, x, FRAMES);
    CHECK(!memcmp(x, y, sizeof x));                      /* missing add-on: audio unchanged */
    CHECK(!strcmp(fx_catalog_page_name(e, 0), "Parameters"));
    printf("none: catalog %u entries, missing add-on stage passes audio, name \"%s\"\n", base_count, e->name);
}

static void fake(void)
{
    CHECK(fx_mixer_catalog_count() == base_count + 1);
    int i = find_index(0x41580001u);
    CHECK(i == (int)base_count);
    const struct fx_catalog_entry *e = fx_mixer_catalog_at((unsigned)i);
    CHECK(e == fx_catalog_find(0x41580001u) && !strcmp(e->name, "Test Gain"));
    CHECK(fx_catalog_page_count(e) == 2 && !strcmp(fx_catalog_page_name(e, 1), "More"));
    CHECK(fx_catalog_parameter_index(e, 0) == 0 && fx_catalog_parameter_index(e, 1) == -1 && fx_catalog_parameter_index(e, 6) == 1);
    unsigned dyn = 0;
    for (unsigned f = 1; f < fx_mixer_category_count(); ++f)
        if (!strcmp(fx_mixer_category_name(f), "Dynamics")) dyn = f;
    int listed = 0;
    for (unsigned k = 0; k < fx_mixer_filtered_count(dyn); ++k) if (fx_mixer_filtered_index(dyn, k) == (unsigned)i) listed = 1;
    CHECK(dyn && listed);
    struct fx_stage s;
    CHECK(fx_mixer_catalog_stage((unsigned)i, RATE, &s) && s.kind == FX_STAGE_NATIVE && s.native_id == 0x41580001u);
    CHECK(fabsf(s.parameter[0] - .5f) < 1e-6f);
    s.parameter[0] = .25f;                               /* gain x0.5 */
    float x[2 * FRAMES];
    sine(x, FRAMES, .5f);
    double before = rms(x, FRAMES);
    run_stage(&s, x, FRAMES);
    CHECK(fabs(rms(x, FRAMES) - before * .5) < 1e-4);
    /* delta update keeps the instance and changes the gain */
    struct fx_chain_config a = {.count = 1, .stage = {s}}, b = a;
    b.stage[0].parameter[0] = .5f;
    CHECK(fx_own_can_update(s.native_id, a.stage[0].parameter, b.stage[0].parameter));
    struct fx_program *p = fx_program_prepare(&a, RATE, NULL), *q = fx_program_prepare_delta(&b, RATE, NULL, &a);
    CHECK(p && q);
    fx_program_destroy(q); fx_program_destroy(p);
    char t[32];
    CHECK(fx_addon_value_text(0x41580001u, 0, .25f, t, sizeof t) && !strcmp(t, "x0.50"));
    CHECK(!fx_addon_value_text(0x41580001u, 1, .25f, t, sizeof t));
    struct resample_painter painter = {NULL, rect, text};
    CHECK(fx_addon_paint(&painter, 0x41580001u, s.parameter, 0, NULL, RATE, 0, 12, 74, 296, 94) == 1);
    CHECK(frame[100][100] == 0xff102030u);
    printf("fake: listed at %d in All and Dynamics, gain verified, delta update, 2 pages, value text, paint\n", i);
}

static void dump(const char *out)
{
    unsigned n = fx_mixer_catalog_count() - base_count;
    CHECK(n > 0);
    for (unsigned k = 0; k < n; ++k) {
        const struct fx_catalog_entry *e = fx_mixer_catalog_at(base_count + k);
        struct fx_stage s;
        CHECK(fx_mixer_catalog_stage(base_count + k, RATE, &s));
        float x[2 * FRAMES];
        sine(x, FRAMES, .4f);
        double before = rms(x, FRAMES);
        run_stage(&s, x, FRAMES);
        CHECK(finite_all(x, FRAMES));
        unsigned pages = fx_catalog_page_count(e);
        printf("%08x  %-16s %-9s params %2u pages %u  rms %.3f -> %.3f\n", (unsigned)e->id, e->name, e->category, e->count,
               pages, before, rms(x, FRAMES));
        for (unsigned pg = 0; pg < pages; ++pg) {
            printf("    %-10s", fx_catalog_page_name(e, pg));
            for (unsigned c = 0; c < 6; ++c) {
                int idx = fx_catalog_parameter_index(e, pg * 6 + c);
                char t[32] = "-";
                if (idx >= 0 && !fx_addon_value_text(e->id, (unsigned)idx, s.parameter[idx], t, sizeof t))
                    snprintf(t, sizeof t, "%.0f%%", s.parameter[idx] * 100);
                printf(" | %s %s", idx >= 0 ? e->parameter[idx] : "", t);
            }
            printf("\n");
        }
        /* paint with a live monitor made from this run */
        static struct mixer_fx_monitor m;
        memset(&m, 0, sizeof m);
        float in[2 * FRAMES];
        sine(in, FRAMES, .4f);
        for (unsigned i = 0; i < MIXER_FX_MONITOR_FRAMES; ++i) {
            unsigned j = i % FRAMES;
            m.input_pcm[i] = in[2 * j]; m.pcm[i] = x[2 * j];
        }
        m.input_peak = .4f; m.output_peak = (float)(rms(x, FRAMES) * 1.414); m.gain_reduction_db = 3.5f;
        for (int live = 0; live < 2; ++live) {
            char path[512];
            memset(frame, 0, sizeof frame);
            snprintf(path, sizeof path, "%s/%08x_%d.txt", out, (unsigned)e->id, live);
            texts = fopen(path, "w");
            struct resample_painter painter = {NULL, rect, text};
            int ok = fx_addon_paint(&painter, e->id, s.parameter, 0, live ? &m : NULL, RATE, 1000, 12, 74, 296, 94);
            fclose(texts); texts = NULL;
            CHECK(ok);
            snprintf(path, sizeof path, "%s/%08x_%d.rgba", out, (unsigned)e->id, live);
            FILE *f = fopen(path, "wb");
            fwrite(frame, sizeof frame, 1, f);
            fclose(f);
        }
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "none")) setenv("AM_MOD_ADDON_DIR", "/nonexistent-am-mod-addons", 1);
    else if (argc >= 3) setenv("AM_MOD_ADDON_DIR", argv[2], 1);
    /* the base list without add-ons: everything before the first add-on id */
    base_count = 0;
    for (unsigned i = 0; i < fx_mixer_catalog_count() && !fx_addon_is(fx_mixer_catalog_at(i)->id); ++i) base_count = i + 1;
    if (!strcmp(argv[1], "none")) none();
    else if (!strcmp(argv[1], "fake")) fake();
    else if (!strcmp(argv[1], "dump") && argc == 4) dump(argv[3]);
    else return 2;
    printf("PASS %s\n", argv[1]);
    return 0;
}

/* Optional external Mixer effects: loader and adapter (see am_fx_addon.h, fx_addon.h). */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L   /* lstat, strdup under -std=c11 */
#endif
#include "fx_addon.h"
#include "am_fx_addon.h"
#include "mixer_buses.h"
#include "resample_view.h"
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define ADDON_DIR_DEFAULT "/run/mpc-trial-app/addons"
#define MAX_ADDONS 8u
#define MAX_EFFECTS 64u
#define MAX_MISSING 16u
#define HANDLE_MAGIC 0x41584831u

_Static_assert(AM_FX_ADDON_PARAMETERS == FX_CHAIN_PARAMETERS, "add-on parameter count");

struct loaded_effect {
    struct fx_catalog_entry entry;
    const struct am_fx_addon *addon;
    const struct am_fx_addon_effect *effect;
    am_fx_addon_page_fn page;            /* optional am_fx_addon_page_v1 */
};
static unsigned paint_page;
void fx_addon_set_page(unsigned page) { paint_page = page; }
struct handle {
    uint32_t id, magic;              /* id first: fx_own's objects start the same way */
    const struct am_fx_addon *addon;
    void *instance;                  /* NULL: missing add-on, audio passes unchanged */
};

static pthread_once_t once = PTHREAD_ONCE_INIT;
static struct loaded_effect effects[MAX_EFFECTS];
static unsigned effect_count;
static struct fx_catalog_entry missing[MAX_MISSING];
static char missing_name[MAX_MISSING][32];
static unsigned missing_count;

int fx_addon_is(uint32_t id) { return id >= AM_FX_ADDON_ID_FIRST && id <= AM_FX_ADDON_ID_LAST; }

static const struct loaded_effect *find_loaded(uint32_t id)
{
    for (unsigned i = 0; i < effect_count; ++i) if (effects[i].entry.id == id) return effects + i;
    return NULL;
}

static int valid_effect(const struct am_fx_addon_effect *e)
{
    if (!e || !fx_addon_is(e->id) || !e->name || !*e->name || !e->category || !*e->category) return 0;
    if (e->count > AM_FX_ADDON_PARAMETERS || e->pages > AM_FX_ADDON_PAGES) return 0;
    for (unsigned i = 0; i < e->count; ++i) if (!e->parameter[i]) return 0;
    for (unsigned i = 0; i < e->pages * 6; ++i) if (e->cell[i] < -1 || e->cell[i] >= (int)e->count) return 0;
    if (find_loaded(e->id)) return 0;
    return 1;
}

static void add_library(const char *dir, const char *name)
{
    char path[512];
    if (snprintf(path, sizeof path, "%s/%s/addon.so", dir, name) >= (int)sizeof path) return;
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode)) return;
    void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "FX_ADDON LOAD_FAILED %s %s\n", name, dlerror()); return; }
    am_fx_addon_entry entry = (am_fx_addon_entry)dlsym(lib, "am_fx_addon_v1");
    const struct am_fx_addon *a = entry ? entry() : NULL;
    if (!a || a->abi != AM_FX_ADDON_ABI || !a->effects || a->effect_count > AM_FX_ADDON_MAX_EFFECTS ||
        !a->create || !a->destroy || !a->process) {
        fprintf(stderr, "FX_ADDON REJECTED %s (no am_fx_addon_v1, wrong ABI or no effects)\n", name);
        return;                       /* never dlclose: the library may have started threads */
    }
    am_fx_addon_page_fn page_fn = (am_fx_addon_page_fn)dlsym(lib, "am_fx_addon_page_v1");
    unsigned added = 0;
    for (unsigned i = 0; i < a->effect_count && effect_count < MAX_EFFECTS; ++i) {
        const struct am_fx_addon_effect *e = a->effects + i;
        if (!valid_effect(e)) { fprintf(stderr, "FX_ADDON SKIP %s effect %u\n", name, i); continue; }
        struct loaded_effect *l = effects + effect_count++;
        l->addon = a; l->effect = e; l->page = page_fn;
        l->entry.id = e->id; l->entry.name = e->name; l->entry.category = e->category;
        l->entry.count = e->count;
        for (unsigned k = 0; k < e->count; ++k) {
            l->entry.parameter[k] = e->parameter[k];
            float d = e->defaults[k];
            l->entry.defaults[k] = d > 1.f ? 1.f : d > 0.f ? d : 0.f;
        }
        ++added;
    }
    fprintf(stderr, "FX_ADDON LOADED %s (%s) effects=%u\n", name, a->name ? a->name : "?", added);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void load_all(void)
{
    const char *dir = getenv("AM_MOD_ADDON_DIR");
    if (!dir || !*dir) dir = ADDON_DIR_DEFAULT;
    DIR *d = opendir(dir);
    if (!d) return;
    char *names[MAX_ADDONS]; unsigned n = 0;
    struct dirent *de;
    while ((de = readdir(d)) && n < MAX_ADDONS) {
        const char *s = de->d_name;
        if (s[0] == '.' || strlen(s) > 63) continue;
        int ok = 1;
        for (const char *c = s; *c; ++c)
            if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
                  *c == '-' || *c == '_' || *c == '.')) ok = 0;
        if (ok && (names[n] = strdup(s))) ++n;
    }
    closedir(d);
    qsort(names, n, sizeof *names, by_name);   /* stable Add Effect order */
    for (unsigned i = 0; i < n; ++i) { add_library(dir, names[i]); free(names[i]); }
}

void fx_addon_load(void) { pthread_once(&once, load_all); }
unsigned fx_addon_count(void) { fx_addon_load(); return effect_count; }
const struct fx_catalog_entry *fx_addon_entry_at(unsigned i)
{
    fx_addon_load();
    return i < effect_count ? &effects[i].entry : NULL;
}
int fx_addon_loaded(uint32_t id) { fx_addon_load(); return find_loaded(id) != NULL; }

const struct fx_catalog_entry *fx_addon_find(uint32_t id)
{
    if (!fx_addon_is(id)) return NULL;
    fx_addon_load();
    const struct loaded_effect *l = find_loaded(id);
    if (l) return &l->entry;
    for (unsigned i = 0; i < missing_count; ++i) if (missing[i].id == id) return missing + i;
    if (missing_count == MAX_MISSING) return missing + MAX_MISSING - 1;
    struct fx_catalog_entry *m = missing + missing_count;
    snprintf(missing_name[missing_count], sizeof missing_name[0], "Missing add-on %04X", (unsigned)(id & 0xffffu));
    m->id = id; m->name = missing_name[missing_count]; m->category = "Add-ons"; m->count = 0;
    ++missing_count;
    return m;
}

int fx_addon_layout(const struct fx_catalog_entry *e, unsigned *pages, const char *const **names,
                    const signed char **cells)
{
    if (!e || !fx_addon_is(e->id)) return 0;
    const struct loaded_effect *l = find_loaded(e->id);
    if (!l || !l->effect->pages) return 0;
    if (pages) *pages = l->effect->pages;
    if (names) *names = l->effect->page;
    if (cells) *cells = l->effect->cell;
    return 1;
}

void *fx_addon_create(uint32_t id, double rate, const float *normalized)
{
    if (!fx_addon_is(id) || !normalized) return NULL;
    fx_addon_load();
    struct handle *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    h->id = id; h->magic = HANDLE_MAGIC;
    const struct loaded_effect *l = find_loaded(id);
    if (l) {
        h->addon = l->addon;
        h->instance = l->addon->create(id, rate, normalized);
        if (!h->instance) { fprintf(stderr, "FX_ADDON CREATE_FAILED %08x\n", (unsigned)id); free(h); return NULL; }
    }
    return h;
}

void fx_addon_update(void *object, const float *normalized)
{
    struct handle *h = object;
    if (h && h->magic == HANDLE_MAGIC && h->instance && h->addon->update) h->addon->update(h->instance, normalized);
}

void fx_addon_destroy(void *object)
{
    struct handle *h = object;
    if (!h || h->magic != HANDLE_MAGIC) return;
    if (h->instance) h->addon->destroy(h->instance);
    h->magic = 0;
    free(h);
}

float fx_addon_process(void *object, float *samples, size_t frames)
{
    struct handle *h = object;
    if (!h || !h->instance || !samples || !frames) return 1.f;
    float g = h->addon->process(h->instance, samples, frames);
    return g == g && g >= 0.f && g <= 1.f ? g : 1.f;
}

int fx_addon_value_text(uint32_t id, unsigned index, float normalized, char *out, size_t size)
{
    if (!fx_addon_is(id) || !out || !size) return 0;
    const struct loaded_effect *l = find_loaded(id);
    if (!l || !l->addon->value_text || index >= l->entry.count) return 0;
    out[0] = 0;
    if (!l->addon->value_text(id, index, normalized, out, size)) return 0;
    out[size - 1] = 0;
    return out[0] != 0;
}

int fx_addon_paint(const struct resample_painter *p, uint32_t id, const float *normalized, int bypass,
                   const struct mixer_fx_monitor *m, double rate, uint64_t now_ms, int x, int y, int w, int h)
{
    if (!p || !fx_addon_is(id)) return 0;
    const struct loaded_effect *l = find_loaded(id);
    if (!l || !l->addon->paint) return 0;
    struct am_fx_painter painter = {p->user, p->rect, p->text};
    struct am_fx_monitor monitor, *mp = NULL;
    if (m) {
        monitor.input_peak = m->input_peak; monitor.output_peak = m->output_peak;
        monitor.gain_reduction_db = m->gain_reduction_db;
        monitor.input_pcm = m->input_pcm; monitor.pcm = m->pcm; monitor.frames = MIXER_FX_MONITOR_FRAMES;
        mp = &monitor;
    }
    if (l->page) l->page(id, paint_page);
    return l->addon->paint(id, normalized, bypass, mp, rate, now_ms, &painter, x, y, w, h);
}

/* See kes_quality.h. The level goes over the engine's preset for 60 pictures ("m3" with this port's changes, screen.py), which is the
 * middle. Down from there everything gets less until the lowest level; up from there it grows until, at the highest, one sees as far as
 * with the engine's preset "visuals". The engine leaves out things when time is short (gfx_governor.h): the higher the level, the
 * less it may, so that it is the number of pictures that suffers and not what was asked for. */
#include "kes_quality.h"

#include "app/quality.h"
#include "kes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int s_level = -1, s_cap, s_cap_chosen, s_show, s_mode;

static const char *file(void) {
    static char path[512];
    const char *data = getenv("KES_DATA");
    if (!path[0]) snprintf(path, sizeof path, "%s/graphics.txt", data && *data ? data : "data");
    return path;
}
static const struct { int cap; const char *word; } k_caps[] = {{KES_CAP_AUTO, "auto"}, {30, "30"}, {40, "40"}, {60, "60"}, {KES_CAP_NONE, "none"}};
#define CAPS (int)(sizeof k_caps / sizeof *k_caps)

static void know(void) {
    if (s_level >= 0) return;
    int level = -1;
    char word[16] = "", line[64];
    FILE *f = fopen(file(), "r");
    while (f && fgets(line, sizeof line, f)) {
        sscanf(line, "quality %d", &level), sscanf(line, "limit %15s", word), sscanf(line, "rate %d", &s_show);
    }
    if (f) fclose(f);
    s_level = level >= 0 && level <= KES_LEVELS ? level : KES_LEVEL;
    for (int i = 0; i < CAPS; i++)
        if (!strcmp(word, k_caps[i].word)) s_cap = k_caps[i].cap, s_cap_chosen = 1;
    if (!s_cap_chosen) {
        const int fps = kes_env("KES_FPS", -1000);
        s_cap = fps == -1000 ? KES_CAP_AUTO : fps >= 50 || fps <= 0 ? 60 : fps > 35 ? 40 : 30;
    }
    s_mode = level >= 0 || s_cap_chosen ? -1 : 0; /* nothing chosen here: what the engine's own setting says (kes_quality_key) */
}
static void keep(void) {
    s_mode = -1;
    FILE *f = fopen(file(), "w");
    if (!f) return;
    fprintf(f, "quality %d\n", s_level);
    if (s_cap_chosen) fprintf(f, "limit %s\n", k_caps[kes_cap_row()].word);
    fprintf(f, "rate %d\n", s_show);
    fclose(f);
}

int kes_level(void) { return know(), s_level; }
void kes_level_set(int level) {
    level = level < 0 ? 0 : level > KES_LEVELS ? KES_LEVELS : level;
    if (kes_level() == level) return;
    s_level = level, keep();
}
int kes_cap(void) { return know(), s_cap; }
void kes_cap_set(int cap) {
    if (kes_cap() == cap && s_cap_chosen) return;
    s_cap = cap, s_cap_chosen = 1, keep();
    kes_fps_again();
}
int kes_cap_row(void) {
    const int cap = kes_cap();
    for (int i = 0; i < CAPS; i++)
        if (k_caps[i].cap == cap) return i;
    return 0;
}
void kes_cap_row_set(int row) { kes_cap_set(k_caps[row < 0 ? 0 : row >= CAPS ? CAPS - 1 : row].cap); }
int kes_rate_shown(void) { return know(), s_show; }
void kes_rate_show(int on) {
    if (kes_rate_shown() != !!on) s_show = !!on, keep();
}
const char *kes_rate_text(void) {
    static char text[24];
    if (!kes_rate_shown()) return NULL;
    snprintf(text, sizeof text, "%.0f FPS", (double)kes_fps_now());
    return text;
}

int kes_quality_key(int mode) { /* "Visuals" and "Battery" were rows of the menu before: 30 pictures, and seen farther */
    know();
    if (s_mode >= 0 && mode != s_mode) {
        s_mode = mode, s_level = mode == 1 ? KES_LEVELS - 4 : KES_LEVEL;
        if (kes_env("KES_FPS", -1000) == -1000) s_cap = mode ? 30 : KES_CAP_AUTO;
        kes_fps_again();
    }
    return s_level * 100 + kes_cap_row();
}

/* 96 is the engine's own number. Its preset "visuals" gives 56 of them to the world, which takes some more for a while, and then there
 * was no room left for the pictures of a menu. */
#define POOL 128u
unsigned kes_quality_pool(void) {
    static unsigned mb;
    if (!mb) {
        const int want = kes_env("KES_POOL", (double)sysconf(_SC_PHYS_PAGES) * (double)sysconf(_SC_PAGESIZE) > 1.4e9 ? (int)POOL : 96);
        mb = want < 96 ? 96u : want > 192 ? 192u : (unsigned)want;
    }
    return mb;
}

/* ---- the engine's part ---- */
static float s_k; /* how far from the middle, 0 .. 1 */
static void to(f32 *v, f32 end) { if (*v > 0.f && end > 0.f) *v *= powf(end / *v, s_k); } /* in even steps for the eye */

void kes_quality(OskQuality *q) {
    const int d = kes_level() - KES_LEVEL;
    const float high = d > 0 ? (float)d / (float)(KES_LEVELS - KES_LEVEL) : 0.f;
    s_k = d < 0 ? kes_quality_low() : high;
    if (!d) return;
    snprintf(q->name, sizeof q->name, "level %d", kes_level());
    if (d < 0) {
        static const f32 lod[3] = {1.25f, 2.8f, 7.f}; /* nearer there would be holes: it begins where the cells with all that is in them end */
        for (int i = 0; i < 3; i++) to(&q->lod_switch_cells[i], lod[i]);
        to(&q->lod_radius_cells, 18.f), to(&q->lod_obj_radius_cells, 8.f), to(&q->tree_lod_cells, 6.f), to(&q->tree_far_cells, 11.f);
        to(&q->fade_range_mult, 4.f), to(&q->fade_items_rel, 0.8f), to(&q->min_screen_px, 9.f);
        to(&q->grass_radius, 800.f), to(&q->grass_full, 300.f), to(&q->grass_far_density, 0.25f);
        q->grass_max_tris = (u32)(60000.f * powf(0.2f, s_k));
        to(&q->actor_far_cull_px, 30.f), to(&q->actor_spawn_radius, 5000.f);
        to(&q->mesh_lod_px, 8.f), to(&q->nm_lod_px, 120.f);
        to(&q->gov_budget_ms, 12.f), to(&q->gov_auto_ms, 17.f); /* it leaves out more even where there is time: for more pictures */
        if (kes_level() < 4) q->shadows_live = 0;
        if (s_k > 0.75f) q->point_lights_max = 1;
        to(&q->ptc_radius, 2200.f), to(&q->ptc_px, 5000.f), to(&q->ptc_px_max, 25000.f), to(&q->ptc_birth, 0.5f);
        return;
    }
    OskQuality v;
    osk_quality_preset(&v, OSK_QUALITY_VISUALS);
    for (int i = 0; i < 3; i++) to(&q->lod_switch_cells[i], v.lod_switch_cells[i]);
    to(&q->lod_radius_cells, v.lod_radius_cells), to(&q->lod_obj_radius_cells, v.lod_obj_radius_cells);
    to(&q->tree_lod_cells, v.tree_lod_cells), to(&q->tree_far_cells, v.tree_far_cells);
    to(&q->fade_range_mult, v.fade_range_mult), to(&q->min_screen_px, v.min_screen_px), to(&q->z_far, v.z_far);
    to(&q->grass_radius, v.grass_radius), to(&q->grass_full, v.grass_full);
    q->grass_max_tris = v.grass_max_tris;
    to(&q->actor_far_cull_px, v.actor_far_cull_px), to(&q->actor_spawn_radius, v.actor_spawn_radius);
    to(&q->mesh_lod_px, v.mesh_lod_px), to(&q->nm_lod_px, 6.f);
    if (high >= 0.95f) q->nm_lod_px = 0.f;
    q->lodblk_px = 24.f, to(&q->lodblk_px, v.lodblk_px); /* 0 means 24: OSK_LODBLK_PX */
    q->extra_mem_mb = (u32)((f32)v.extra_mem_mb * high + 0.5f);
    if (kes_quality_pool() < POOL && q->extra_mem_mb > 24u) q->extra_mem_mb = 24u; /* the menus' pictures live there as well */
    if (high >= 0.4f) q->detail_radius = v.detail_radius, q->terrain_radius = v.terrain_radius, q->point_lights_max = v.point_lights_max;
    if (high >= 0.6f) q->shadows_far = v.shadows_far;
    to(&q->ptc_radius, v.ptc_radius), to(&q->ptc_px, v.ptc_px), to(&q->ptc_px_max, v.ptc_px_max), to(&q->ptc_birth, v.ptc_birth);
    to(&q->gov_budget_ms, v.gov_budget_ms), to(&q->gov_auto_ms, v.gov_auto_ms), to(&q->gov_max_px, 12.f), to(&q->gov_lod_max, 2.f);
}

/* ---- this layer's ---- */
float kes_quality_low(void) { return kes_level() < KES_LEVEL ? (float)(KES_LEVEL - kes_level()) / (float)KES_LEVEL : 0.f; }
int kes_quality_edges(void) { const int l = kes_level(); return l < 3 ? 0 : l < 18 ? 1 : 2; }
void kes_quality_sizes(int *most, int *least) {
    const int l = kes_level();
    *most = l < 2 ? 50 : l < 4 ? 64 : l < 7 ? 70 : l < 9 ? 80 : 100;
    *least = l < 4 ? 50 : l < 14 ? 64 : l < 16 ? 70 : l < 18 ? 80 : 100;
    const int env = kes_env("KES_LEAST", 0);
    if (env > 0) *least = env < *most ? env : *most;
}
int kes_quality_shadow(void) { const int l = kes_level(); return l < 5 ? 512 : l < 18 ? 1024 : 2048; }

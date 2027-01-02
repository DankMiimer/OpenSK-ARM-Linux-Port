/* See kes_hooks.h. */
#include "gfx/vita/gfx_internal.h"

#include "kes.h"
#include "kes_quality.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

u32 kes_hook_range_alloc(GfxRange *r, u32 size, u32 align, u32 *offset);
void kes_hook_range_free(GfxRange *r, u32 node);
void kes_hook_range_trim(GfxRange *r, u32 node, u32 size);

const char *kes_detail(void) { /* what the engine leaves out to be in time (gfx_governor.h) */
    static char s[80];
    const OskGovStats *g = &g_gfx_extra.gov;
    snprintf(s, sizeof s, "%u of %u draws left out, under %.0f px, LOD x%.1f", g->culled_draws, g->draws, (double)g->cull_px, (double)g->lod_mult);
    return s;
}

const char *kes_room(void) { /* used of the engine's two pools of graphics memory */
    static char text[64];
    const GfxPool *c = &g_gfx.pool[GFX_POOL_CDRAM], *m = &g_gfx.pool[GFX_POOL_MAIN];
    snprintf(text, sizeof text, "%u of %u and %u of %u MB", c->range.used_bytes >> 20, c->size >> 20, m->range.used_bytes >> 20, m->size >> 20);
    return text;
}
void kes_no_room(unsigned bytes) { printf("kes: no room for a picture of the interface, %u KB; used: %s\n", bytes >> 10, kes_room()); }

float kes_cull_px(void) { return g_gfx_extra.gov.cull_px; }
float kes_cull_lod(void) { return g_gfx_extra.gov.lod_mult; }
int kes_cull_all(void) { /* it leaves out as much as it ever does */
    const float px = g_gfx.cfg.gov_max_px, lod = g_gfx.cfg.gov_lod_max;
    return kes_cull_px() > 0.975f * (px > 0.f ? px : 42.f) && kes_cull_lod() > 0.9f * (lod > 1.f ? lod : 5.f);
}
/* At a steady 60 the control (gfx_governor.h) has a number of draws to keep to, which fit into the time the driver has (kes_steady.c),
 * instead of a cost in milliseconds of the Vita's that follows late pictures. Once a picture, on the engine's render thread. */
int kes_steady_gov(struct OskGov *gov) {
    OskGov *g = (OskGov *)gov;
    static OskGovConfig own;
    static int was;
    OskGovConfig *c = &g->cfg;
    if (!kes_steady()) {
        if (was) *c = own, was = 0;
        return 0;
    }
    if (!was) own = *c, was = 1;
    kes_steady_kept(g->last.draws - g->last.culled_draws, g->last.draws - g->last.eligible, g->last.cull_px);
    const int most = kes_steady_draws();
    c->base_ms = c->tri_ns = c->pl_us = c->at_us = 0.f, c->draw_us = 1000.f;
    c->budget_ms = most ? (f32)most : 1e6f;
    c->min_px = own.min_px + 11.f * kes_give();
    static int most_px = -1;
    if (most_px < 0) most_px = kes_env("KES_CULL", 42);
    c->max_px = own.max_px > (f32)most_px ? own.max_px : (f32)most_px;
    return 1;
}
unsigned kes_shadow_res(void) {
    static unsigned res;
    if (!res) {
        const int want = kes_env("KES_SHADOW", kes_quality_shadow());
        res = want >= 2048 ? 2048u : want >= 1024 ? 1024u : 512u;
    }
    return res;
}
float kes_shine_px(void) { const float px = 2.5f * kes_cull_px(), least = 3.f + 7.f * kes_quality_low(); return px > least ? px : least; } /* 3: the engine's own limit */

/* KES_BANDS="600,1500,4000" (or with "/"): where the bands of kes_band end, at most 7; 0: none, the Vita's order */
static float s_band[8];
static int s_bands = -1;
int kes_bands(void) {
    if (s_bands >= 0) return s_bands;
    const char *p = getenv("KES_BANDS");
    if (!p || !*p) p = "200,450,900,1800,3500,7000,14000";
    int n = 0;
    while (n < 7 && *p) {
        char *end;
        const float d = strtof(p, &end);
        if (end == p || d <= 0.f) break;
        s_band[n++] = d;
        p = *end ? end + 1 : end;
    }
    return s_bands = n;
}
unsigned kes_band(float distance) {
    unsigned b = 0;
    while (b < (unsigned)s_bands && distance >= s_band[b]) b++;
    return b;
}

static u8 *range_base(const GfxRange *r) {
    for (u32 i = 0; i < GFX_POOL_COUNT; i++)
        if (r == &g_gfx.pool[i].range) return g_gfx.pool[i].base;
    return NULL; /* the renderer's own arenas */
}

u32 kes_hook_range_alloc(GfxRange *r, u32 size, u32 align, u32 *offset) {
    const u32 node = gfx_range_alloc(r, size, align, offset);
    u8 *base = node != GFX_NONE ? range_base(r) : NULL;
    if (base) kes_note_alloc(base + *offset, size);
    return node;
}

void kes_hook_range_free(GfxRange *r, u32 node) {
    u8 *base = node != GFX_NONE && node < r->node_cap && r->nodes[node].used == 1u ? range_base(r) : NULL;
    if (base) kes_note_free(base + r->nodes[node].offset, r->nodes[node].size);
    gfx_range_free(r, node);
}

void kes_hook_range_trim(GfxRange *r, u32 node, u32 size) { /* a block's end is given back: something else will lie there */
    u8 *base = node != GFX_NONE && node < r->node_cap && r->nodes[node].used == 1u ? range_base(r) : NULL;
    const u32 had = base ? r->nodes[node].size : 0;
    gfx_range_trim(r, node, size);
    if (base && r->nodes[node].size < had) kes_note_free(base + r->nodes[node].offset + r->nodes[node].size, had - r->nodes[node].size);
}

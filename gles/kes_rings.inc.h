/* The end of gfx/vita/gfx_decal.c: rings that spread on water (kes_water.inc.h). They come the way the marks do (a mark whose
 * `quarter` is KES_RING: size = its radius at first and at last), but are drawn over the water, all in one draw. */
#define RINGS 40u
#define RING_ROUND 24u  /* points about it, on RING_WAVE circles: three light crests, weaker inwards, with the dark troughs between */
#define RING_WAVE 7u
static struct { f32 pos[3], from, to, life, age, color[4]; } s_ring[RINGS];

static void kes_rings_clear(void) { memset(s_ring, 0, sizeof s_ring); }
static void kes_rings_update(f32 dt) {
    for (u32 i = 0; i < RINGS; i++)
        if (s_ring[i].life > 0.f && (s_ring[i].age += dt) >= s_ring[i].life) s_ring[i].life = 0.f;
}
static u32 kes_ring_add(const OskGfxDecal *d) {
    u32 at = 0;
    f32 old = -1.f;
    for (u32 i = 0; i < RINGS; i++) {
        if (!(s_ring[i].life > 0.f)) { at = i; break; }
        if (s_ring[i].age / s_ring[i].life > old) old = s_ring[i].age / s_ring[i].life, at = i;
    }
    memcpy(s_ring[at].pos, d->pos, sizeof d->pos), memcpy(s_ring[at].color, d->color, sizeof d->color);
    s_ring[at].from = d->size[0], s_ring[at].to = d->size[1], s_ring[at].life = d->life, s_ring[at].age = 0.f;
    return at + 1u;
}
/* This frame's rings: 1 = there is something to draw. */
int kes_rings_draw(const OskFrameView *v, GfxSubDraw *d) {
    static f32 round[RING_ROUND][2];
    u8 on[RINGS];
    u32 n = 0;
    if (v->local_map || v->world_map) return 0;
    for (u32 i = 0; i < RINGS; i++) {
        if (!(s_ring[i].life > 0.f)) continue;
        const f32 r = s_ring[i].to * 1.3f, lim = GFX_DECAL_RANGE - r;
        int far = 0;
        for (int a = 0; a < 3; a++) far |= fabsf(s_ring[i].pos[a] - v->cam_pos[a]) > lim;
        if (!far && in_view(v, s_ring[i].pos, r)) on[n++] = (u8)i;
    }
    if (!n) return 0;
    if (!s_prog_ready) gfx_decal_prewarm(), quad_indices(s_quad_ib);
    const int prog = s_prog[0][0][!gfx_shadow_active()];
    if (prog < 0) return 0;
    if (round[0][0] == 0.f) for (u32 k = 0; k < RING_ROUND; k++) round[k][0] = cosf(6.2831853f / RING_ROUND * (f32)k), round[k][1] = sinf(6.2831853f / RING_ROUND * (f32)k);
    DecalVert *vb = (DecalVert *)gfx_frame_alloc(n * RING_ROUND * RING_WAVE * (u32)sizeof(DecalVert), 16), *o = vb;
    u16 *ib = (u16 *)gfx_frame_alloc(n * RING_ROUND * (RING_WAVE - 1u) * 6u * (u32)sizeof(u16), 16), *q = ib;
    OskShMaterial *mb = (OskShMaterial *)gfx_frame_alloc(sizeof(OskShMaterial), 16), m;
    if (!vb || !ib || !mb) return 0;
    memset(&m, 0, sizeof m);
    for (int a = 0; a < 3; a++) m.v[OSK_M_POS_SCALE][a] = GFX_DECAL_RANGE / 32767.0f;
    m.v[OSK_M_POS_BIAS][3] = m.v[OSK_M_EMIT][3] = m.v[OSK_M_SPEC][3] = m.v[OSK_M_PARAMS][0] = m.v[OSK_M_UV][0] = m.v[OSK_M_UV][1] = 1.0f;
    memcpy(mb, &m, sizeof m);
    for (u32 i = 0; i < n; i++) {
        const u32 s = on[i];
        const f32 t = s_ring[s].age / s_ring[s].life, away = 1.f - (1.f - t) * (1.f - t); /* fast at first */
        const f32 mid = s_ring[s].from + (s_ring[s].to - s_ring[s].from) * away, wide = 1.6f + 0.05f * mid;
        const f32 come = t < 0.12f ? t / 0.12f : 1.f, shows = s_ring[s].color[3] * come * (1.f - t);
        const u16 b = (u16)(o - vb);
        for (u32 c = 0; c < RING_WAVE; c++) {
            static const f32 kShows[RING_WAVE] = {0.f, 0.30f, 0.30f, 0.60f, 0.55f, 1.f, 0.f};
            const f32 r = mid + wide * ((f32)c - 5.f), light = c & 1u || c == 6u ? 1.f : 0.12f;
            DecalVert dv = {.nrm = {0, 0, 127, 0}, .uv = {0x3800, 0x3800}, .tan = {127, 0, 0, -127}}; /* (the picture's middle: decal_f shows it whole) */
            for (int a = 0; a < 3; a++) dv.col[a] = u8n(s_ring[s].color[a] * light);
            dv.pos[2] = q16(s_ring[s].pos[2] + 0.6f - v->cam_pos[2]);
            for (u32 k = 0; k < RING_ROUND; k++) {
                /* (not alike all the way round) */
                const f32 part = 0.68f + 0.32f * sinf(6.2831853f / RING_ROUND * (f32)k * 3.f + s_ring[s].pos[0] * 0.37f + (f32)c) * round[(k * 5u + s * 7u) % RING_ROUND][1];
                dv.col[3] = r > 0.f ? u8n(shows * kShows[c] * part) : 0;
                dv.pos[0] = q16(s_ring[s].pos[0] + round[k][0] * (r > 0.f ? r : 0.f) - v->cam_pos[0]);
                dv.pos[1] = q16(s_ring[s].pos[1] + round[k][1] * (r > 0.f ? r : 0.f) - v->cam_pos[1]);
                *o++ = dv;
            }
        }
        for (u32 c = 0; c < RING_WAVE - 1u; c++)
            for (u32 k = 0; k < RING_ROUND; k++, q += 6) {
                const u16 k1 = (u16)((k + 1u) % RING_ROUND), in = (u16)(b + c * RING_ROUND), out = (u16)(in + RING_ROUND);
                q[0] = (u16)(in + k), q[1] = (u16)(out + k), q[2] = (u16)(out + k1), q[3] = (u16)(in + k), q[4] = (u16)(out + k1), q[5] = (u16)(in + k1);
            }
    }
    memset(d, 0, sizeof *d);
    d->vb = vb, d->ib = ib, d->index_count = (u32)(q - ib), d->vertex_count = (u32)(o - vb);
    d->program = (s16)prog, d->program_pl = d->program_pal = -1;
    d->state = GFX_ST_NO_ZWRITE | GFX_ST_DECAL | GFX_ST_TWO_SIDED;
    d->mat_ub = mb, d->mat_slot = GFX_MAT_SLOT_NONE, d->sphere[3] = -1.0f;
    return 1;
}

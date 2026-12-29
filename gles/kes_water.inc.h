/* The end of app/app.c: water answers to what moves in it. The original throws up its splash model (sSplashParticles) under what
 * falls in, with a sound by its weight, and draws rings about who wades or swims (a simulation there; plain rings here,
 * kes_rings.inc.h). The engine had only the sound of the player falling in. */
#define KW_SPLASH "meshes/effects/watersplash.nif"
#define KW_FAR 2500.f    /* [ASSUMED] nobody sees rings farther off */
#define KW_MEDIUM 20.f   /* fSplashSoundMedium, fSplashSoundHeavy: kg */
#define KW_HEAVY 35.f
#define KW_FALLS 180.f   /* [ASSUMED] as fast somebody falls in; slower he walks in */
#define KW_DROPS 70.f    /* [ASSUMED] the same of a thing */
typedef struct KwBody {
    u32 ref;
    f32 pos[3], t, went, since; /* where it was, how long ago; its way and the time since its last ring */
    u8 known, wet, seen;
} KwBody;
static KwBody s_kw[65]; /* [0]: the player */
static struct { f32 clock, thing[OSK_PHYS_SLOTS]; } KW;

static int kw_near(const f32 at[3]) {
    const f32 dx = at[0] - A.player.pos[0], dy = at[1] - A.player.pos[1];
    return dx * dx + dy * dy < KW_FAR * KW_FAR;
}
static void kes_ring(const f32 at[3], f32 z, f32 from, f32 to, f32 life, f32 shows) {
    if (A.frame.decal_add_count > 5) return; /* (room for the marks of blows) */
    OskAppDecal *d = app_decal_new();
    if (!d) return;
    d->pos[0] = at[0], d->pos[1] = at[1], d->pos[2] = z, d->normal[2] = 1.f;
    d->size[0] = from, d->size[1] = to, d->life = life, d->quarter = KES_RING;
    d->color[0] = 0.90f, d->color[1] = 0.97f, d->color[2] = 1.f, d->color[3] = shows;
}
static void kes_splash(const f32 at[3], f32 z, f32 k, const char *sound) {
    const f32 p[3] = {at[0], at[1], z}, up[3] = {0.f, 0.f, 1.f};
    if (!kw_near(p)) return;
    f32 m[12];
    fxe_frame(m, p, up, 2);
    osk_art_scale(m, k);
    osk_art_start(osk_path_key(KW_SPLASH), m, 1.5f, NULL);
    kes_ring(p, z, 14.f * k, 40.f + 110.f * k, 1.6f, 0.75f);
    cb_named_sound(sound, p);
}
/* One body, its feet at pos, the surface at z (wet: over its feet). */
static void kw_body(KwBody *b, const f32 pos[3], f32 z, int wet, f32 r, f32 h, const char *sound) {
    const f32 dx = pos[0] - b->pos[0], dy = pos[1] - b->pos[1], dz = pos[2] - b->pos[2], way = sqrtf(dx * dx + dy * dy);
    const f32 t = b->t > 1e-3f ? b->t : 1e-3f;
    if (b->known && way < 300.f && fabsf(dz) < 300.f) {
        const f32 deep = z - pos[2], falls = -dz / t, size = r / 22.f < 0.6f ? 0.6f : r / 22.f > 2.5f ? 2.5f : r / 22.f;
        b->went += way, b->since += t;
        if (wet && !b->wet && falls > KW_FALLS && falls > way / t) { /* (not down a bank) */
            const f32 k = falls / 1000.f; /* (the model's drops fly 300 units high) */
            kes_splash(pos, z, size * (k < 0.35f ? 0.35f : k > 0.75f ? 0.75f : k), sound);
            b->went = b->since = 0.f;
        } else if (wet && deep < h + 10.f) { /* it breaks the surface */
            const f32 speed = way / t, k = speed < 200.f ? speed / 200.f : 1.f;
            if (b->went > 40.f && b->since > 0.22f) kes_ring(pos, z, r * 0.8f, r * 0.8f + 45.f + 25.f * k, 1.3f, 0.35f + 0.30f * k), b->went = b->since = 0.f;
            else if (deep > 0.5f * h && b->since > 1.7f) kes_ring(pos, z, r * 0.8f, r * 0.8f + 40.f, 1.8f, 0.30f), b->went = b->since = 0.f;
        }
    } else b->went = b->since = 0.f;
    memcpy(b->pos, pos, sizeof b->pos);
    b->t = 0.f, b->known = 1, b->wet = (u8)wet;
}
static void kes_arrow_wet(const f32 from[3], const f32 to[3]) {
    f32 z;
    if (!A.col || !(to[2] < from[2]) || !kw_near(to) || !osk_collision_water_height(A.col, to, &z) || !(to[2] < z && from[2] >= z)) return;
    const f32 t = (from[2] - z) / (from[2] - to[2]), p[3] = {from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t, z};
    kes_splash(p, z, 0.2f, "CWaterSmall");
}
static void kes_water_frame(f32 dt) {
    if (!A.col || !(dt > 0.f)) return;
    KW.clock += dt;
    if (A.camera.mode != OSK_CAMERA_FREE && !s_mount.active) { /* (his horse is one of the others) */
        const f32 deep = A.player.water_depth;
        s_kw[0].t += dt;
        kw_body(&s_kw[0], A.player.pos, A.player.pos[2] + deep, deep > 3.f, 22.f, 128.f, "FSTPlayerWaterJumpDown");
    } else s_kw[0].known = 0;
    OskActorState as[64];
    const u32 n = osk_actors_list(as, 64);
    for (u32 k = 1; k < OSK_ARRAY_COUNT(s_kw); k++) s_kw[k].seen = 0, s_kw[k].t += dt;
    for (u32 i = 0; i < n; i++) {
        if (!as[i].loaded || !(as[i].cap_radius > 0.f) || !kw_near(as[i].pos)) continue;
        KwBody *b = NULL, *none = NULL;
        for (u32 k = 1; k < OSK_ARRAY_COUNT(s_kw) && !b; k++)
            if (s_kw[k].ref == as[i].ref_id) b = &s_kw[k];
            else if (!s_kw[k].ref && !none) none = &s_kw[k];
        if (!b && !(b = none)) continue;
        if (b == none) memset(b, 0, sizeof *b), b->ref = as[i].ref_id;
        b->seen = 1;
        if ((A.frame_index + i) & 1u) continue; /* every other frame */
        f32 z = 0.f;
        const int wet = osk_collision_water_height(A.col, as[i].pos, &z) && z > as[i].pos[2] + 3.f;
        kw_body(b, as[i].pos, z, wet, as[i].cap_radius, as[i].body_height > 0.f ? as[i].body_height : as[i].cap_height, "CWaterHumanoid");
    }
    for (u32 k = 1; k < OSK_ARRAY_COUNT(s_kw); k++) if (!s_kw[k].seen) s_kw[k].ref = 0;
    u32 h[OSK_PHYS_SLOTS];
    const u32 nh = app_phys_near() ? osk_phys_list(h, OSK_PHYS_SLOTS) : 0;
    for (u32 i = 0; i < nh; i++) {
        f32 v[3], w[3], c[3], r = 0.f, z;
        const u32 slot = (h[i] & 0xFFFFu) - 1u;
        if (slot >= OSK_PHYS_SLOTS || !osk_phys_velocity(h[i], v, w) || !(v[2] < -KW_DROPS) || !osk_phys_sphere(h[i], c, &r) || !kw_near(c)) continue;
        if (KW.thing[slot] > KW.clock || !osk_collision_water_height(A.col, c, &z)) continue;
        const f32 low = c[2] - r;
        if (!(low < z && low - v[2] * dt * 1.3f + 0.5f >= z)) continue;
        KW.thing[slot] = KW.clock + 0.5f;
        const f32 kg = osk_phys_mass(h[i]), s = -v[2] / 400.f, k = r / 30.f * (s < 0.5f ? 0.5f : s > 1.5f ? 1.5f : s);
        kes_splash(c, z, k < 0.2f ? 0.2f : k > 0.9f ? 0.9f : k, kg > KW_HEAVY ? "CWaterLarge" : kg > KW_MEDIUM ? "CWaterMedium" : "CWaterSmall");
    }
}

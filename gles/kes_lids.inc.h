/* Included by the changed copy of actor/actor.c: people blink. Their eyelids are bones of their own at the head (tools/patch_oskc.py makes
 * them from the game's morphs BlinkLeft and BlinkRight): the name's tail "OSKLID" and how far each point goes when the eye shuts, an
 * affine map of where it is. Data without them: nobody blinks, as before. */
#define KES_LIDS 24
typedef struct KesLid { u16 entry; f32 d[12]; } KesLid;

static void kes_lid_read(SkinSlot *s, u16 entry, const char *name, u32 len, u32 room) {
    if (len + 7u + sizeof(f32[12]) > room || memcmp(name + len + 1, "OSKLID", 6) || s->lid_n >= KES_LIDS) return;
    if (!s->lid && !(s->lid = (KesLid *)osk_heap_alloc(G.heap, sizeof(KesLid) * KES_LIDS, 4))) return;
    KesLid *l = &s->lid[s->lid_n++];
    l->entry = entry;
    memcpy(l->d, name + len + 7, sizeof l->d);
}
static void kes_lids_close(const SkinSlot *s, OskAnimMat34 *pal, f32 shut) { /* M_lid = M_head (1 + shut d) */
    for (u32 k = 0; k < s->lid_n; k++) {
        const f32 *d = s->lid[k].d;
        f32 *m = (f32 *)&pal[s->lid[k].entry], r[12];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++) r[i * 4 + j] = m[i * 4 + j] + shut * (m[i * 4] * d[j] + m[i * 4 + 1] * d[4 + j] + m[i * 4 + 2] * d[8 + j]);
        memcpy(m, r, sizeof r);
    }
}
/* How far his eyes are shut, 0..1; t: until he blinks again, below 0: he does. */
int kes_env(const char *name, int def);
static f32 kes_blink(f32 *t, u32 ref, f32 dt) {
    static u32 seed;
    static int held = -2; /* KES_BLINK=100: everybody's stay shut (to look at) */
    if (held == -2) held = kes_env("KES_BLINK", -1);
    if (held >= 0) return 0.01f * (f32)held;
    const f32 down = 0.04f, up = 0.14f, least = 0.5f, most = 2.5f; /* fBlinkDownTime, fBlinkUpTime, fBlinkDelayMin, fBlinkDelayMax */
    *t -= dt;
    if (*t > 0.f) return 0.f;
    const f32 at = -*t;
    if (at < down) return at / down;
    if (at < down + up) return 1.f - (at - down) / up;
    seed = (seed ^ ref) * 1664525u + 1013904223u;
    *t = least + (most - least) * (f32)(seed >> 16) * (1.f / 65536.f);
    return 0.f;
}

/* Included by the changed copy of app/app_physics.c. What hangs on hinges (the signs of shops and inns) is solid, and
 * swings when somebody walks or jumps into it, or when a blow, an arrow, a spell or a shout strikes it, as in the game; upstream draws the
 * whole model as one thing that stands still, and one goes through it.
 * The weights, hinges and shapes are the game's own (tools/osk_hangs.cpp). Everything is reckoned in the model's space, with an angle for
 * each hinge: a part cannot leave its hinge, and what cannot give way (a board struck along its hinge, or at the end of its way) stops
 * who walks into it. At rest the model is drawn as it was; while it swings its parts are a sequence of engine/world/world_prop.h that is
 * posed from here. */
#include "world/prop_clip.h"
#include "world/world_prop.h"

#include <osk/world_prop.h>

#include "kes_hang.h"

#define HANG_REFS 96u
#define HANG_LIVE 12u
#define HANG_NEAR 700.f      /* so near to the player its parts are kept in memory */
#define HANG_STEP (1.f / 240.f)
#define HANG_GRAVITY 686.7f
#define HANG_STRONG 120000.f /* the most somebody pushes with, kg * unit/s2 */
#define HANG_FASTEST 14.f    /* radians/s */
#define HANG_ROUND 1.75f     /* no part turns further than this from how it hangs: the beam it hangs on is in the way */
#define HANG_CHARS 8u
#define HANG_TOUCHES 16u

typedef struct HangRef { u32 cell, idx, ref; const KesHang *h; f32 world[12], c[3], r; } HangRef;
typedef struct Hang {
    u32 ref;
    const KesHangPart *p;
    u32 n;
    f32 world[12], k;                                   /* where the model stands, and its scale */
    f32 th[KES_HANG_PARTS], om[KES_HANG_PARTS];         /* each hinge: how far, how fast */
    f32 own[KES_HANG_PARTS];                            /* what its weight does to it at rest: it hangs as the model was made */
    f32 m[KES_HANG_PARTS][12];                          /* each part: from where it is at rest to where it is */
    f32 ax[KES_HANG_PARTS][3], pv[KES_HANG_PARTS][3], cm[KES_HANG_PARTS][3];
    f32 quiet, hush;
    u8 swings;
} Hang;
typedef struct HangTouch { u32 part; f32 at[3], dir[3], v, sum; } HangTouch;
static struct {
    void *mem;
    const KesHang *all;
    const KesHangPart *parts;
    u32 models;
    u8 *clip[KES_HANG_MODELS];
    HangRef ref[HANG_REFS];
    u32 nref;
    Hang live[HANG_LIVE];
    u32 nlive, frame, near;
    f32 shove[3];                  /* where the player has to go: it did not give way */
    struct { u32 ref, part; } last; /* what kes_hang_ray met */
} HG;

static f32 hdot(const f32 a[3], const f32 b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void hcross(const f32 a[3], const f32 b[3], f32 o[3]) {
    const f32 x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x, o[1] = y, o[2] = z;
}
static void hturn(const f32 m[12], const f32 v[3], f32 o[3]) {
    for (int a = 0; a < 3; a++) o[a] = m[a * 4] * v[0] + m[a * 4 + 1] * v[1] + m[a * 4 + 2] * v[2];
}
static void hback(const f32 m[12], const f32 v[3], f32 k, f32 o[3]) { /* a direction, the other way (its axes are k long) */
    for (int a = 0; a < 3; a++) o[a] = (m[a] * v[0] + m[4 + a] * v[1] + m[8 + a] * v[2]) / (k * k);
}
static void hinto(const f32 m[12], const f32 p[3], f32 k, f32 o[3]) {
    const f32 d[3] = {p[0] - m[3], p[1] - m[7], p[2] - m[11]};
    hback(m, d, k, o);
}

/* ---- the table */
void kes_hang_open(void) { /* doors.osk is mounted */
    u32 size = 0;
    if (HG.mem) return;
    HG.mem = load_payload(osk_path_key(KES_HANG_PATH), &size);
    const KesHangHead *h = (const KesHangHead *)HG.mem;
    if (!h || size < sizeof *h || h->magic != KES_HANG_MAGIC || h->version != KES_HANG_VERSION ||
        h->models > KES_HANG_MODELS || size != sizeof *h + (u64)h->models * sizeof(KesHang) + (u64)h->parts * sizeof(KesHangPart)) {
        free(HG.mem), HG.mem = NULL;
        return;
    }
    HG.all = (const KesHang *)(const void *)(h + 1), HG.models = h->models;
    HG.parts = (const KesHangPart *)(const void *)(HG.all + h->models);
    for (u32 i = 0; i < h->models; i++) {
        int ok = HG.all[i].count && HG.all[i].count <= KES_HANG_PARTS && HG.all[i].first + HG.all[i].count <= h->parts;
        for (u32 k = 0; ok && k < HG.all[i].count; k++) ok = HG.parts[HG.all[i].first + k].parent < (s32)k && HG.parts[HG.all[i].first + k].parent >= -1;
        if (!ok) { free(HG.mem), memset(&HG, 0, sizeof HG); return; }
    }
    OSK_LOGI("physics: %u models hang on hinges", (unsigned)HG.models);
}
static const KesHang *hang_model(u64 mesh) {
    u32 lo = 0, hi = HG.models;
    while (lo < hi) {
        const u32 mid = (lo + hi) >> 1;
        const u64 k = (u64)HG.all[mid].mesh[1] << 32 | HG.all[mid].mesh[0];
        if (k == mesh) return &HG.all[mid];
        if (k < mesh) lo = mid + 1u;
        else hi = mid;
    }
    return NULL;
}
/* Its parts as a sequence for world_prop.h: every track but the last has the number of its part, from 1, above the flags. */
const void *kes_hang_clip(u64 mesh, u32 *size) {
    const KesHang *h = HG.mem ? hang_model(mesh) : NULL;
    if (!h) return NULL;
    u8 **kept = &HG.clip[h - HG.all];
    if (*kept) return *size = ((const OskPropAnimHeader *)(const void *)*kept)->total_size, *kept;
    static const char name[12] = KES_HANG_SEQ;
    OskPropTrack t[KES_HANG_PARTS + 1u];
    memset(t, 0, sizeof t);
    u32 n = 0;
    for (u32 i = 0; i < h->count; i++) {
        const KesHangPart *p = &HG.parts[h->first + i];
        if (!(p->mesh[0] | p->mesh[1])) continue;
        memcpy(t[n].mesh, p->mesh, sizeof t[n].mesh), memcpy(t[n].sphere, p->sphere, sizeof t[n].sphere);
        t[n++].flags = OSK_PROP_TRACK_PASSABLE | (i + 1u) << 8;
    }
    if (h->still[0] | h->still[1]) memcpy(t[n].mesh, h->still, sizeof t[n].mesh), memcpy(t[n].sphere, h->still_sphere, sizeof t[n].sphere), t[n++].flags = OSK_PROP_TRACK_PASSABLE;
    OskPropAnimHeader a = {OSK_PROP_ANIM_MAGIC, OSK_PROP_ANIM_VERSION, 0, 0, 1, sizeof a, n, 0, 0, 0, 0, 0, sizeof name, 0};
    a.track_offset = a.seq_offset + (u32)sizeof(OskPropSeq);
    a.key_offset = a.text_offset = a.names_offset = a.track_offset + n * (u32)sizeof t[0];
    a.total_size = a.names_offset + (u32)sizeof name;
    const OskPropSeq s = {0, 1.f, OSK_PROP_SEQ_LOOP, (u16)n, 0, 0, 0};
    u8 *m = (u8 *)malloc(a.total_size);
    if (!m) return NULL;
    memcpy(m, &a, sizeof a), memcpy(m + a.seq_offset, &s, sizeof s), memcpy(m + a.track_offset, t, n * sizeof t[0]), memcpy(m + a.names_offset, name, sizeof name);
    *size = a.total_size;
    return *kept = m;
}

/* ---- how it moves */
static void hang_pose(Hang *g) {
    for (u32 i = 0; i < g->n; i++) {
        const KesHangPart *p = &g->p[i];
        const f32 c = cosf(g->th[i]), s = sinf(g->th[i]), v = 1.f - c, *a = p->axis;
        f32 l[12] = {c + a[0] * a[0] * v, a[0] * a[1] * v - a[2] * s, a[0] * a[2] * v + a[1] * s, 0.f,
                     a[1] * a[0] * v + a[2] * s, c + a[1] * a[1] * v, a[1] * a[2] * v - a[0] * s, 0.f,
                     a[2] * a[0] * v - a[1] * s, a[2] * a[1] * v + a[0] * s, c + a[2] * a[2] * v, 0.f};
        for (int r = 0; r < 3; r++) l[r * 4 + 3] = p->pivot[r] - (l[r * 4] * p->pivot[0] + l[r * 4 + 1] * p->pivot[1] + l[r * 4 + 2] * p->pivot[2]);
        if (p->parent >= 0) osk_m34_mul(g->m[p->parent], l, g->m[i]);
        else memcpy(g->m[i], l, sizeof l);
        osk_m34_point(g->m[i], p->pivot, g->pv[i]);
        osk_m34_point(g->m[i], p->com, g->cm[i]);
        hturn(g->m[i], p->axis, g->ax[i]);
    }
}
static void hang_inertia(const Hang *g, u32 b, const f32 v[3], f32 o[3]) { /* I v, as the part is turned now */
    const f32 *I = g->p[b].inertia;
    f32 l[3], w[3];
    hback(g->m[b], v, 1.f, l);
    for (int a = 0; a < 3; a++) w[a] = I[a * 3] * l[0] + I[a * 3 + 1] * l[1] + I[a * 3 + 2] * l[2];
    hturn(g->m[b], w, o);
}
/* How fast the hinges go of themselves when each is pushed: the inverse of the mass matrix. */
static void hang_mass(const Hang *g, f32 inv[KES_HANG_PARTS][KES_HANG_PARTS]) {
    f32 M[KES_HANG_PARTS][KES_HANG_PARTS * 2u];
    const u32 n = g->n;
    memset(M, 0, sizeof M);
    for (u32 b = 0; b < n; b++) {
        f32 jv[KES_HANG_PARTS][3], jw[KES_HANG_PARTS][3];
        u32 up[KES_HANG_PARTS], nu = 0;
        for (s32 i = (s32)b; i >= 0; i = g->p[i].parent) {
            const f32 r[3] = {g->cm[b][0] - g->pv[i][0], g->cm[b][1] - g->pv[i][1], g->cm[b][2] - g->pv[i][2]};
            hcross(g->ax[i], r, jv[nu]);
            hang_inertia(g, b, g->ax[i], jw[nu]);
            up[nu++] = (u32)i;
        }
        for (u32 i = 0; i < nu; i++)
            for (u32 k = 0; k < nu; k++) M[up[i]][up[k]] += g->p[b].mass * hdot(jv[i], jv[k]) + hdot(g->ax[up[i]], jw[k]);
    }
    for (u32 i = 0; i < n; i++) M[i][i] *= 1.0001f, M[i][n + i] = 1.f;
    for (u32 c = 0; c < n; c++) { /* (symmetric and positive: no pivoting needed) */
        const f32 d = M[c][c] > 1e-9f ? 1.f / M[c][c] : 0.f;
        for (u32 k = 0; k < 2u * n; k++) M[c][k] *= d;
        for (u32 r = 0; r < n; r++) {
            const f32 f = M[r][c];
            if (r == c || f == 0.f) continue;
            for (u32 k = 0; k < 2u * n; k++) M[r][k] -= f * M[c][k];
        }
    }
    for (u32 i = 0; i < n; i++) memcpy(inv[i], &M[i][n], n * sizeof(f32));
}
/* What weight, damping and its own swing do to each hinge (`down`: gravity in the model's space). */
static void hang_forces(const Hang *g, const f32 down[3], f32 q[KES_HANG_PARTS]) {
    f32 w[KES_HANG_PARTS][3], al[KES_HANG_PARTS][3], v[KES_HANG_PARTS][3], ac[KES_HANG_PARTS][3]; /* each part's turning, and its hinge's way */
    memset(q, 0, KES_HANG_PARTS * sizeof q[0]);
    for (u32 b = 0; b < g->n; b++) {
        const s32 u = g->p[b].parent;
        const f32 z[3] = {0.f, 0.f, 0.f}, *wu = u >= 0 ? w[u] : z, *au = u >= 0 ? al[u] : z, *vu = u >= 0 ? v[u] : z, *cu = u >= 0 ? ac[u] : z, *pu = u >= 0 ? g->pv[u] : g->pv[b];
        const f32 d[3] = {g->pv[b][0] - pu[0], g->pv[b][1] - pu[1], g->pv[b][2] - pu[2]}, s[3] = {g->ax[b][0] * g->om[b], g->ax[b][1] * g->om[b], g->ax[b][2] * g->om[b]};
        const f32 r[3] = {g->cm[b][0] - g->pv[b][0], g->cm[b][1] - g->pv[b][1], g->cm[b][2] - g->pv[b][2]};
        f32 a[3], c[3], e[3], vc[3], acc[3], Iw[3], Ia[3], T[3], F[3];
        hcross(wu, s, a), hcross(wu, d, c), hcross(au, d, e), hcross(wu, c, T);
        for (int k = 0; k < 3; k++) w[b][k] = wu[k] + s[k], al[b][k] = au[k] + a[k], v[b][k] = vu[k] + c[k], ac[b][k] = cu[k] + e[k] + T[k];
        hcross(w[b], r, vc), hcross(al[b], r, e), hcross(w[b], vc, acc);
        hang_inertia(g, b, w[b], Iw), hang_inertia(g, b, al[b], Ia), hcross(w[b], Iw, T);
        for (int k = 0; k < 3; k++) {
            F[k] = g->p[b].mass * (down[k] - ac[b][k] - e[k] - acc[k] - g->p[b].lin_damp * (v[b][k] + vc[k]));
            T[k] = -T[k] - Ia[k] - g->p[b].ang_damp * Iw[k];
        }
        for (s32 i = (s32)b; i >= 0; i = g->p[i].parent) {
            const f32 l[3] = {g->cm[b][0] - g->pv[i][0], g->cm[b][1] - g->pv[i][1], g->cm[b][2] - g->pv[i][2]};
            hcross(l, F, a);
            q[i] += hdot(g->ax[i], a) + hdot(g->ax[i], T);
        }
    }
}
/* A push of 1 along `dir` at `at` on a part: what it does to the hinges (jm), and how fast that place then goes that way. */
static f32 hang_push(const Hang *g, const f32 inv[KES_HANG_PARTS][KES_HANG_PARTS], u32 part, const f32 at[3], const f32 dir[3], f32 j[KES_HANG_PARTS], f32 jm[KES_HANG_PARTS]) {
    f32 k = 0.f;
    memset(j, 0, KES_HANG_PARTS * sizeof j[0]);
    for (s32 i = (s32)part; i >= 0; i = g->p[i].parent) {
        const f32 r[3] = {at[0] - g->pv[i][0], at[1] - g->pv[i][1], at[2] - g->pv[i][2]};
        f32 v[3];
        hcross(g->ax[i], r, v);
        j[i] = hdot(v, dir);
    }
    for (u32 i = 0; i < g->n; i++) {
        jm[i] = 0.f;
        for (u32 c = 0; c < g->n; c++) jm[i] += inv[i][c] * j[c];
        k += jm[i] * j[i];
    }
    return k;
}
static void hang_slow(Hang *g) {
    for (u32 i = 0; i < g->n; i++) g->om[i] = !(fabsf(g->om[i]) < 1e6f) ? 0.f : g->om[i] > HANG_FASTEST ? HANG_FASTEST : g->om[i] < -HANG_FASTEST ? -HANG_FASTEST : g->om[i];
}

/* ---- what touches it */
/* From a part's shape to the axis a..b of a capsule, in the model's space: how far, the place on the shape and the way out from there. */
static f32 hang_far(const Hang *g, u32 part, const f32 a[3], const f32 b[3], f32 at[3], f32 out[3]) {
    const KesHangPart *p = &g->p[part];
    f32 ra[3], rb[3], la[3], lb[3], q[3], c[3];
    hinto(g->m[part], a, 1.f, ra), hinto(g->m[part], b, 1.f, rb);
    for (int k = 0; k < 3; k++) {
        const f32 da[3] = {ra[0] - p->box_mid[0], ra[1] - p->box_mid[1], ra[2] - p->box_mid[2]}, db[3] = {rb[0] - p->box_mid[0], rb[1] - p->box_mid[1], rb[2] - p->box_mid[2]};
        la[k] = hdot(da, p->box_axis[k]), lb[k] = hdot(db, p->box_axis[k]);
    }
    f32 lo = 0.f, hi = 1.f, best = 0.f;
#define HANG_D2(t) ({ f32 s_ = 0.f; for (int k_ = 0; k_ < 3; k_++) { const f32 x_ = fabsf(la[k_] + (lb[k_] - la[k_]) * (t)) - p->box_half[k_]; if (x_ > 0.f) s_ += x_ * x_; } s_; })
    for (int i = 0; i < 18; i++) { /* (its distance along the axis has one valley) */
        const f32 x = lo + (hi - lo) / 3.f, y = hi - (hi - lo) / 3.f, dx = HANG_D2(x), dy = HANG_D2(y);
        if (dx <= dy) hi = y;
        if (dy <= dx) lo = x;
    }
#undef HANG_D2
    best = (lo + hi) * 0.5f;
    f32 d2 = 0.f, l[3], n[3] = {0.f, 0.f, 0.f};
    for (int k = 0; k < 3; k++) {
        l[k] = la[k] + (lb[k] - la[k]) * best;
        q[k] = l[k] > p->box_half[k] ? p->box_half[k] : l[k] < -p->box_half[k] ? -p->box_half[k] : l[k];
        n[k] = l[k] - q[k], d2 += n[k] * n[k];
    }
    f32 d = sqrtf(d2);
    if (d > 1e-3f) for (int k = 0; k < 3; k++) n[k] /= d;
    else { /* within it: out through the nearest side */
        int s = 0;
        for (int k = 1; k < 3; k++) if (p->box_half[k] - fabsf(l[k]) < p->box_half[s] - fabsf(l[s])) s = k;
        d = fabsf(l[s]) - p->box_half[s];
        n[s] = l[s] < 0.f ? -1.f : 1.f, q[s] = n[s] * p->box_half[s];
    }
    f32 w[3];
    for (int r = 0; r < 3; r++) {
        c[r] = p->box_mid[r], w[r] = 0.f;
        for (int k = 0; k < 3; k++) c[r] += p->box_axis[k][r] * q[k], w[r] += p->box_axis[k][r] * n[k];
    }
    osk_m34_point(g->m[part], c, at);
    hturn(g->m[part], w, out);
    return d;
}
static void hang_sound(Hang *g, u32 part, const f32 at[3], f32 hard) {
    if (g->hush > 0.f || hard < 0.15f) return;
    f32 p[3];
    osk_m34_point(g->world, at, p);
    g->hush = 0.5f;
    osk_strike_object(g->p[part].material, osk_strike_plain(0), p, hard > 1.f ? 1.f : hard);
}

typedef struct HangChar { f32 a[3], b[3], v[3], r; } HangChar; /* a capsule in the model's space, where it is at the end of the frame */
static u32 hang_chars(const Hang *g, const HangRef *r, HangChar *c, int *player) {
    u32 n = 0;
    *player = 0;
    for (u32 i = 0; i < M.nch && n < HANG_CHARS; i++) {
        const OskPhysChar *h = &M.ch[i];
        const f32 dx = h->feet[0] - r->c[0], dy = h->feet[1] - r->c[1], rr = r->r * 1.6f + h->radius + 40.f;
        if (dx * dx + dy * dy > rr * rr || h->feet[2] > r->c[2] + r->r * 1.6f + 40.f || h->feet[2] + h->height < r->c[2] - r->r * 1.6f - 40.f) continue;
        const f32 lo = h->radius < h->height * 0.5f ? h->radius : h->height * 0.5f;
        const f32 a[3] = {h->feet[0], h->feet[1], h->feet[2] + lo}, b[3] = {h->feet[0], h->feet[1], h->feet[2] + h->height - lo};
        hinto(g->world, a, g->k, c[n].a), hinto(g->world, b, g->k, c[n].b), hback(g->world, h->vel, g->k, c[n].v);
        c[n].r = h->radius / g->k;
        if (i == 0) *player = 1;
        n++;
    }
    return n;
}
static void hang_step(Hang *g, const HangRef *r, f32 dt) {
    HangChar c[HANG_CHARS];
    int player;
    const u32 nc = hang_chars(g, r, c, &player);
    f32 at[3], out[3], inv[KES_HANG_PARTS][KES_HANG_PARTS], q[KES_HANG_PARTS], down[3];
    const f32 g0[3] = {0.f, 0.f, -HANG_GRAVITY};
    hback(g->world, g0, g->k, down);
    g->hush -= dt;
    if (!g->swings) {
        for (u32 i = 0; i < nc && !g->swings; i++)
            for (u32 p = 0; p < g->n && !g->swings; p++) g->swings = hang_far(g, p, c[i].a, c[i].b, at, out) < c[i].r;
        if (!g->swings) return;
        g->quiet = 0.f;
    }
    u32 steps = 1u + (u32)(dt / HANG_STEP);
    if (steps > 16u) steps = 16u;
    const f32 h = dt / (f32)steps;
    f32 most = 0.f;
    HangTouch loud = {0};
    for (u32 s = 0; s < steps; s++) {
        const f32 ago = dt - h * (f32)(s + 1u);
        hang_mass(g, inv);
        hang_forces(g, down, q);
        for (u32 i = 0; i < g->n; i++)
            for (u32 k = 0; k < g->n; k++) g->om[i] += inv[i][k] * (q[k] - g->own[k]) * h;
        for (u32 i = 0; i < g->n; i++) if (g->p[i].parent >= 0) g->om[i] *= 1.f - 0.6f * h; /* links rub on each other */
        HangTouch t[HANG_TOUCHES];
        u32 nt = 0;
        for (u32 i = 0; i < nc; i++) {
            const f32 a[3] = {c[i].a[0] - c[i].v[0] * ago, c[i].a[1] - c[i].v[1] * ago, c[i].a[2] - c[i].v[2] * ago};
            const f32 b[3] = {c[i].b[0] - c[i].v[0] * ago, c[i].b[1] - c[i].v[1] * ago, c[i].b[2] - c[i].v[2] * ago};
            for (u32 p = 0; p < g->n && nt < HANG_TOUCHES; p++) {
                const f32 deep = c[i].r - hang_far(g, p, a, b, at, out);
                if (deep <= 0.f) continue;
                HangTouch *x = &t[nt++];
                x->part = p, x->sum = 0.f;
                for (int k = 0; k < 3; k++) x->at[k] = at[k], x->dir[k] = -out[k];
                x->v = hdot(c[i].v, x->dir) + fminf(deep * 20.f, 250.f);
            }
        }
        for (int turn = 0; turn < 4; turn++) {
            for (u32 i = 0; i < nt; i++) {
                f32 j[KES_HANG_PARTS], jm[KES_HANG_PARTS], v = 0.f;
                const f32 k = hang_push(g, (const f32(*)[KES_HANG_PARTS])inv, t[i].part, t[i].at, t[i].dir, j, jm);
                if (k < 1e-7f) continue;
                for (u32 a = 0; a < g->n; a++) v += j[a] * g->om[a];
                if (!turn && t[i].v - v > most) most = t[i].v - v, loud = t[i];
                f32 to = t[i].sum + (t[i].v - v) / k;
                to = to < 0.f ? 0.f : to > HANG_STRONG * h ? HANG_STRONG * h : to;
                for (u32 a = 0; a < g->n; a++) g->om[a] += jm[a] * (to - t[i].sum);
                t[i].sum = to;
            }
            for (u32 i = 0; i < g->n; i++) { /* the end of its way */
                const f32 to = g->th[i] + g->om[i] * h, end = to > g->p[i].hi ? g->p[i].hi : to < g->p[i].lo ? g->p[i].lo : to;
                if (to == end) continue;
                const f32 want = (end - g->th[i]) / h - (turn ? 0.f : 0.3f * g->om[i]), l = (want - g->om[i]) / (inv[i][i] > 1e-12f ? inv[i][i] : 1e-12f);
                for (u32 a = 0; a < g->n; a++) g->om[a] += inv[a][i] * l;
            }
            for (u32 i = 0; i < g->n; i++) { /* and the beam, for a chain, whose hinges turn the same way */
                f32 j[KES_HANG_PARTS] = {0}, jm[KES_HANG_PARTS], th = 0.f, om = 0.f, k = 0.f;
                if (g->p[i].parent < 0) continue;
                for (s32 a = (s32)i; a >= 0; a = g->p[a].parent) {
                    const f32 same = hdot(g->p[a].axis, g->p[i].axis);
                    if (fabsf(same) > 0.9f) j[a] = same < 0.f ? -1.f : 1.f;
                    th += j[a] * g->th[a], om += j[a] * g->om[a];
                }
                const f32 to = th + om * h, end = to > HANG_ROUND ? HANG_ROUND : to < -HANG_ROUND ? -HANG_ROUND : to;
                if (to == end) continue;
                for (u32 a = 0; a < g->n; a++) {
                    jm[a] = 0.f;
                    for (u32 b = 0; b < g->n; b++) jm[a] += inv[a][b] * j[b];
                    k += jm[a] * j[a];
                }
                const f32 want = fabsf(th) > HANG_ROUND ? (end - th) * 8.f : (end - th) / h - (turn ? 0.f : 0.2f * om);
                if (k > 1e-12f && (want - om) * th < 0.f) for (u32 a = 0; a < g->n; a++) g->om[a] += jm[a] * (want - om) / k;
            }
            hang_slow(g);
        }
        for (u32 i = 0; i < g->n; i++) {
            g->th[i] += g->om[i] * h;
            g->th[i] = g->th[i] > g->p[i].hi ? g->p[i].hi : g->th[i] < g->p[i].lo ? g->p[i].lo : g->th[i];
        }
        hang_pose(g);
    }
    if (most > 40.f) hang_sound(g, loud.part, loud.at, most / 400.f);
    if (player) { /* what did not give way stops him */
        f32 way[3] = {0.f, 0.f, 0.f};
        for (int turn = 0; turn < 3; turn++) {
            f32 deepest = 0.05f, by[3] = {0.f, 0.f, 0.f};
            const f32 a[3] = {c[0].a[0] + way[0], c[0].a[1] + way[1], c[0].a[2] + way[2]}, b[3] = {c[0].b[0] + way[0], c[0].b[1] + way[1], c[0].b[2] + way[2]};
            for (u32 p = 0; p < g->n; p++) {
                const f32 deep = c[0].r - hang_far(g, p, a, b, at, out);
                if (deep > deepest) deepest = deep, memcpy(by, out, sizeof by);
            }
            if (deepest <= 0.05f) break;
            for (int k = 0; k < 3; k++) way[k] += by[k] * deepest;
        }
        f32 w[3];
        hturn(g->world, way, w);
        for (int k = 0; k < 3; k++) HG.shove[k] += w[k];
    }
    /* it comes to rest: the last of a swing, which Havok cuts off too */
    f32 far = 0.f, fast = 0.f;
    for (u32 i = 0; i < g->n; i++) far = fmaxf(far, fabsf(g->th[i])), fast = fmaxf(fast, fabsf(g->om[i]));
    if (far < 0.05f && fast < 0.25f) {
        const f32 k = expf(-1.5f * dt);
        for (u32 i = 0; i < g->n; i++) g->om[i] *= k;
    }
    g->quiet = far < 0.004f && fast < 0.02f ? g->quiet + dt : 0.f;
    if (g->quiet > 0.4f) {
        memset(g->th, 0, sizeof g->th), memset(g->om, 0, sizeof g->om);
        hang_pose(g);
        g->swings = 0;
    }
}

/* ---- which of them are in play */
static Hang *hang_find(u32 ref) {
    for (u32 i = 0; i < HG.nlive; i++) if (HG.live[i].ref == ref) return &HG.live[i];
    return NULL;
}
static const HangRef *hang_ref(u32 ref) {
    for (u32 i = 0; i < HG.nref; i++) if (HG.ref[i].ref == ref) return &HG.ref[i];
    return NULL;
}
static void hang_drop(u32 i) {
    osk_world_prop_clear(HG.live[i].ref);
    HG.live[i] = HG.live[--HG.nlive];
}
static void hang_at(Hang *g, const HangRef *r) { /* as it hangs at rest */
    memset(g, 0, sizeof *g);
    g->ref = r->ref, g->p = &HG.parts[r->h->first], g->n = r->h->count;
    memcpy(g->world, r->world, sizeof g->world);
    g->k = sqrtf(r->world[0] * r->world[0] + r->world[4] * r->world[4] + r->world[8] * r->world[8]);
    const f32 g0[3] = {0.f, 0.f, -HANG_GRAVITY};
    f32 down[3];
    hang_pose(g);
    hback(g->world, g0, g->k, down);
    hang_forces(g, down, g->own);
}
static Hang *hang_wake(const HangRef *r) {
    Hang *g = hang_find(r->ref);
    if (g) return g;
    if (HG.nlive == HANG_LIVE) {
        u32 i = 0;
        while (i < HG.nlive && HG.live[i].swings) i++;
        if (i == HG.nlive) return NULL;
        hang_drop(i);
    }
    if (osk_world_prop_play(r->ref, KES_HANG_SEQ, NULL, 1.f, 0) != OSK_PROP_PLAY_TRACK) return NULL;
    g = &HG.live[HG.nlive++];
    hang_at(g, r);
    return g;
}
static void hang_clear(void) {
    while (HG.nlive) hang_drop(HG.nlive - 1u);
}
static void hang_close(void) {
    hang_clear();
    for (u32 i = 0; i < HG.models; i++) free(HG.clip[i]);
    free(HG.mem);
    memset(&HG, 0, sizeof HG);
}
static void hang_cell(int event, const OskWorldCell *c) {
    if (!HG.mem) return;
    u32 w = 0;
    for (u32 i = 0; i < HG.nref; i++) {
        if (HG.ref[i].cell != c->id) { HG.ref[w++] = HG.ref[i]; continue; }
        for (u32 k = 0; k < HG.nlive; k++) if (HG.live[k].ref == HG.ref[i].ref) { hang_drop(k); break; }
    }
    HG.nref = w;
    if (event != OSK_WORLD_CELL_READY) return;
    for (u32 m = 0; m < c->mesh_count; m++) {
        const KesHang *h = hang_model(c->mesh_keys[m]);
        for (u32 i = 0; h && i < c->ref_count && HG.nref < HANG_REFS; i++) {
            const OskCellRef *r = &c->refs[i];
            if (r->mesh_index != m || !r->form_id || r->flags & OSK_REFF_MARKER) continue;
            HangRef *o = &HG.ref[HG.nref++];
            o->cell = c->id, o->idx = i, o->ref = r->form_id, o->h = h;
            memcpy(o->world, r->world, sizeof o->world), memcpy(o->c, r->sphere, sizeof o->c), o->r = r->sphere[3];
        }
    }
}
static void hang_frame(f32 dt, const f32 player[3]) {
    HG.shove[0] = HG.shove[1] = HG.shove[2] = 0.f;
    if (!HG.nref || !player) return;
    if (HG.frame++ % 8u == 0u) {
        HG.near = 0;
        for (u32 i = 0; i < HG.nref; i++) {
            const HangRef *r = &HG.ref[i];
            const f32 d[3] = {r->c[0] - player[0], r->c[1] - player[1], r->c[2] - player[2]}, l = sqrtf(hdot(d, d));
            HG.near += l < NEAR_RADIUS;
            Hang *g = hang_find(r->ref);
            const int on = osk_world_ref_enabled(r->cell, r->idx);
            if (!g && on && l < HANG_NEAR) hang_wake(r);
            if (g && (!on || (!g->swings && l > HANG_NEAR + 200.f))) hang_drop((u32)(g - HG.live));
        }
    }
    if (dt <= 0.f) return;
    for (u32 i = 0; i < HG.nlive; i++) {
        const HangRef *r = hang_ref(HG.live[i].ref);
        if (r) hang_step(&HG.live[i], r, dt > 0.1f ? 0.1f : dt);
    }
}
int kes_hang_sample(u32 ref, u32 part, f32 m[12]) { /* world_prop_anim.c asks where a part is */
    const Hang *g = hang_find(ref);
    static const f32 one[12] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f};
    memcpy(m, g && g->swings && part < g->n ? g->m[part] : one, sizeof one);
    return g && g->swings;
}
int kes_hang_shoves(f32 pos[3], f32 vel[3]) { /* the player, after app_phys_frame */
    const f32 l = sqrtf(hdot(HG.shove, HG.shove));
    if (l < 0.02f) return 0;
    const f32 k = l > 12.f ? 12.f / l : 1.f;
    f32 v = 0.f;
    for (int a = 0; a < 3; a++) pos[a] += HG.shove[a] * k, v += vel[a] * HG.shove[a] / l;
    if (l > 1.f && v < 0.f) for (int a = 0; a < 3; a++) vel[a] -= HG.shove[a] / l * v;
    HG.shove[0] = HG.shove[1] = HG.shove[2] = 0.f;
    return 1;
}

/* ---- what strikes it */
static void hang_struck(Hang *g, u32 part, const f32 *at, const f32 J[3]) { /* J kg * unit/s, both in the world; at NULL: its middle */
    f32 p[3], d[3], j[KES_HANG_PARTS], jm[KES_HANG_PARTS], inv[KES_HANG_PARTS][KES_HANG_PARTS];
    hback(g->world, J, g->k, d);
    const f32 l = sqrtf(hdot(d, d));
    if (!(l > 0.f)) return;
    for (int k = 0; k < 3; k++) d[k] /= l;
    if (at) hinto(g->world, at, g->k, p);
    else memcpy(p, g->cm[part], sizeof p);
    hang_mass(g, inv);
    hang_push(g, (const f32(*)[KES_HANG_PARTS])inv, part, p, d, j, jm);
    for (u32 i = 0; i < g->n; i++) g->om[i] += jm[i] * l;
    hang_slow(g);
    g->swings = 1, g->quiet = 0.f;
}
/* The part nearest to the way from `at` to `to`, no further from it than `reach`; NULL none. */
static Hang *hang_near(const f32 at[3], const f32 to[3], f32 reach, u32 *part, f32 where[3]) {
    const HangRef *who = NULL;
    f32 best = reach;
    for (u32 i = 0; i < HG.nref; i++) {
        const HangRef *r = &HG.ref[i];
        const f32 d[3] = {r->c[0] - at[0], r->c[1] - at[1], r->c[2] - at[2]}, e[3] = {to[0] - at[0], to[1] - at[1], to[2] - at[2]}, far = r->r * 1.6f + reach + sqrtf(hdot(e, e));
        if (hdot(d, d) > far * far || !osk_world_ref_enabled(r->cell, r->idx)) continue;
        Hang rest;
        const Hang *g = hang_find(r->ref);
        if (!g) hang_at(&rest, r), g = &rest;
        f32 p[3], t[3], q[3], out[3];
        hinto(g->world, at, g->k, p), hinto(g->world, to, g->k, t);
        for (u32 k = 0; k < g->n; k++) {
            const f32 l = hang_far(g, k, p, t, q, out) * g->k;
            if (l < best) best = l, who = r, *part = k, osk_m34_point(g->world, q, where);
        }
    }
    return who ? hang_wake(who) : NULL;
}
static int hang_blow(const f32 at[3], const f32 dir[3], f32 force, f32 reach, int whole) {
    u32 part = 0;
    f32 there[3];
    Hang *g = HG.nref && force > 0.f ? hang_near(at, at, reach, &part, there) : NULL;
    if (!g) return 0;
    const f32 k = osk_phys_gameplay_impulse(force, (u8)g->p[part].layer, g->p[part].mass, whole);
    hang_struck(g, part, whole ? NULL : at, (const f32[3]){dir[0] * k, dir[1] * k, dir[2] * k});
    return 1;
}
static int hang_hit(const f32 at[3], const f32 vel[3], f32 reach) {
    u32 part = 0;
    f32 there[3];
    Hang *g = HG.nref ? hang_near(at, at, fminf(reach, 24.f), &part, there) : NULL;
    if (!g) return 0;
    const f32 mass = fmaxf(0.1f, g->p[part].mass), k = mass * fminf(0.6f, 0.35f * sqrtf(2.f / mass)); /* (as app_phys_hit) */
    hang_struck(g, part, at, (const f32[3]){vel[0] * k, vel[1] * k, vel[2] * k});
    return 1;
}
/* All of it that an explosion or a shout reaches: `to` gives the push on a part whose middle is at p, 0 = it does not. */
static u32 hang_all(int (*to)(const f32 p[3], f32 r, u32 layer, f32 mass, f32 J[3], const void *), const void *what) {
    u32 hit = 0;
    for (u32 i = 0; i < HG.nref; i++) {
        const HangRef *r = &HG.ref[i];
        if (!osk_world_ref_enabled(r->cell, r->idx)) continue;
        Hang rest, *g = hang_find(r->ref);
        if (!g) hang_at(&rest, r);
        const Hang *is = g ? g : &rest;
        const u32 n = is->n;
        for (u32 k = 0; k < n; k++) {
            f32 p[3], J[3];
            osk_m34_point(is->world, is->cm[k], p);
            if (!to(p, sqrtf(hdot(is->p[k].box_half, is->p[k].box_half)) * is->k, is->p[k].layer, is->p[k].mass, J, what)) continue;
            if (!g && !(g = hang_wake(r))) break;
            is = g;
            hang_struck(g, k, NULL, J);
            hit++;
        }
    }
    return hit;
}
typedef struct HangBlast { const f32 *c; f32 radius, force; } HangBlast;
static int hang_blast_to(const f32 p[3], f32 r, u32 layer, f32 mass, f32 J[3], const void *what) {
    const HangBlast *b = (const HangBlast *)what;
    const f32 d[3] = {p[0] - b->c[0], p[1] - b->c[1], p[2] - b->c[2]}, l = sqrtf(hdot(d, d));
    if (l > b->radius + r || l < 1e-3f) return 0;
    const f32 k = fminf(8000.f, osk_phys_gameplay_impulse(b->force, (u8)layer, mass, 0)) / l;
    for (int a = 0; a < 3; a++) J[a] = d[a] * k;
    return 1;
}
typedef struct HangWave { const f32 *from, *dir; f32 near, far, half, force; } HangWave;
static int hang_wave_to(const f32 p[3], f32 r, u32 layer, f32 mass, f32 J[3], const void *what) { /* (as app_phys_wave) */
    const HangWave *w = (const HangWave *)what;
    const f32 d[3] = {p[0] - w->from[0], p[1] - w->from[1], p[2] - w->from[2]}, l = sqrtf(hdot(d, d));
    if (l <= w->near || l > w->far + r || l < 1.f) return 0;
    if (hdot(d, w->dir) / l < cosf(fminf(w->half + asinf(r < l ? r / l : 1.f), 3.1f))) return 0;
    const f32 n = sqrtf(hdot(p, p)), c = n > 1.f ? hdot(d, p) / (l * n) : 0.f, off = acosf(c < -1.f ? -1.f : c > 1.f ? 1.f : c) * 57.29578f;
    const f32 k = osk_phys_gameplay_impulse(((off < 90.f ? 90.f - off : 0.f) + 0.5f) * w->force, (u8)layer, mass, 0) / l;
    for (int a = 0; a < 3; a++) J[a] = d[a] * k;
    return 1;
}

/* The first of them a ray meets (an arrow's way, a blow's). */
int kes_hang_ray(const f32 from[3], const f32 dir[3], f32 len, u32 *owner, f32 *dist, f32 at[3], f32 normal[3]) {
    f32 best = len;
    int found = 0;
    for (u32 i = 0; i < HG.nref; i++) {
        const HangRef *r = &HG.ref[i];
        const f32 d[3] = {r->c[0] - from[0], r->c[1] - from[1], r->c[2] - from[2]}, rr = r->r * 1.6f;
        const f32 t = fmaxf(0.f, fminf(best, hdot(d, dir))), e[3] = {d[0] - dir[0] * t, d[1] - dir[1] * t, d[2] - dir[2] * t};
        if (hdot(e, e) > rr * rr || !osk_world_ref_enabled(r->cell, r->idx)) continue;
        Hang rest;
        const Hang *g = hang_find(r->ref);
        if (!g) hang_at(&rest, r), g = &rest;
        f32 o[3], v[3];
        hinto(g->world, from, g->k, o), hback(g->world, dir, g->k, v);
        for (u32 k = 0; k < g->n; k++) {
            const KesHangPart *p = &g->p[k];
            f32 a[3], b[3], in = -1e9f, out = 1e9f, s = 0.f;
            int side = -1;
            hinto(g->m[k], o, 1.f, a), hback(g->m[k], v, 1.f, b);
            for (int c = 0; c < 3; c++) a[c] -= p->box_mid[c];
            for (int c = 0; c < 3 && in <= out; c++) {
                const f32 x = hdot(a, p->box_axis[c]), y = hdot(b, p->box_axis[c]);
                if (fabsf(y) < 1e-7f) { if (fabsf(x) > p->box_half[c]) in = 1e9f, out = -1e9f; continue; }
                const f32 t0 = (-(y > 0.f ? 1.f : -1.f) * p->box_half[c] - x) / y, t1 = ((y > 0.f ? 1.f : -1.f) * p->box_half[c] - x) / y;
                if (t0 > in) in = t0, side = c, s = y > 0.f ? -1.f : 1.f;
                if (t1 < out) out = t1;
            }
            if (side < 0 || in > out || in < 0.f || in >= best) continue;
            f32 n[3] = {p->box_axis[side][0] * s, p->box_axis[side][1] * s, p->box_axis[side][2] * s}, m[3];
            hturn(g->m[k], n, m), hturn(g->world, m, n);
            for (int c = 0; c < 3; c++) at[c] = from[c] + dir[c] * in, normal[c] = n[c] / g->k;
            best = *dist = in, *owner = r->cell << 16 | r->idx, found = 1;
            HG.last.ref = r->ref, HG.last.part = k;
        }
    }
    return found;
}
u32 kes_hang_material(u32 owner) { /* Havok's name for what it is made of, 0 = nothing that hangs */
    for (u32 i = 0; i < HG.nref; i++) if ((HG.ref[i].cell << 16 | HG.ref[i].idx) == owner) return HG.parts[HG.ref[i].h->first + HG.ref[i].h->count - 1u].material;
    return 0;
}
/* An arrow stays in the board and swings with it: what it is in (0 nothing), and its place and way there. */
u32 kes_hang_holds(const f32 pos[3], const f32 dir[3], u32 owner, u32 *part, f32 at[3], f32 way[3]) {
    const HangRef *r = HG.last.ref ? hang_ref(HG.last.ref) : NULL;
    const Hang *g = r && (r->cell << 16 | r->idx) == owner ? hang_find(r->ref) : NULL;
    if (!g) return 0;
    f32 p[3], d[3];
    *part = HG.last.part;
    hinto(g->world, pos, g->k, p), hback(g->world, dir, g->k, d);
    hinto(g->m[*part], p, 1.f, at), hback(g->m[*part], d, 1.f, way);
    return r->ref;
}
void kes_hang_carries(u32 ref, u32 part, const f32 at[3], const f32 way[3], f32 pos[3], f32 dir[3]) {
    const HangRef *r = hang_ref(ref);
    if (!r || part >= r->h->count) return;
    const Hang *g = hang_find(ref);
    f32 p[3], d[3];
    if (g) osk_m34_point(g->m[part], at, p), hturn(g->m[part], way, d);
    else memcpy(p, at, sizeof p), memcpy(d, way, sizeof d);
    osk_m34_point(r->world, p, pos), hturn(r->world, d, dir);
    const f32 l = sqrtf(hdot(dir, dir));
    for (int k = 0; k < 3 && l > 1e-4f; k++) dir[k] /= l;
}
/* A blow goes along the view (dir of unit length): does it knock something that hangs? */
int kes_hang_knock(const f32 eye[3], const f32 dir[3], f32 reach, f32 speed) {
    u32 part = 0;
    f32 at[3], q[3];
    const f32 end[3] = {eye[0] + dir[0] * reach, eye[1] + dir[1] * reach, eye[2] + dir[2] * reach};
    Hang *g = HG.nref ? hang_near(eye, end, 24.f, &part, at) : NULL;
    if (!g) return 0;
    const f32 mass = fmaxf(0.1f, g->p[part].mass), k = speed * mass * fminf(0.6f, 0.35f * sqrtf(2.f / mass));
    hang_struck(g, part, at, (const f32[3]){dir[0] * k, dir[1] * k, dir[2] * k});
    hinto(g->world, at, g->k, q);
    hang_sound(g, part, q, 0.7f);
    return 1;
}

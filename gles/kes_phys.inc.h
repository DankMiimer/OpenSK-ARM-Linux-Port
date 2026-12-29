/* Included by the changed copy of game/physics.c. In Skyrim a loose thing is stopped by people who stand still, too, and hides what is
 * behind it: a bucket put over a shopkeeper's head stays there, and he sees nothing. Upstream has bodies only shoved by who walks. */
void kes_phys_heads(const f32 (*ball)[4], u32 n);           /* where people's heads and chests are this frame: middle, radius */
int kes_phys_hides(const f32 from[3], const f32 to[3]);     /* is something loose between the two? */

#define KES_HEADS 24u
static f32 s_kes_ball[KES_HEADS][4];
static u32 s_kes_balls;
static f32 s_kes_on[OSK_PHYS_SLOTS][4]; /* the ball a body lies on: where it was, 1 */
void kes_phys_heads(const f32 (*ball)[4], u32 n) {
    s_kes_balls = n < KES_HEADS ? n : KES_HEADS;
    if (s_kes_balls) memcpy(s_kes_ball, ball, s_kes_balls * sizeof s_kes_ball[0]);
    for (u32 i = 0; i < OSK_PHYS_SLOTS; i++) { /* what went to rest on somebody falls when he goes */
        if (s_kes_on[i][3] == 0.f || (P.b[i].used && P.b[i].awake)) continue;
        int still = 0;
        for (u32 k = 0; k < s_kes_balls && !still; k++) {
            const f32 d[3] = {s_kes_ball[k][0] - s_kes_on[i][0], s_kes_ball[k][1] - s_kes_on[i][1], s_kes_ball[k][2] - s_kes_on[i][2]};
            still = dot3(d, d) < 1.5f * 1.5f;
        }
        if (still) continue;
        s_kes_on[i][3] = 0.f;
        if (P.b[i].used && !P.b[i].keyframed) wake(&P.b[i]);
    }
}
static void kes_heads_push(f32 dt, f32 h) { /* each as a ball that nothing moves */
    static Body a;
    for (u32 k = 0; k < s_kes_balls; k++) {
        const f32 *c = s_kes_ball[k];
        a.used = a.sphere = a.nc = a.keyframed = 1;
        a.q[3] = a.pq[3] = a.scale = 1.f;
        a.r = a.rr = c[3], a.fric = 0.6f;
        memcpy(a.x, c, sizeof a.x), memcpy(a.px, c, sizeof a.px);
        for (u32 i = 0; i < OSK_PHYS_SLOTS; i++) {
            Body *b = &P.b[i];
            if (!b->used || !b->awake || b->hold || b->keyframed || b->sphere || !b->def || !layers_collide(OSK_PHYS_LAYER_CLUTTER, b->layer)) continue;
            const f32 d[3] = {b->x[0] - c[0], b->x[1] - c[1], b->x[2] - c[2]}, rr = b->r + c[3];
            if (dot3(d, d) >= rr * rr) continue;
            const f32 x[3] = {b->x[0], b->x[1], b->x[2]};
            pair(&a, b, dt, h);
            if (b->x[0] != x[0] || b->x[1] != x[1] || b->x[2] != x[2]) memcpy(s_kes_on[i], c, 12), s_kes_on[i][3] = 1.f;
        }
    }
}

/* Does the way from a to b (object space) go into the hull from outside? */
static int kes_hull_hit(const f32 *pl, u32 n, const f32 a[3], const f32 b[3]) {
    f32 in = -1.f, out = 1.f;
    for (u32 j = 0; j < n; j++, pl += 4) {
        const f32 da = dot3(pl, a) - pl[3], db = dot3(pl, b) - pl[3];
        if (da > 0.f && db > 0.f) return 0;
        if (da > 0.f) { const f32 t = da / (da - db); if (t > in) in = t; }
        else if (db > 0.f) { const f32 t = da / (da - db); if (t < out) out = t; }
    }
    return in >= 0.f && in < out;
}
int kes_phys_hides(const f32 from[3], const f32 to[3]) {
    const f32 d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, dd = dot3(d, d);
    if (dd < 1.f) return 0;
    for (u32 i = 0; i < OSK_PHYS_SLOTS; i++) {
        const Body *b = &P.b[i];
        if (!b->used || b->sphere || !b->def || b->layer == OSK_PHYS_LAYER_NONCOLLIDABLE || b->layer == OSK_PHYS_LAYER_DEBRIS_SMALL) continue;
        const f32 m[3] = {b->x[0] - from[0], b->x[1] - from[1], b->x[2] - from[2]};
        f32 t = dot3(m, d) / dd;
        t = t < 0.f ? 0.f : t > 1.f ? 1.f : t;
        const f32 e[3] = {m[0] - d[0] * t, m[1] - d[1] * t, m[2] - d[2] * t};
        if (dot3(e, e) > b->r * b->r) continue;
        f32 R[9], l[2][3];
        q_to_mat(b->q, R);
        for (int k = 0; k < 2; k++) { /* into its object space, as in pair() */
            const f32 *p = k ? to : from, rel[3] = {p[0] - b->x[0], p[1] - b->x[1], p[2] - b->x[2]};
            f32 li[3];
            mtv(R, rel, li);
            mv(b->rot, li, l[k]);
            for (int a = 0; a < 3; a++) l[k][a] = l[k][a] / b->scale + b->com[a];
        }
        const f32 *pl = P.planes + b->def->plane_first * 4u;
        const u32 n = b->def->plane_count;
        if (b->def->pieces <= 1) {
            if (kes_hull_hit(pl, n, l[0], l[1])) return 1;
        } else for (u32 g = 0; g < n;) {
            const u32 cnt = (u32)pl[g * 4u + 3u];
            if (!cnt || g + 1u + cnt > n) break;
            if (kes_hull_hit(pl + (g + 1u) * 4u, cnt, l[0], l[1])) return 1;
            g += 1u + cnt;
        }
    }
    return 0;
}

/* How far a point (object space) is from the hull, at least; below 0 inside. */
static f32 kes_hull_far(const f32 *pl, u32 n, const f32 p[3]) {
    f32 far = -1e9f;
    for (u32 j = 0; j < n; j++, pl += 4) far = fmaxf(far, dot3(pl, p) - pl[3]);
    return far;
}
int kes_phys_touches(u32 h, const f32 lo[3], const f32 hi[3], f32 r) { /* does it touch the capsule? (kes_things.inc.h) */
    const Body *b = body_of(h);
    if (!b || !b->def) return 0;
    if (b->sphere) return 1;
    f32 R[9];
    q_to_mat(b->q, R);
    const f32 *pl = P.planes + b->def->plane_first * 4u;
    const u32 n = b->def->plane_count;
    for (int k = 0; k <= 8; k++) {
        f32 rel[3], li[3], l[3];
        for (int a = 0; a < 3; a++) rel[a] = lo[a] + (hi[a] - lo[a]) * 0.125f * (f32)k - b->x[a];
        mtv(R, rel, li);
        mv(b->rot, li, l);
        for (int a = 0; a < 3; a++) l[a] = l[a] / b->scale + b->com[a];
        if (b->def->pieces <= 1) {
            if (kes_hull_far(pl, n, l) * b->scale < r) return 1;
        } else for (u32 g = 0; g < n;) {
            const u32 cnt = (u32)pl[g * 4u + 3u];
            if (!cnt || g + 1u + cnt > n) break;
            if (kes_hull_far(pl + (g + 1u) * 4u, cnt, l) * b->scale < r) return 1;
            g += 1u + cnt;
        }
    }
    return 0;
}
int kes_phys_free(u32 h, u32 *layer) { /* kes_things.inc.h */
    const Body *b = body_of(h);
    if (b) *layer = b->layer;
    return b && !b->keyframed && P.pull.h != h && b->layer != OSK_PHYS_LAYER_NONCOLLIDABLE;
}
void kes_phys_ground(const f32 ball[4], int wakes) { /* something solid went there: what lies on it does not go by the triangles it remembers */
    for (u32 i = 0; i < OSK_PHYS_SLOTS; i++) {
        Body *b = &P.b[i];
        if (!b->used || b->keyframed) continue;
        const f32 d[3] = {b->x[0] - ball[0], b->x[1] - ball[1], b->x[2] - ball[2]}, r = b->r + ball[3] + 8.f;
        if (dot3(d, d) > r * r) continue;
        if (b->cache >= 0 && P.cache[b->cache].owner == handle_of(b)) P.cache[b->cache].owner = 0;
        b->cage = 0;
        if (wakes) wake(b);
    }
}

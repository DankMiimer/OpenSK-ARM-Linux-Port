/* Included by the changed copy of game/physics.c: what else the port asks of loose things. */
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

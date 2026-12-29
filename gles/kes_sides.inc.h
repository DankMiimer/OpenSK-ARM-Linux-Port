/* actor/actor.c, before furn_use_for: the side somebody takes a seat from, and leaves it to: of those that are open the nearest with
 * room to stand. It was always the front, and who got up from a table stood in it. */
/* How long he keeps it: a while (fSandboxDurationBase, 0.2 hours of the game's = 36 s, by fSandboxDurationMultFurniture, 3); on his round
 * as long as the point says, at its end for good. */
static f32 kes_sits_for(Actor *a) {
    if (!a->q_dir && a->kes_pack && a->kes_at) return a->kes_end ? 1e6f : a->kes_stay > 4.f ? a->kes_stay : 4.f;
    return 72.f + 72.f * rng_f(&a->rng);
}
static struct { const Actor *a; const OskCollisionWorld *col; } s_side;
static struct { u32 ref; f32 at; u8 marker, full; } s_side_seen[64]; /* what stands round a seat, looked up at most twice a minute */
static const struct { u16 open; f32 right, ahead; } kSide[3] = {{OSK_FURN_ENTRY_FRONT, 0.f, 1.f}, {OSK_FURN_ENTRY_LEFT, -1.f, 0.f}, {OSK_FURN_ENTRY_RIGHT, 1.f, 0.f}};

static int kes_side_full(const OskNavFurn *f, const OskNavMarker *m, int side) {
    const f32 c = cosf(m->heading), s = sinf(m->heading), x = kSide[side].right * c + kSide[side].ahead * s, y = -kSide[side].right * s + kSide[side].ahead * c;
    for (int k = 1; k <= 3; k++) {
        const f32 o[3] = {m->pos[0] + x * 20.f * (f32)k, m->pos[1] + y * 20.f * (f32)k, f->pos[2] + 110.f}, down[3] = {0.f, 0.f, -1.f};
        OskRayHit h;
        if (!osk_collision_raycast(s_side.col, o, down, 90.f, &h) || h.terrain) continue;
        const OskWorldCell *wc = osk_world_cell(h.owner >> 16);
        const u32 i = h.owner & 0xffffu;
        if (!(wc && i < wc->ref_count && wc->refs[i].form_id == f->ref)) return 1; /* (the seat itself is not in the way) */
    }
    return 0;
}
static u16 kes_side(const OskNavFurn *f, const OskNavMarker *m) {
    const u16 all = m->entry & (OSK_FURN_ENTRY_FRONT | OSK_FURN_ENTRY_LEFT | OSK_FURN_ENTRY_RIGHT);
    if ((f->kind != OSK_FURN_CHAIR && f->kind != OSK_FURN_BENCH) || !(f->flags & OSK_FURNF_NIF_MARKERS) || !(all & (all - 1u))) return m->entry;
    const u8 place = (u8)(s32)(m->pos[0] * 7.f + m->pos[1] * 13.f);
    const u32 slot = (f->ref * 2654435761u >> 16 ^ place) & 63u;
    if (s_side.col && (s_side_seen[slot].ref != f->ref || s_side_seen[slot].marker != place || fabsf(G.clock - s_side_seen[slot].at) > 30.f)) {
        u8 full = 0;
        for (int k = 0; k < 3; k++) if (all & kSide[k].open && kes_side_full(f, m, k)) full |= (u8)kSide[k].open;
        s_side_seen[slot].ref = f->ref, s_side_seen[slot].marker = place, s_side_seen[slot].full = full, s_side_seen[slot].at = G.clock;
    }
    const u16 full = s_side_seen[slot].ref == f->ref && s_side_seen[slot].marker == place ? s_side_seen[slot].full : 0;
    const f32 c = cosf(m->heading), s = sinf(m->heading);
    f32 best = 1e30f;
    u16 to = m->entry;
    for (int k = 0; k < 3; k++) {
        if (!(all & kSide[k].open)) continue;
        const f32 x = m->pos[0] + 50.f * (kSide[k].right * c + kSide[k].ahead * s), y = m->pos[1] + 50.f * (-kSide[k].right * s + kSide[k].ahead * c);
        const f32 far = (s_side.a ? hypotf(s_side.a->pos[0] - x, s_side.a->pos[1] - y) : 0.f) + (full & kSide[k].open ? 1e6f : 0.f);
        if (far < best) best = far, to = kSide[k].open;
    }
    return to;
}
/* actor/actor.c, after furn_pick and pick_wander: the round of who is on his own day's business: guards, sentries, bandits, a troll before
 * its cave. Most of them have no hours, so the converter gave them no schedule and they strolled about where they were put; now they walk
 * it from point to point and stay at each as long as it says, and a round of one point is a post. */
static u32 kes_round_pack(Actor *a, f32 dt) {
    if (a->entry >= 0) {
        const OskSimActor *sm = a->proc == OSK_PROC_PATROL ? sim_of(a) : NULL;
        const OskRecSchedEntry *e = sm ? osk_sched_entry(&G.sched, sm->row, (u32)a->entry) : NULL;
        return e ? e->package : 0;
    }
    if ((a->kes_ask -= dt) > 0.f) return a->kes_pack;
    a->kes_ask = 4.f + rng_f(&a->rng);
    return kes_own_round(a->ref_id, a->npc_id, G.hour);
}
static int kes_round(Actor *a, const OskCollisionWorld *col, f32 dt, f32 *turn) {
    const AnimSet *S = &G.sets[a->set];
    if (a->q_dir || S->flying || !G.nav_ok) return 0;
    const u32 pack = kes_round_pack(a, dt);
    if (a->kes_pack != pack) a->kes_pack = pack, a->kes_at = 0, a->kes_lost = a->kes_tries = a->kes_end = 0;
    if (!pack) return 0;
    if (a->kes_lost > 4) return 0; /* (no round, or no way along it: about its start, as before) */
    if (!a->kes_at || a->kes_tries > 2 || (!a->kes_end && a->kes_been > a->kes_stay)) { /* the next point */
        f32 o[6];
        u32 where[2];
        if (a->kes_tries > 2) a->kes_lost++;
        const u32 to = kes_round_next(a->ref_id, pack, a->kes_at, a->pos, o, where);
        if (!to || (G.loc.cell ? where[1] != G.loc.cell : where[1] || where[0] != G.loc.world) || (o[5] == 1.f && !S->furn)) {
            if (!a->kes_at || a->kes_tries > 2 || to) { a->kes_lost = 9; return 0; }
            a->kes_end = 1; /* its last: here he stays */
        } else {
            memcpy(a->kes_to, o, sizeof a->kes_to);
            a->kes_h = o[3], a->kes_stay = o[4], a->kes_kind = (u8)o[5], a->kes_at = to;
        }
        a->kes_tries = a->kes_used = 0, a->kes_been = 0.f;
    }
    const f32 d = hypotf(a->kes_to[0] - a->pos[0], a->kes_to[1] - a->pos[1]);
    if (d > (a->kes_been > 0.f ? 160.f : 60.f)) {
        a->kes_tries++, a->kes_been = 0.f;
        memcpy(a->home, a->kes_to, sizeof a->home);
        a->hidden_t = a->blocked_t = 0.f;
        a->mode = MODE_WALK;
        move_to(a, a->kes_to[0], a->kes_to[1], a->kes_to[2]);
        return 1;
    }
    if (a->kes_kind == 1 && !a->kes_used) { /* a wall to lean on, a chair */
        if (furn_pick(a, a->kes_to, 300.f, ~0u, a->kes_at, col)) { a->kes_used = 1, a->kes_been = a->kes_stay + 0.1f; return 1; }
        if (!G.furn_waits) a->kes_used = 1;
    }
    a->kes_been += dt, a->kes_tries = 0, a->kes_lost = 0;
    if (a->kes_kind) *turn = turn_by(a, wrap_pi(a->kes_h - a->heading), S->turn_rate, dt);
    return 1;
}
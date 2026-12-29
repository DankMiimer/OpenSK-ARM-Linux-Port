/* The end of quest/quest_ai.c. */
/* A spell a script or a package has somebody cast lasts as long as its record says (EFIT), not always OSK_Q_FX_SECONDS: a spriggan
 * called wolves for a minute and was out of its own faction after ten seconds, so they turned on it. 0 = that default. */
static f32 kes_spell_lasts(OskQuestSys *qs, u32 spell, u32 mgef) {
    OskRecSpel s;
    u32 e[4 * 8];
    if (!qs->cb.form_row || !qs->cb.form_list || !qs->cb.form_row(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), spell, &s, sizeof s)) return 0.f;
    const u32 n = qs->cb.form_list(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), s.effects, 4, e, 8);
    for (u32 i = 0; i < n; i++) if (e[4 * i] == mgef) return (f32)e[4 * i + 3];
    return 0.f;
}

/* ---- where a quest has somebody (kes_places.inc.h) ---- */
#include <osk/packages.h>
f32 kes_point_stay(u32 ref);
const char *kes_marker_pose(u32 marker);
/* A patrol stays at each point as long as the point says. It went from one to the next without a stop, Sigrid through her house for
 * as long as the guests talked, and every guard with a round that a quest gives him. */
static int kes_stays(OskQuestSys *qs, AiActor *a, f32 dt) {
    AiProcAux *ax = ai_aux(qs, a);
    if (!ax || !a->node || a->mount || a->mounted || is_rider(qs, a->ref)) return 0;
    if (ax->kes_at != a->node) {
        const OskRecAiRef *r = qs->t.aref ? (const OskRecAiRef *)osk_rec_find(qs->t.aref, a->node) : NULL;
        ax->kes_at = a->node, ax->kes_stay = kes_point_stay(a->node), ax->kes_been = 0.f;
        if (ax->kes_stay > 0.f && r && r->flags & OSK_AREF_F_FURNITURE) ax->kes_stay += 4.f; /* (to sit down and get up) */
    }
    if (ax->kes_been >= ax->kes_stay) return 0;
    ax->kes_been += dt;
    a->moving = a->walking = 0;
    return 1;
}
static int kes_staying(const OskQuestSys *qs, const AiActor *a) {
    const AiProcAux *ax = a->proc == OSK_AIPROC_PATROL && a->node ? ai_aux(qs, a) : NULL;
    return ax && ax->kes_at == a->node && ax->kes_been > 0.f && ax->kes_been < ax->kes_stay;
}
/* ... on it, facing its way; in it, if it is furniture. */
static void kes_stay_dir(const OskQuestSys *qs, const AiActor *a, OskQuestAiDirective *d) {
    if (!kes_staying(qs, a)) return;
    const OskRecAiRef *r = qs->t.aref ? (const OskRecAiRef *)osk_rec_find(qs->t.aref, a->node) : NULL;
    f32 at[3], rot[3];
    if (r && r->flags & OSK_AREF_F_FURNITURE) { d->kind = OSK_QAI_DIR_USE, d->proc = OSK_AIPROC_SIT, d->target = a->node; return; }
    if (!((r && r->flags & OSK_AREF_F_IDLE_MARKER) || osk_q_ref_base(qs, a->node) == 0x34u) || !osk_q_ref_loc(qs, a->node, at, rot, NULL, NULL)) return;
    d->exact = d->faces = 1;
    d->heading = rot[2];
}
/* ... doing what the marker is for. */
static int kes_pose(const OskQuestSys *qs, const AiActor *a, f32 pos[3], f32 rot[3], u64 *clip) {
    Spot me;
    if (!kes_staying(qs, a) || qs->talking == a->ref || !live_pos((OskQuestSys *)qs, a->ref, &me)) return 0;
    const AiProcAux *ax = ai_aux(qs, a);
    const char *name = ax->kes_been > 0.7f && ax->kes_stay - ax->kes_been > 0.5f ? kes_marker_pose(osk_q_ref_base(qs, a->node)) : NULL;
    const OskRecNpc *n = name ? osk_q_traits_npc((OskQuestSys *)qs, a->ref) : NULL;
    if (!n || !osk_q_npc_has_keyword(qs, n, 0x00013794u) /* ActorTypeNPC */ || !osk_q_ref_loc(qs, a->node, pos, rot, NULL, NULL)) return 0;
    if (dist2d(me.pos, pos) > 40.f || fabsf(me.pos[2] - pos[2]) > 60.f) return 0;
    char path[96];
    pos[2] = me.pos[2]; /* (the marker hangs a little over the floor, or lies in it) */
    snprintf(path, sizeof path, "meshes/actors/character/animations/%s.hkx", name);
    *clip = osk_path_key(path);
    return 1;
}
/* Who is on the screen finds his own way about the place a package gives him, and a seat there: picked here, it was a spot in the
 * wall as often as not, and whoever had sat down was called up again after a few seconds. */
static int kes_roams_himself(AiActor *a, const AiProcAux *ax) {
    if (!a->live || !ax->has_anchor) return 0;
    memcpy(a->goal, ax->anchor, sizeof a->goal);
    a->goal_world = ax->anchor_world, a->goal_cell = ax->anchor_cell;
    a->kind = OSK_QAI_DIR_HOLD;
    return 1;
}
u32 kes_ai_roams(const OskQuestSys *qs, u32 ref) {
    const AiActor *a = qs ? ai_find((OskQuestSys *)qs, ref) : NULL;
    if (!a || !a->pkg) return 0;
    return a->proc == OSK_AIPROC_SANDBOX ? OSK_PROC_SANDBOX : a->proc == OSK_AIPROC_WANDER ? OSK_PROC_WANDER : a->proc == OSK_AIPROC_EAT ? OSK_PROC_EAT
         : a->proc == OSK_AIPROC_SLEEP ? OSK_PROC_SLEEP : 0;
}u32 kes_ai_round(OskQuestSys *qs, u32 ref, u32 pack, u32 node, const f32 at[3], f32 o[6], u32 where[2]) {
    static AiActor w;
    memset(&w, 0, sizeof w);
    w.ref = ref, w.pkg = pack;
    const OskRecPkai *p = pkai_of(qs, pack);
    u32 i = 0;
    while (p && i < p->leaves.count && leaves_of(qs, p)[i].proc != OSK_AIPROC_PATROL) i++;
    if (!p || i >= p->leaves.count) return 0;
    w.leaf = (u8)i;
    Spot s;
    u32 to = node ? linked_ref(qs, node, 0) : 0;
    if (!to || to == node || !ref_spot(qs, to, &s)) to = !node || patrol_says(qs, &w, PATROL_REPEATS) ? patrol_start(qs, &w, &s) : 0;
    if (!to || to == node || to == ref || is_actor(qs, to)) return 0;
    if (!node) { /* he is somewhere along it already */
        const u32 start = to;
        f32 best = 1e30f;
        for (u32 k = 0, n = start; k < 64 && n && ref_spot(qs, n, &s); k++) {
            const f32 d = dist2d(at, s.pos) + fabsf(at[2] - s.pos[2]);
            if (d < best) best = d, to = n;
            if ((n = linked_ref(qs, n, 0)) == start) break;
        }
    }
    f32 rot[3];
    if (!osk_q_ref_loc(qs, to, o, rot, &where[0], &where[1])) return 0;
    const OskRecAiRef *r = qs->t.aref ? (const OskRecAiRef *)osk_rec_find(qs->t.aref, to) : NULL;
    o[3] = rot[2], o[4] = kes_point_stay(to);
    o[5] = r && r->flags & OSK_AREF_F_FURNITURE ? 1.f : (r && r->flags & OSK_AREF_F_IDLE_MARKER) || osk_q_ref_base(qs, to) == 0x34u ? 2.f : 0.f;
    return to;
}
u32 kes_ai_own_round(OskQuestSys *qs, u32 ref, u32 npc, f32 hour) {
    const u32 ids[2] = {osk_q_ref_base(qs, ref), npc}; /* (who is placed by a list has the packages of the placed one first) */
    for (int k = 0; k < 2 && qs->t.npkg; k++) {
        const OskRecList *l = ids[k] && (!k || ids[1] != ids[0]) ? (const OskRecList *)osk_rec_find(qs->t.npkg, ids[k]) : NULL;
        const u32 *e = l ? osk_rec_list(qs->t.npkg, *l, 1) : NULL;
        for (u32 i = 0; e && i < l->count; i++) {
            const OskRecPkai *p = pkai_of(qs, e[i]);
            if (!p || osk_quest_package_conditions(qs, e[i], ref) != 1) continue;
            const f32 since = p->hour < 0 ? 0.f : fmodf(hour - (f32)p->hour - (p->minute > 0 ? (f32)p->minute / 60.f : 0.f) + 48.f, 24.f) * 60.f;
            if (p->hour >= 0 && since >= (p->duration > 0 ? (f32)p->duration : 60.f)) continue;
            return p->leaves.count && leaves_of(qs, p)[0].proc == OSK_AIPROC_PATROL ? e[i] : 0;
        }
    }
    return 0;
}

/* How good a friend of the player's an owner is, or the best of a household (kes_say.inc.h): 0 none .. 4. */
int kes_owner_rank(OskQuestSys *qs, u32 owner) {
    static struct { u32 owner; u8 n; u32 base[HOURS_WHO], ref[HOURS_WHO]; } known[24]; /* (who they are takes a look through all people) */
    static u32 next;
    u32 k = 0;
    if (!qs || !owner) return 0;
    while (k < OSK_ARRAY_COUNT(known) && known[k].owner != owner) k++;
    if (k == OSK_ARRAY_COUNT(known)) {
        k = next++ % OSK_ARRAY_COUNT(known);
        memset(&known[k], 0, sizeof known[k]);
        known[k].owner = owner;
        hours_people(qs, owner, known[k].base, known[k].ref, &known[k].n);
    }
    int best = 0;
    if (known[k].n == HOURS_WHO) return 0; /* no household: a town, a guild */
    for (u32 i = 0; i < known[k].n; i++) {
        const u32 who = known[k].ref[i] ? known[k].ref[i] : known[k].base[i];
        const int rank = known[k].ref[i] && osk_q_ref_dead(qs, who) ? 0 : osk_quest_player_rank(qs, who);
        if (rank > best) best = rank;
    }
    return best;
}

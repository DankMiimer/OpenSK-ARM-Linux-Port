/* The end of app/app.c: what people say to what goes on about them, the player's own voice, the law among friends, somebody else's
 * house after hours, the guards who come for a wanted player, and who is walked into makes room. The game has lines for all of this
 * (DIAL subtypes); the engine asked for few of them, and for four by names the game does not have. */
int kes_bark_on(u32 speaker, u32 subtype, int now, u32 on); /* dialogue.c: osk_dialogue_bark, about somebody else than the player */
int kes_owner_rank(OskQuestSys *qs, u32 owner);             /* kes_rules_ai.inc.h */
int kes_send(u32 ref, const f32 to[3], int speed, f32 radius, int still); /* kes_actor.inc.h */
void kes_unsend(u32 ref);
extern void (*kes_on_body)(u32 finder, u32 body);           /* quest_live.c */
int kes_knocked(void);                                      /* app_physics.c: something loose moves that the player walked into */
#define KS_REMARK_S 20.f   /* fCommentOnPlayerActionsTimer */
#define KS_KNOCKS_S 40.f   /* fCommentOnPlayerKnockingThings */
#define KS_SEEN 1500.f     /* as far as the engine has a crime seen */
#define KS_WARN_S 10.f     /* [ASSUMED] between the warnings to one who stays: the engine's 20 s in all */
#define KS_PURSUE_S 8.f    /* [ASSUMED] out of a guard's sight as long: he gives up */
enum { KS_ASIDE = 4 };
static struct {
    f32 clock, own_at, breath_at, sprint, dive;      /* his own voice */
    f32 remark_at, knock_at, lock_at, look_at, pick; /* others about what he does */
    u32 action;
    f32 action_t;
    u8 dying, zoom, carries;
    f32 fight_t, fight[3];                           /* a fight somewhere about: when it was last seen, and where */
    struct { u32 ref; f32 until; } aside[KS_ASIDE];
    u32 guard;                                       /* who comes for him */
    f32 guard_look, guard_say, guard_lost, guard_at[3];
} KS;
/* The place he is in, when it is somebody's: is it shut now, and who has told him. */
static struct {
    u32 cell, door[8], n;
    u8 was_open, stayed, told, let_be, done;
    f32 look;
} KH;

static int kes_lets_be(u32 ref) { /* a friend, or who goes with him: such a one does not report him, and says so (the topics ..NC) */
    OskQuestSys *qs = osk_quest_app_sys();
    return qs && ref && (osk_quest_is_teammate(qs, ref) || osk_quest_player_rank(qs, ref) > 0);
}
static int kes_about(u32 i) { /* somebody at peace, awake, in no scene */
    const u32 ref = CB.cap_ref[i];
    const OskCombatant *c = osk_combatant_get(ref);
    OskQuestSys *qs = osk_quest_app_sys();
    OskActorState as;
    if (!c || !qs || c->flags & (OSK_CBT_F_DEAD | OSK_CBT_F_HOSTILE | OSK_CBT_F_IN_COMBAT) || c->foe) return 0;
    if (!osk_quest_is_person(qs, ref) || osk_quest_actor_in_scene(qs, ref) || osk_quest_actor_bleeding(qs, ref)) return 0;
    return !(osk_actors_get_loaded(ref, &as) && as.rests == 2);
}
static int kes_sees(u32 i) { /* he knows where the player is, and nothing is between them */
    u32 ref = CB.cap_ref[i];
    const f32 eye[3] = {CB.caps[i].feet[0], CB.caps[i].feet[1], CB.caps[i].feet[2] + CB.caps[i].height * 0.85f};
    const f32 peye[3] = {A.player.pos[0], A.player.pos[1], A.player.pos[2] + 96.f};
    return app_detects_player(ref) && kes_los((void *)&ref, eye, peye);
}
/* What he is about can wait: his package has him stand, wander or walk his round, not ride, lie bound or the like. */
static int kes_can_go(u32 ref) {
    OskQuestAiDirective q;
    if (!osk_quest_ai_directive(osk_quest_app_sys(), ref, &q)) return 1;
    return !(q.rides || q.tied || q.fly || q.perch || q.ignores || q.sneaks);
}
static int kes_busy(u32 ref) { /* he is on his way out of the player's, or after him: his package comes later */
    for (u32 k = 0; k < KS_ASIDE; k++) if (KS.aside[k].ref == ref) return 1;
    return ref == KS.guard;
}
static f32 kes_off(u32 i, const f32 from[3]) {
    const f32 dx = CB.caps[i].feet[0] - from[0], dy = CB.caps[i].feet[1] - from[1], dz = CB.caps[i].feet[2] - from[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}
/* The nearest of those about who see it say something of what the player does, `most` of them. */
static u32 kes_remark(u32 what, f32 reach, u32 most, int now) {
    u32 done[4], n = 0, said = 0;
    if (cb_quiet() || CB.pc.dead || osk_dialogue_active()) return 0;
    if (most > 4u) most = 4u;
    while (n < most) {
        f32 best = reach;
        int at = -1;
        for (u32 i = 0; i < CB.cap_n; i++) {
            const f32 d = kes_off(i, A.player.pos);
            int had = d >= best;
            for (u32 k = 0; k < n; k++) had |= done[k] == CB.cap_ref[i];
            if (!had && kes_about(i) && (now || !osk_dialogue_speaking(CB.cap_ref[i])) && kes_sees(i)) best = d, at = (int)i;
        }
        if (at < 0) break;
        done[n++] = CB.cap_ref[at];
        said += osk_dialogue_bark(CB.cap_ref[at], what, now) != 0;
    }
    return said;
}
static void kes_comment(u32 what, f32 reach, u32 most) { /* not twice within fCommentOnPlayerActionsTimer, nor in a fight */
    if (CB.clock < KS.remark_at || CB.pc.hostiles_engaged > 0) return;
    if (kes_remark(what, reach, most, 0)) KS.remark_at = CB.clock + KS_REMARK_S;
}

/* ---- the player's own voice */
static int kes_own(u32 what, f32 rest) {
    if (beast_on() || cb_quiet()) return 0;
    if (!osk_dialogue_bark(0x14u, what, 1)) return 0;
    if (KS.own_at < CB.clock + rest) KS.own_at = CB.clock + rest;
    return 1;
}
static void kes_struck(f32 damage, int blocked) { /* a blow or an arrow */
    if ((damage <= 0.f && !blocked) || CB.pc.dead || CB.clock < KS.own_at) return;
    kes_own(blocked ? OSK_FOURCC('B', 'L', 'O', 'C') : OSK_FOURCC('H', 'I', 'T', '_'), 0.6f + 0.8f * cb_rand());
}
static void kes_own_voice(f32 dt) {
    const u32 a = CB.pc.action;
    const int begun = a != KS.action || CB.pc.action_t < KS.action_t;
    const int armed = CB.weapon_form != 0;
    KS.action = a, KS.action_t = CB.pc.action_t;
    if (CB.pc.dead) {
        if (KS.dying && osk_dialogue_bark(0x14u, OSK_FOURCC('D', 'E', 'T', 'H'), 1)) KS.dying = 0;
        return;
    }
    KS.dying = 1;
    if (begun) switch (a) {
        case OSK_BODY_ACT_POWER: kes_own(OSK_FOURCC('P', 'O', 'A', 'T'), 0.8f); /* fallthrough */
        case OSK_BODY_ACT_ATTACK_R: case OSK_BODY_ACT_ATTACK_L: if (armed) kes_comment(OSK_FOURCC('S', 'W', 'M', 'W'), 400.f, 1); break;
        case OSK_BODY_ACT_BASH: case OSK_BODY_ACT_BASH_POWER: kes_own(OSK_FOURCC('B', 'A', 'S', 'H'), 0.8f); break;
        case OSK_BODY_ACT_BOW_LOOSE: kes_comment(OSK_FOURCC('F', 'I', 'W', 'E'), 600.f, 1); break;
        default: break;
    }
    if ((CB.pc.eagle_zoom != 0) != KS.zoom) KS.zoom = CB.pc.eagle_zoom != 0, kes_own(KS.zoom ? OSK_FOURCC('E', 'N', 'B', 'Z') : OSK_FOURCC('E', 'X', 'B', 'Z'), 0.f);
    /* he breathes hard as he runs, the harder the less he has left; and when he has none */
    if (A.player.sprinting && !s_mount.active && !beast_on()) {
        KS.sprint += dt;
        if (KS.sprint > 1.f && CB.clock >= KS.breath_at && !osk_dialogue_speaking(0x14u) && osk_dialogue_bark(0x14u, OSK_FOURCC('B', 'R', 'E', 'A'), 0)) KS.breath_at = CB.clock + 0.5f;
    } else if (KS.sprint > 0.f) {
        if (KS.sprint > 1.f && osk_av_fraction(&CB.pc.av, OSK_AV_STAMINA) < 0.05f) kes_own(OSK_FOURCC('O', 'U', 'T', 'B'), 0.f);
        KS.sprint = 0.f;
    }
    if (A.player.underwater) KS.dive += dt;
    else {
        if (KS.dive > 5.f && !A.player.waterbreathing) kes_own(OSK_FOURCC('L', 'W', 'B', 'S'), 0.f); /* [ASSUMED] fActorLeaveWaterBreathTimer */
        KS.dive = 0.f;
    }
}

/* ---- fights: who strikes hard, who catches a blow, who looks on */
static u32 kes_swing(u32 ref) { /* what goes with the blow somebody strikes */
    OskActorCombatInfo ci;
    if (!osk_actors_combat_info(ref, &ci)) return OSK_FOURCC('A', 'T', 'C', 'K');
    return ci.tactic == OSK_TACTIC_POWER_ATTACK ? OSK_FOURCC('P', 'O', 'A', 'T') : ci.tactic == OSK_TACTIC_BASH ? OSK_FOURCC('B', 'A', 'S', 'H') : OSK_FOURCC('A', 'T', 'C', 'K');
}
static u32 kes_idle_word(u32 i) { /* with a fight in sight nobody talks of the weather */
    const OskCombatant *c = osk_combatant_get(CB.cap_ref[i]);
    const int looks_on = KS.fight_t > 0.f && CB.clock - KS.fight_t < 4.f && c && !(c->flags & OSK_CBT_F_HOSTILE) && kes_off(i, KS.fight) < KS_SEEN &&
                         osk_quest_app_sys() && osk_quest_is_person(osk_quest_app_sys(), CB.cap_ref[i]);
    return looks_on ? OSK_FOURCC('O', 'B', 'C', 'O') : OSK_FOURCC('I', 'D', 'L', 'E');
}
static void kes_fights(void) {
    if (!CB.cap_n) return;
    const u32 i = CB.frame % CB.cap_n;
    const OskCombatant *c = osk_combatant_get(CB.cap_ref[i]);
    if (!c || c->flags & OSK_CBT_F_DEAD || !((c->flags & OSK_CBT_F_IN_COMBAT && !c->searches) || c->foe)) return;
    if (KS.fight_t <= 0.f || CB.clock - KS.fight_t > 10.f)
        for (u32 k = 0; k < CB.cap_n; k++) {
            OskCombatant *w = kes_about(k) ? osk_combatant_get(CB.cap_ref[k]) : NULL;
            if (w && w->chat_at > CB.clock + 6.f) w->chat_at = CB.clock + 1.f + 5.f * cb_rand();
        }
    KS.fight_t = CB.clock, memcpy(KS.fight, CB.caps[i].feet, sizeof KS.fight);
}
static void kes_bleeds(void) { /* down, and not dead: they moan (fCombatDialogueBleedOut..ElapsedTime) */
    for (u32 i = 0; i < BL.n; i++) {
        OskCombatant *c = osk_combatant_get(BL.ref[i]);
        if (c && CB.clock >= c->shout_at && osk_dialogue_bark(BL.ref[i], OSK_FOURCC('B', 'L', 'E', 'D'), 0)) c->shout_at = CB.clock + 4.f + 5.f * cb_rand();
    }
}
static void kes_spares(OskCombatant *c) { /* the player put his weapon away, and one who fought him lets it go */
    if (osk_dialogue_bark(c->ref_id, OSK_FOURCC('A', 'C', 'Y', 'I'), 1)) c->fought = 0, c->chat_at = CB.clock + 10.f;
}
static void kes_falls(u32 victim) { /* one of theirs is killed beside those who fight on */
    OskQuestSys *qs = osk_quest_app_sys();
    const int v = cb_cap(victim);
    int at = -1;
    f32 best = 1200.f;
    for (u32 i = 0; qs && v >= 0 && i < CB.cap_n; i++) {
        const u32 ref = CB.cap_ref[i];
        const OskCombatant *c = osk_combatant_get(ref);
        if (ref == victim || !c || c->flags & OSK_CBT_F_DEAD || !(c->flags & OSK_CBT_F_IN_COMBAT || c->foe) || !osk_quest_is_person(qs, ref)) continue;
        const f32 d = kes_off(i, CB.caps[v].feet);
        if (d < best && osk_quest_reaction(qs, ref, victim) >= 2) best = d, at = (int)i;
    }
    if (at >= 0) kes_bark_on(CB.cap_ref[at], OSK_FOURCC('D', 'F', 'D', 'A'), 1, victim);
}
static void kes_body_found(u32 finder, u32 body) { kes_bark_on(finder, OSK_FOURCC('N', 'O', 'T', 'I'), 0, body); }

/* ---- the law among friends */
/* A friend's things up to a value are as good as the player's (iFavorFriendValue, Confidant, Ally, Lover); so is his bed. */
static int kes_owner(u32 owner) { /* how good a friend the owner is, or any of the house */
    static struct { u32 owner, frame; int rank; } was;
    if (!owner || !osk_quest_app_sys()) return 0;
    if (was.owner != owner || CB.frame - was.frame > 120u) was.owner = owner, was.frame = CB.frame, was.rank = kes_owner_rank(osk_quest_app_sys(), owner);
    return was.rank;
}
static int kes_gift(u32 owner, u32 form) {
    static const s32 most[5] = {0, 25, 50, 100, 500};
    const int rank = kes_owner(owner);
    OskItemInfo it;
    if (rank <= 0) return 0;
    memset(&it, 0, sizeof it);
    osk_items_get(form, &it);
    return it.value <= most[rank > 4 ? 4 : rank];
}
int kes_free_in(u32 container, u32 form) { return kes_gift(owner_of(container, DR.interior ? DR.interior_cell : 0), form); }
static int kes_free_here(const OskWorldItemTarget *t) {
    OskRecFurn fu;
    if (t->type == OSK_WTARGET_ITEM) return kes_gift(owner_of(t->ref, t->cell), t->base);
    return t->type == OSK_WTARGET_USE && ui_row("UFRN", t->base, &fu, sizeof fu) && fu.sleep && kes_owner(owner_of(t->ref, t->cell)) > 0;
}
static int kes_bed_free(u32 ref) { return kes_owner(owner_of(ref, DR.interior ? DR.interior_cell : 0)) > 0; }

/* What is said to a crime: by whom it was done to, and by two of those who see it, a friend's word of it if they are friends. */
static void kes_crime_words(OskCrimeKind kind, u32 victim) {
    static const struct { u8 kind; u32 says, friend; } kWords[] = {
        {OSK_CRIME_THEFT, OSK_FOURCC('S', 'T', 'E', 'A'), OSK_FOURCC('S', 'T', 'F', 'N')},
        {OSK_CRIME_HORSE_THEFT, OSK_FOURCC('S', 'T', 'E', 'A'), OSK_FOURCC('S', 'T', 'F', 'N')},
        {OSK_CRIME_PICKPOCKET, OSK_FOURCC('P', 'I', 'C', 'C'), OSK_FOURCC('P', 'I', 'C', 'N')},
        {OSK_CRIME_ASSAULT, OSK_FOURCC('A', 'S', 'S', 'A'), OSK_FOURCC('A', 'S', 'N', 'C')},
        {OSK_CRIME_MURDER, OSK_FOURCC('M', 'U', 'R', 'D'), OSK_FOURCC('M', 'U', 'N', 'C')},
        {OSK_CRIME_WEREWOLF_TRANSFORM, OSK_FOURCC('W', 'T', 'C', 'R'), OSK_FOURCC('W', 'T', 'C', 'R')}};
    u32 k = 0;
    while (k < OSK_ARRAY_COUNT(kWords) && kWords[k].kind != (u8)kind) k++;
    if (k == OSK_ARRAY_COUNT(kWords)) return;
    KS.remark_at = fmaxf(KS.remark_at, CB.clock + 10.f), KS.knock_at = fmaxf(KS.knock_at, CB.clock + 10.f); /* ("Watch what you're doing." is no word for a murder) */
    if (CB.guard_cd < 2.5f) CB.guard_cd = 2.5f; /* [ASSUMED] nobody is arrested in the moment he strikes: it is seen and cried out first */
    OskCombatant *v = victim ? osk_combatant_get(victim) : NULL;
    if (v && !(v->flags & OSK_CBT_F_DEAD) && osk_dialogue_bark(victim, kWords[k].says, 1)) v->shout_at = CB.clock + 2.5f, v->fought = 1, v->fight_at = CB.clock; /* (not drowned by what he says to a fight) */
    u32 done[2], n = 0;
    while (n < 2u) {
        f32 best = KS_SEEN;
        int at = -1;
        for (u32 i = 0; i < CB.cap_n; i++) {
            const u32 ref = CB.cap_ref[i];
            const f32 d = kes_off(i, A.player.pos);
            if (d < best && ref != victim && !(n && done[0] == ref) && kes_about(i) && kes_sees(i)) best = d, at = (int)i;
        }
        if (at < 0) break;
        const u32 ref = done[n++] = CB.cap_ref[at];
        kes_bark_on(ref, kes_lets_be(ref) ? kWords[k].friend : kWords[k].says, 1, victim);
    }
}
static int kes_picked_friend(u32 ref) { /* caught with the hand in a friend's pocket */
    if (!kes_lets_be(ref)) return 0;
    osk_dialogue_bark(ref, OSK_FOURCC('P', 'I', 'C', 'N'), 1);
    return 1;
}
static void kes_at_lock(u32 ref) { /* he sets about a lock that is not his */
    const OskQuestSys *qs = osk_quest_app_sys();
    const void *t = qs ? osk_quest_tables(qs)->door : NULL;
    const OskRecDoor *d = t ? (const OskRecDoor *)osk_rec_find(t, ref) : NULL;
    if (CB.clock < KS.lock_at || !(is_owned(ref, DR.interior ? DR.interior_cell : 0) || (d && d->dest_cell && is_owned(0, d->dest_cell)))) return;
    if (kes_remark(OSK_FOURCC('L', 'O', 'O', 'B'), 1000.f, 1, 1)) KS.lock_at = CB.clock + 10.f;
}
static void kes_shouted(void) { kes_comment(OSK_FOURCC('P', 'C', 'S', 'H'), 1200.f, 2); }

/* ---- what he does that is no crime */
static void kes_looks(void) {
    if (s_grab.active && !KS.carries && !s_grab.is_ragdoll && CB.clock >= KS.remark_at) kes_comment(OSK_FOURCC('Z', 'K', 'E', 'Y'), 500.f, 1);
    KS.carries = s_grab.active != 0;
    if (kes_knocked() && CB.clock >= KS.knock_at && CB.pc.hostiles_engaged == 0 && kes_remark(OSK_FOURCC('K', 'N', 'O', 'O'), 500.f, 1, 0)) KS.knock_at = CB.clock + KS_KNOCKS_S;
    if (CB.clock < KS.look_at) return;
    KS.look_at = CB.clock + 0.5f;
    if (CB.clock < KS.remark_at || CB.pc.hostiles_engaged > 0 || cb_quiet()) return;
    f32 fwd[3], eye[3] = {A.player.pos[0], A.player.pos[1], A.player.pos[2]};
    osk_camera_basis(&A.camera, fwd, NULL, NULL);
    eye[2] += osk_player_eye_height(&A.player);
    const u32 a = CB.pc.action;
    const int aims = a == OSK_BODY_ACT_BOW_DRAW || a == OSK_BODY_ACT_BOW_HOLD;
    if (!aims && !A.player.sneaking) { KS.pick = 0.f; return; }
    OskActorPick pk; /* he aims a bow at somebody, or is at his pocket and is seen */
    const u32 ref = osk_actors_pick(eye, fwd, aims ? 1000.f : 130.f, 0, &pk);
    const int i = ref ? cb_cap(ref) : -1;
    if (i < 0 || !kes_about((u32)i) || !kes_sees((u32)i)) { KS.pick = 0.f; return; }
    if ((KS.pick += 0.5f) < 1.f) return;
    KS.pick = 0.f;
    if (osk_dialogue_bark(ref, aims ? OSK_FOURCC('P', 'I', 'R', 'N') : OSK_FOURCC('P', 'I', 'C', 'T'), 0)) KS.remark_at = CB.clock + KS_REMARK_S;
}
static void kes_stands_on(void) { /* children mind it when somebody stands on the furniture */
    static f32 at;
    if (CB.clock < at && at < CB.clock + 5.f) return;
    at = CB.clock + 2.f;
    if (!A.player.grounded || CB.clock < KS.remark_at) return;
    int child = -1;
    for (u32 i = 0; i < CB.cap_n && child < 0; i++)
        if (kes_off(i, A.player.pos) < 500.f && kes_about(i) && app_law_cond(CB.cap_ref[i], OSK_CF_IS_CHILD, 1.f)) child = (int)i;
    if (child < 0) return;
    const f32 o[3] = {A.player.pos[0], A.player.pos[1], A.player.pos[2] + 20.f}, down[3] = {0.f, 0.f, -1.f};
    OskRayHit h;
    OskRecFurn fu;
    u32 base = 0;
    if (osk_collision_raycast(A.col, o, down, 50.f, &h) && hit_ref(&h, &base) && base && ui_row("UFRN", base, &fu, sizeof fu) && kes_sees((u32)child) &&
        osk_dialogue_bark(CB.cap_ref[child], OSK_FOURCC('S', 'T', 'O', 'F'), 0)) KS.remark_at = CB.clock + KS_REMARK_S;
}

/* ---- who is walked into: a word about it, and a step out of the way (IdealMoveDist 125, MinMoveDist 75, SmallWaitTimer 3) */
static int kes_room(const f32 from[3], f32 dx, f32 dy, f32 len, f32 to[3]) { /* nothing in the way there, and floor to stand on */
    const f32 dir[3] = {dx, dy, 0.f}, down[3] = {0.f, 0.f, -1.f};
    OskRayHit h;
    for (int k = 0; k < 2; k++) {
        const f32 o[3] = {from[0], from[1], from[2] + (k ? 100.f : 40.f)};
        if (osk_collision_raycast(A.col, o, dir, len + 32.f, &h)) return 0;
    }
    const f32 o[3] = {from[0] + dx * len, from[1] + dy * len, from[2] + 60.f};
    if (!osk_collision_raycast(A.col, o, down, 100.f, &h)) return 0;
    to[0] = o[0], to[1] = o[1], to[2] = o[2] - h.distance;
    return 1;
}
static void kes_bumped(u32 i, int small) {
    const u32 ref = CB.cap_ref[i];
    const f32 *p = CB.caps[i].feet;
    OskActorState as;
    if (!kes_about(i) || osk_dialogue_active() || cb_quiet()) return;
    if (small) osk_dialogue_bark(ref, OSK_FOURCC('A', 'C', 'A', 'C'), 0);
    if (!osk_actors_get_loaded(ref, &as)) return;
    osk_trace("bump", "%08x small %d: moving %d rests %d seat %x talks %d free %d", (unsigned)ref, small, as.moving, as.rests, (unsigned)as.at_furniture, as.talking, kes_can_go(ref));
    if (as.moving || as.rests || as.at_furniture || as.talking || !kes_can_go(ref)) return;
    u32 k = 0;
    while (k < KS_ASIDE && KS.aside[k].ref && KS.aside[k].ref != ref) k++;
    if (k == KS_ASIDE || KS.aside[k].ref == ref) return;
    const f32 v = sqrtf(A.player.vel[0] * A.player.vel[0] + A.player.vel[1] * A.player.vel[1]);
    if (v < 1.f) return;
    const f32 fx = A.player.vel[0] / v, fy = A.player.vel[1] / v;
    const f32 side = fx * (p[1] - A.player.pos[1]) - fy * (p[0] - A.player.pos[0]) >= 0.f ? 1.f : -1.f; /* to the side he is on already */
    const f32 way[3][2] = {{-fy * side, fx * side}, {fy * side, -fx * side}, {fx, fy}};
    f32 to[3];
    for (u32 w = 0; w < 6u; w++) {
        const f32 *d = way[w % 3u];
        if (!kes_room(p, d[0], d[1], w < 3u ? 125.f : 75.f, to)) continue;
        const int goes = kes_send(ref, to, 0, 24.f, 1);
        osk_trace("bump", "%08x steps aside %d: %.0f %.0f -> %.0f %.0f", (unsigned)ref, goes, (double)p[0], (double)p[1], (double)to[0], (double)to[1]);
        if (goes) KS.aside[k].ref = ref, KS.aside[k].until = CB.clock + 3.f;
        return;
    }
}
static void kes_aside_frame(void) {
    for (u32 k = 0; k < KS_ASIDE; k++)
        if (KS.aside[k].ref && CB.clock >= KS.aside[k].until) kes_unsend(KS.aside[k].ref), KS.aside[k].ref = 0;
}

/* ---- somebody else's house: the engine minded only who had picked its lock. It is shut when those of the house shut it
 * (osk_quest_door_hours), and who is in it then, however he came, is told to go, twice; then it is a crime. */
static void kes_house_enter(u32 cell) {
    const OskQuestSys *qs = osk_quest_app_sys();
    const void *t = qs ? osk_quest_tables(qs)->door : NULL;
    memset(&KH, 0, sizeof KH);
    KH.cell = cell;
    if (!cell || !t || !is_owned(0, cell)) return;
    const OskRecTableHeader *h = (const OskRecTableHeader *)t;
    const u32 *keys = (const u32 *)((const u8 *)t + h->keys_offset);
    const OskRecDoor *rows = (const OskRecDoor *)((const u8 *)t + h->rows_offset);
    for (u32 i = 0; i < h->count && KH.n < OSK_ARRAY_COUNT(KH.door); i++)
        if (rows[i].dest_cell == cell && !rows[i].cell) KH.door[KH.n++] = keys[i];
}
static int kes_house_shut(void) { /* 1 shut now, 0 open, -1 it has no hours */
    int hours = -1;
    for (u32 i = 0; i < KH.n && hours < 0; i++) hours = osk_quest_door_hours(osk_quest_app_sys(), KH.door[i]);
    return hours;
}
static int kes_told_to_go(void) { /* no greeting for him now, nor small talk */
    return s_trespass.t > 0.f && DR.interior && s_trespass.cell == DR.interior_cell;
}
static void kes_trespass_frame(f32 dt) {
    OskQuestSys *qs = osk_quest_app_sys();
    const u32 cell = DR.interior ? DR.interior_cell : 0;
    (void)app_trespass_frame;
    if (!qs || DR.phase != OSK_APP_TRANSITION_NONE) return;
    if (cell != KH.cell) kes_house_enter(cell);
    if (!cell) { s_trespass.t = 0.f; return; }
    if ((KH.look -= dt) <= 0.f && KH.n) {
        const int shut = kes_house_shut();
        KH.look = 2.f;
        if (shut == 0) {
            KH.was_open = 1, KH.done = 0;
            if (s_trespass.cell == cell) s_trespass.cell = 0, s_trespass.t = 0.f;
        } else if (shut == 1 && s_trespass.cell != cell && !KH.done && is_owned(0, cell)) {
            s_trespass.cell = cell, s_trespass.t = 0.f;
            KH.stayed = KH.was_open, KH.told = 0;
        }
    }
    if (s_trespass.cell != cell) return;
    if (s_trespass.t > 0.f) s_trespass.t += dt;
    if ((CB.frame % 30u) != 0 || cb_quiet() || osk_dialogue_active() || (s_trespass.t > 0.f && s_trespass.t < KS_WARN_S * (f32)KH.told)) return;
    int by = -1;
    f32 best = KS_SEEN;
    for (u32 i = 0; i < CB.cap_n; i++) {
        const f32 d = kes_off(i, A.player.pos);
        if (d < best && kes_about(i) && kes_sees(i)) best = d, by = (int)i;
    }
    if (by < 0) return;
    const u32 ref = CB.cap_ref[by];
    if (kes_owner(owner_of(0, cell)) > 0 || kes_lets_be(ref)) { /* a friend's house, or it is a friend who sees him */
        if (!KH.let_be) KH.let_be = 1, osk_dialogue_bark(ref, OSK_FOURCC('T', 'R', 'A', 'N'), 0);
        return;
    }
    osk_quest_trespass_warned(qs, ref, 0x14u); /* (the lines go by how often) */
    osk_dialogue_bark(ref, !KH.told && KH.stayed ? OSK_FOURCC('T', 'I', 'T', 'G') : OSK_FOURCC('T', 'R', 'E', 'S'), 1);
    OSK_LOGI("crime: %08x tells the player to leave (%u)", (unsigned)ref, KH.told + 1u);
    if (KH.told < 2u) {
        if (!KH.told) osk_ui_notice("You're not supposed to be in here."), s_trespass.t = 0.001f;
        KH.told++;
        return;
    }
    app_crime_trespass(ref);
    s_trespass.cell = 0, KH.done = 1, KH.told = 0;
}

/* ---- the guards: they stopped a wanted player who walked up to them, and let him go by. Who sees him calls out and comes. */
static void kes_guard_off(void) {
    if (KS.guard) kes_unsend(KS.guard);
    KS.guard = 0;
}
static void kes_guard_frame(f32 dt) {
    const OskHold hold = app_current_hold();
    OskQuestSys *qs = osk_quest_app_sys();
    const OskGuardReaction ga = qs ? osk_crime_guard_check(&s_crime, hold) : OSK_GUARD_IGNORE;
    if (ga == OSK_GUARD_IGNORE || CB.guard_cd > 0.f || CB.pc.dead || osk_dialogue_active() || s_arrest.guard || cb_quiet() || s_no_report ||
        DR.phase != OSK_APP_TRANSITION_NONE || (app_in_jail() && !s_jail.escaping)) { kes_guard_off(); return; }
    if ((KS.guard_look -= dt) > 0.f) return;
    KS.guard_look = 0.25f;
    if (!KS.guard) {
        f32 best = KS_SEEN;
        int at = -1;
        for (u32 i = 0; i < CB.cap_n; i++) {
            const f32 d = kes_off(i, A.player.pos);
            if (d < best && kes_about(i) && app_is_guard(CB.cap_ref[i], CB.caps[i].id, hold) && kes_can_go(CB.cap_ref[i]) && kes_sees(i)) best = d, at = (int)i;
        }
        if (at < 0) return;
        if (ga == OSK_GUARD_ATTACK) {
            OskCombatant *c = osk_combatant_get(CB.cap_ref[at]);
            if (c) cb_angers(c);
            return;
        }
        KS.guard = CB.cap_ref[at], KS.guard_lost = 0.f, KS.guard_say = 0.f;
        memcpy(KS.guard_at, A.player.pos, sizeof KS.guard_at);
        OSK_LOGI("crime: guard %08x comes for the player, %.0f away", (unsigned)KS.guard, (double)best);
    }
    const int i = cb_cap(KS.guard);
    if (i < 0 || !kes_about((u32)i) || ga == OSK_GUARD_ATTACK || !kes_can_go(KS.guard) || kes_off((u32)i, A.player.pos) > 3000.f) { kes_guard_off(); return; }
    if (kes_sees((u32)i)) KS.guard_lost = 0.f, memcpy(KS.guard_at, A.player.pos, sizeof KS.guard_at);
    else if ((KS.guard_lost += 0.25f) > KS_PURSUE_S) { kes_guard_off(); return; }
    if (!kes_send(KS.guard, KS.guard_at, 2, 100.f, 1)) { KS.guard = 0, KS.guard_look = 5.f; return; }
    if (CB.clock >= KS.guard_say && osk_dialogue_bark(KS.guard, OSK_FOURCC('P', 'U', 'R', 'S'), 1)) KS.guard_say = CB.clock + 6.f + 3.f * cb_rand();
}

static void kes_say_frame(f32 dt) {
    if (CB.clock < KS.clock) memset(&KS, 0, sizeof KS), memset(&KH, 0, sizeof KH); /* another game */
    KS.clock = CB.clock;
    kes_on_body = kes_body_found;
    kes_own_voice(dt);
    kes_aside_frame();
    kes_trespass_frame(dt);
    kes_guard_frame(dt);
    if (CB.pc.dead || osk_dialogue_active()) return;
    kes_fights();
    kes_bleeds();
    kes_looks();
    kes_stands_on();
}

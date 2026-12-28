/* The end of app/app.c: who is here, for the abilities of creatures and for SetScale (kes_rules.inc.h). */
void kes_abilities(OskQuestSys *qs, const u32 *ref, const u32 *npc, const u8 *how, u32 n);
f32 kes_script_scale(const OskQuestSys *qs, u32 ref);
void kes_racks(OskQuestSys *qs, int (*gone)(u32 ref));
void kes_racks_mend(OskQuestSys *qs, u32 (*rack_at)(const f32 pos[3], int (*is)(u32 base)));
void kes_racks_fresh(void);
void kes_ash_follow(OskQuestSys *qs, u32 body, const f32 pos[3]);
void kes_actor_scale(u32 ref, f32 scale);
static int kes_waits(u32 ref) { /* in its coffin, its web, its tree */
    for (u32 i = 0; i < s_seated_n; i++) if (s_seated[i].ref == ref) return s_seated[i].amb && !s_seated[i].leaves;
    return 0;
}
static void kes_to_ground(f32 at[3]) {
    const f32 from[3] = {at[0], at[1], at[2] + 48.f}, down[3] = {0.f, 0.f, -1.f};
    OskRayHit hit;
    if (A.col && osk_collision_raycast(A.col, from, down, 600.f, &hit)) at[2] = from[2] - hit.distance;
}
static void ash_follow(OskQuestSys *qs, u32 ref) { /* once it lies still */
    static struct { u32 ref; f32 at[3]; } last[8];
    f32 at[3];
    if (!(osk_quest_actor_state(qs, ref) & OSK_QAS_ASH_PILE) || !osk_actors_position(ref, at, NULL)) return;
    const u32 k = ref % 8u;
    const int still = last[k].ref == ref && fabsf(last[k].at[0] - at[0]) + fabsf(last[k].at[1] - at[1]) + fabsf(last[k].at[2] - at[2]) < 2.f;
    last[k].ref = ref, memcpy(last[k].at, at, sizeof at);
    if (still) kes_to_ground(at), kes_ash_follow(qs, ref, at);
}
static u32 rack_at(const f32 pos[3], int (*is)(u32 base)) {
    const OskWorldCell *cells[64];
    const u32 nc = osk_world_ready_cells(cells, 64);
    for (u32 i = 0; i < nc; i++)
        for (u32 k = 0; k < cells[i]->ref_count; k++) {
            const OskCellRef *r = &cells[i]->refs[k];
            if (fabsf(r->world[3] - pos[0]) + fabsf(r->world[7] - pos[1]) + fabsf(r->world[11] - pos[2]) < 0.2f && is(r->base_form_id)) return r->form_id;
        }
    return 0;
}
static void kes_rules_frame(f32 dt) {
    static f32 in;
    OskQuestSys *qs = osk_quest_app_sys();
    if (!qs || (in -= dt) > 0.f) return;
    in = 0.5f;
    OskActorState as[64];
    u32 ref[64], npc[64], n = 0;
    u8 how[64];
    const u32 all = osk_actors_list(as, 64);
    for (u32 i = 0; i < all; i++) {
        if (!as[i].loaded || !as[i].ref_id) continue;
        const f32 s = kes_script_scale(qs, as[i].ref_id);
        if (s > 0.f) kes_actor_scale(as[i].ref_id, s);
        ref[n] = as[i].ref_id, npc[n] = as[i].npc_id;
        if (as[i].dead) ash_follow(qs, as[i].ref_id);
        how[n++] = as[i].dead ? 2u : kes_waits(as[i].ref_id) ? 0u : 1u;
    }
    kes_abilities(qs, ref, npc, how, n);
    kes_racks(qs, app_thing_gone);
    kes_racks_mend(qs, rack_at);
}

/* The bone a visual effect hangs on. The converter leaves out what has a skin (OSK_BODYFX_NODE_NONE), but these only have a tail
 * with two bones of its own in it: they hang on one bone, or on the root, like the others. */
static u32 kes_art_node(u64 model) {
    static const struct { const char *path, *bone; } k[] = {
        {"actors/draugr/character assets/fxdraugrmaleeyes.nif", "NPC Head [Head]"},
        {"actors/draugr/character assets/fxdraugrfemaleeyes.nif", "NPC Head [Head]"},
        {"actors/draugr/character assets/fxskeletonnecroeyeglow.nif", "NPC Head [Head]"},
        {"actors/dragonpriest/character assets/fxskeletonnecropriesteyeglow.nif", "DragPriestNPC Head [Head]"},
        {"actors/dragonpriest/character assets/fxdragonpreisteyeglow.nif", "DragPriestNPC Head [Head]"},
        {"actors/dog/character assets/fxmg07dogeyeglow.nif", "Canine_Head"},
        {"actors/dwarvensteamcenturion/character assets/steamcenturionarmfx01.nif", "NPC R Forearm [RLar]"},
        {"actors/dwarvensteamcenturion/character assets/steamcenturionarmfx02.nif", "NPC L Forearm [LLar]"},
        {"actors/witchlight/character assets/witchlightmesh.nif", "Witchlight Body Lag"},
        {"actors/atronachflame/character assets/fxatronachfiretrail.nif", NULL},
    };
    static u64 key[OSK_ARRAY_COUNT(k)];
    char p[128];
    for (u32 i = 0; i < OSK_ARRAY_COUNT(k); i++) {
        if (!key[i]) snprintf(p, sizeof p, "meshes/%s", k[i].path), key[i] = osk_path_key(p);
        if (key[i] == model) return k[i].bone ? osk_anim_name_hash(k[i].bone) : 0;
    }
    return osk_body_clips_node(model);
}

/* Actor.PlayIdleWithTarget: nobody played it. Two scenes murder somebody with the stab from behind (the market of Markarth when one
 * first comes there, Calixto's last victim), whose clips for two are there (killmoves.osk, 1hmkillmovebackstab): as app_killmove.inc.h, without the player.
 * The one who dies stays where they are, the other steps up. No clip, no room, gone: the death alone. */
#define KES_STAB 0x000F465Au /* IDLE pa_1HMKillMoveBackStab */
static struct { u32 by, who; u64 clip, clip_v; int way; f32 t, len, wait, h, ease, at[3], place[4]; u8 on, dead; } KP;
static void sp_tell(int release_by, int release_who) {
    OskActorDirective d;
    memset(&d, 0, sizeof d);
    d.pair = 1;
    if (!release_by) {
        d.kind = 2, d.once = 1, d.afoot = 1, d.ease = KP.ease, d.drawn = 1, d.idle_clip = KP.clip, d.t = KP.t;
        sit_at(KP.way, KP.t, KP.at, KP.h, d.anchor, &d.heading);
        d.anchor[2] = sit_floor(d.anchor, 60.f, KP.at[2]);
        d.anchor_rot[2] = d.heading;
        memcpy(d.goal, d.anchor, sizeof d.goal);
    }
    osk_actors_set_directive(KP.by, &d);
    memset(&d, 0, sizeof d);
    d.pair = 1;
    if (!release_who) {
        f32 x, y;
        km_turn(KP.h, KP.place[0], KP.place[1], &x, &y);
        d.kind = 2, d.once = 1, d.afoot = 1, d.ease = KP.ease, d.idle_clip = KP.clip_v, d.t = KP.t;
        d.anchor[0] = KP.at[0] + x, d.anchor[1] = KP.at[1] + y, d.anchor[2] = KP.at[2] + KP.place[2];
        d.anchor_rot[2] = d.heading = KP.h - KP.place[3];
        memcpy(d.goal, d.anchor, sizeof d.goal);
    }
    osk_actors_set_directive(KP.who, &d);
}
static void sp_kill(void) {
    KP.dead = 1;
    if (KP.on == 2) sp_tell(0, 1);
    if (osk_quest_app_sys()) osk_quest_actor_killed(osk_quest_app_sys(), KP.who, KP.by);
}
static void sp_end(void) {
    if (KP.on == 2) sp_tell(1, 1);
    memset(&KP, 0, sizeof KP);
}
static void sp_event(void *user, const OskAnimEvent *ev, const char *e) {
    const u32 ref = *(const u32 *)user;
    f32 p[3], q[3];
    (void)ev;
    if (!e || !osk_actors_position(ref, p, NULL)) return;
    e += !strncmp(e, "2_", 2) ? 2 : !strncmp(e, "NPC", 3) ? 3 : 0;
    if (!strcmp(e, "KillActor")) { if (!KP.dead) sp_kill(); }
    else if (!strcmp(e, "DeathEmote")) osk_dialogue_bark(KP.who, OSK_FOURCC('D', 'E', 'T', 'H'), 1);
    else if (!strcmp(e, "HitFrame") && osk_actors_position(KP.who, q, NULL)) fxe_blow(q, 128.f, 24.f, p, KP.who, KP.by), osk_actors_weapon_blood(KP.by);
    else cb_actor_event(NULL, ref, e, p);
}
static void kes_pair_reset(void) { kes_racks_fresh(); memset(&KP, 0, sizeof KP); }
static int kes_idle_target(u32 by, u32 idle, u32 who) {
    OskActorState a, b;
    if (idle != KES_STAB || !who || who == 0x14u || by == 0x14u || by == who || !osk_actors_get_loaded(by, &a) || !osk_actors_get_loaded(who, &b) || a.dead || b.dead) return 0;
    if (KP.on && !KP.dead) sp_kill();
    sp_end();
    KP.on = 1, KP.by = by, KP.who = who;
    KP.clip = osk_path_key("meshes/actors/character/animations/killmoves/1hmkillmovebackstab.hkx");
    KP.clip_v = osk_path_key("meshes/actors/character/animations/killmoves/2_1hmkillmovebackstab.hkx");
    return 1;
}
static void kes_pair_frame(f32 dt) {
    OskActorState a, b;
    if (!KP.on || dt <= 0.f) return;
    if (!osk_actors_get_loaded(KP.by, &a) || a.dead) { sp_end(); return; } /* (somebody stopped it) */
    if (!KP.dead && (!osk_actors_get_loaded(KP.who, &b) || b.dead)) { sp_end(); return; }
    if (KP.on == 1) {
        const int way = osk_body_clip_ask("killmoves/1hmkillmovebackstab"), one = osk_actors_clip_ready(KP.by, KP.clip, NULL), two = osk_actors_clip_ready(KP.who, KP.clip_v, KP.place);
        const f32 dx = b.pos[0] - a.pos[0], dy = b.pos[1] - a.pos[1], far = sqrtf(dx * dx + dy * dy);
        KP.wait += dt;
        if (way < 0 || one < 0 || two < 0 || KP.wait > 3.f || far > 400.f || fabsf(b.pos[2] - a.pos[2]) > 2.f * KM_HEIGHT) { sp_kill(), sp_end(); return; }
        if (!way || !one || !two || osk_actors_can_pair(KP.by) != 1 || osk_actors_can_pair(KP.who) != 1) return;
        f32 x, y;
        KP.way = way, KP.h = atan2f(dx, dy) - atan2f(KP.place[0], KP.place[1]);
        km_turn(KP.h, KP.place[0], KP.place[1], &x, &y);
        KP.at[0] = b.pos[0] - x, KP.at[1] = b.pos[1] - y, KP.at[2] = b.pos[2];
        KP.ease = fminf(1.f, fmaxf(0.25f, hypotf(KP.at[0] - a.pos[0], KP.at[1] - a.pos[1]) / 200.f));
        KP.len = osk_body_clip_duration(way), KP.on = 2;
        OSK_LOGI("quest: %08x stabs %08x from behind (%.1f s)", (unsigned)KP.by, (unsigned)KP.who, (double)KP.len);
    }
    const f32 t0 = KP.t;
    KP.t += dt;
    sp_tell(0, KP.dead);
    osk_actors_clip_events(KP.by, KP.clip, t0, KP.t, sp_event, &KP.by);
    if (!KP.dead) osk_actors_clip_events(KP.who, KP.clip_v, t0, KP.t, sp_event, &KP.who);
    if (KP.t < KP.len) return;
    if (!KP.dead) sp_kill();
    sp_end();
}

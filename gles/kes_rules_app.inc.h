/* The end of app/app.c: SetScale, racks, traps that burn, feeding, the ride on Odahviing (kes_rules.inc.h). */
f32 kes_script_scale(const OskQuestSys *qs, u32 ref);
void kes_racks(OskQuestSys *qs, int (*gone)(u32 ref));
void kes_racks_mend(OskQuestSys *qs, u32 (*rack_at)(const f32 pos[3], int (*is)(u32 base)));
void kes_racks_fresh(void);
void kes_actor_scale(u32 ref, f32 scale);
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
    const u32 all = osk_actors_list(as, 64);
    for (u32 i = 0; i < all; i++) {
        if (!as[i].loaded || !as[i].ref_id) continue;
        const f32 s = kes_script_scale(qs, as[i].ref_id);
        if (s > 0.f) kes_actor_scale(as[i].ref_id, s);
    }
    kes_racks(qs, app_thing_gone);
    kes_racks_mend(qs, rack_at);
}

/* What scripts dress people in (kes_outfit.inc.h): at the next chance. */
void kes_dress_later(u32 ref) { dress_later(ref); }

static void kes_mount_end(void);
static int kes_mount_begin(u32 dragon);
/* Who set a trap off (SetActorCause): the last few. */
static struct { u32 thing, who; } s_cause[8];
static void kes_cause(u32 thing, u32 who) {
    static u32 at;
    u32 i = 0;
    while (i < 8u && s_cause[i].thing != thing) i++;
    if (i == 8u) i = at++ % 8u;
    s_cause[i].thing = thing, s_cause[i].who = who;
}
static u32 kes_caused(u32 thing, u32 but) {
    for (u32 i = 0; thing && i < 8u; i++) if (s_cause[i].thing == thing && s_cause[i].who && s_cause[i].who != but) return s_cause[i].who;
    return thing;
}
/* What goes off when a thing reaches a stage of its breaking (DSTD: explosion), which the converted records do not have. */
static const struct { u32 base; u8 stage; u32 expl; } kBoom[] = {
    {0x000862CCu, 1, 0x00109E74u}, {0x000FBFE8u, 1, 0x000889AEu}, {0x000F02E1u, 1, 0x000889AEu}, {0x000F02D6u, 1, 0x000889AEu}, /* oil */
    {0x00090EFCu, 1, 0x00109E70u}, {0x00082E18u, 2, 0x000FE687u}, /* a lamp of oil that falls, gas */
    {0x000D5A8Cu, 2, 0x0006051Fu}, {0x0009F290u, 2, 0x0006051Fu}, /* poisonous gas */
    {0x000EC3DEu, 0, 0x00061500u}, {0x000EC3DEu, 1, 0x00061500u}, {0x0008B317u, 0, 0x00061500u}, {0x0008B317u, 1, 0x00061500u}, /* webs */
    {0x0005301Cu, 0, 0x00061500u}, {0x0005301Cu, 1, 0x00061500u}, {0x00061501u, 0, 0x00061500u},
    {0x0004FCDDu, 2, 0x0010FF9Au}, {0x00105CF8u, 0, 0x00105CFEu}, /* Bersi's urn, the statue in Sovngarde */
};
/* Explosive gas and spilt oil are air: nothing strikes them as it does a thing. What flies through them (or streams, or burns there) and
 * what goes off beside them their scripts are told from here (TrapExplosiveGas, TrapOilPool, TG02Beehive); they know what is fire. */
static void kes_zone_told(const PropPad *p, const char *event, const OskScriptValue *a, u32 n) {
    OskQuestSys *qs = osk_quest_app_sys();
    OskScriptVM *vm = qs ? osk_quest_vm(qs) : NULL;
    const u32 name = vm ? osk_script_name(vm, event) : OSK_SCR_NONE;
    if (name == OSK_SCR_NONE || osk_quest_ref_disabled(qs, p->ref)) return;
    if (osk_quest_vm_attach_on_demand(&(OskQuestVmUser){qs}, vm, p->ref, 0)) osk_script_send_event(vm, osk_script_obj(p->ref, 0), name, a, n);
    else osk_script_send_event_handled(vm, osk_script_obj(p->ref, 0), name, a, n);
}
void kes_spell_passes(const f32 p0[3], const f32 p1[3], f32 r, u32 by, const OskMagicSpell *s) {
    static struct { u32 ref, spell; f32 t; } told[64]; /* (a stream passes every frame, and fire lies on many pools at once) */
    static u32 at;
    const f32 now = (f32)(osk_time_us() / 1000u) * 0.001f, d[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!s || !(l < 16384.f)) return;
    for (u32 i = 0; i < s_pads.n; i++) {
        const PropPad *p = &s_pads.e[i];
        if (p->pad->kind != KES_PAD_FIRE) continue;
        const f32 o[3] = {p->at[0] - p0[0], p->at[1] - p0[1], p->at[2] - p0[2]}, near = p->reach + r + 16.f;
        const f32 u = l > 1.f ? fmaxf(0.f, fminf(1.f, (o[0] * d[0] + o[1] * d[1] + o[2] * d[2]) / (l * l))) : 0.f;
        const f32 e[3] = {o[0] - u * d[0], o[1] - u * d[1], o[2] - u * d[2]};
        if (e[0] * e[0] + e[1] * e[1] + e[2] * e[2] > near * near) continue;
        int in = 0;
        for (f32 w = fmaxf(0.f, u * l - near); !in && w <= fminf(l, u * l + near); w += 12.f) {
            const f32 k = l > 1.f ? w / l : 0.f, feet[3] = {p0[0] + k * d[0], p0[1] + k * d[1], p0[2] + k * d[2] - r};
            in = osk_prop_pad_holds(p->pad, p->m, feet, r, 2.f * r);
        }
        u32 was = 0;
        while (was < 64 && !(told[was].ref == p->ref && told[was].spell == s->form_id && now >= told[was].t && now < told[was].t + 1.f)) was++;
        if (!in || was < 64 || app_thing_gone(p->ref)) continue;
        told[at].ref = p->ref, told[at].spell = s->form_id, told[at].t = now, at = (at + 1u) % 64u;
        if (getenv("OSK_QUEST_TRACE")) OSK_LOGI("TRACE spell %08x of %08x passes %08x", (unsigned)s->form_id, (unsigned)by, (unsigned)p->ref);
        for (u32 k = 0; k < s->effect_count; k++) {
            const OskScriptValue a[2] = {osk_script_obj(by ? by : 0x14u, 0), osk_script_obj(s->effects[k].mgef, 0)};
            kes_zone_told(p, "onmagiceffectapply", a, 2);
        }
    }
}
static void kes_blast(u32 expl, const OskRecExpl *e, const f32 pos[3], u32 by) {
    for (u32 i = 0; i < s_pads.n; i++) {
        const PropPad *p = &s_pads.e[i];
        const f32 d[3] = {p->at[0] - pos[0], p->at[1] - pos[1], p->at[2] - pos[2]}, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const f32 from[3] = {pos[0], pos[1], pos[2] + 16.f}, dir[3] = {d[0] / fmaxf(l, 1.f), d[1] / fmaxf(l, 1.f), d[2] / fmaxf(l, 1.f)};
        OskRayHit h;
        if (p->pad->kind != KES_PAD_FIRE || p->ref == by || l > e->radius + p->reach || app_thing_gone(p->ref)) continue;
        if (!(e->flags & OSK_EXPL_NO_LOS) && l > 40.f && A.col && osk_collision_raycast(A.col, from, dir, l - 30.f, &h)) continue;
        OskScriptValue a[7];
        memset(a, 0, sizeof a);
        a[0] = osk_script_obj(by, 0), a[1] = osk_script_obj(expl, 0), a[2] = osk_script_obj(0, 0);
        for (int k = 3; k < 7; k++) a[k] = osk_script_bool(0);
        if (getenv("OSK_QUEST_TRACE")) OSK_LOGI("TRACE explosion %08x reaches %08x", (unsigned)expl, (unsigned)p->ref);
        kes_zone_told(p, "onhit", a, 7);
    }
}
static void kes_broken(u32 ref, u32 base, u32 stage) {
    f32 m[12], at[3];
    u32 world = 0, cell = 0;
    OskRecExpl e;
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kBoom); i++) {
        if (kBoom[i].base != base || kBoom[i].stage != stage) continue;
        if (!CB.ok || !app_magic_explosion(kBoom[i].expl, &e) || !script_ref_place(ref, at, &world, &cell) || !space_is_here(world, cell)) return;
        OSK_LOGI("app: %08x goes off (%08x) at %.0f %.0f %.0f%s", (unsigned)ref, (unsigned)kBoom[i].expl, (double)at[0], (double)at[1], (double)at[2], osk_art_has(e.model_key) ? "" : ", nothing to be seen");
        if (thing_matrix(ref, m) && osk_art_has(e.model_key)) osk_art_burst(e.model_key, m, at, e.force);
        app_on_explosion(kBoom[i].expl, at, ref);
        return;
    }
}
extern void (*const kes_on_break)(u32 ref, u32 base, u32 stage);
void (*const kes_on_break)(u32 ref, u32 base, u32 stage) = kes_broken;
/* He drinks from a sleeper or eats of the dead (IdleVampireBedLeft.., IdleCannibalFeedStanding, -Crouching: 41 units up is a table). */
static struct { char name[40]; int way; f32 t, len, wait, at[3], from[3], turn, turned, head[3]; u8 on, own_eyes, bed; } KI;
static void kes_scenes_reset(void) { kes_racks_fresh(); memset(&KI, 0, sizeof KI); kes_mount_end(); }

/* Up on Odahviing's neck and away with him, to Skuldafn (MQ303 55: IDLE GroundMountDragon, 15 seconds; then the script puts the player there).
 * The dragon stays where it is, the player steps to its shoulder. The clip carries both off, their places stay. */
static struct { u32 ref; u64 clip; int way; f32 t, len, wait, h, at[3], from[3], turned, place[4]; u8 on, own_eyes; } KD;
static void kd_tell(int release) {
    OskActorDirective d;
    memset(&d, 0, sizeof d);
    if (!release) {
        f32 x, y;
        km_turn(KD.h, KD.place[0], KD.place[1], &x, &y);
        d.pair = 1, d.kind = 2, d.once = 1, d.afoot = 1, d.ease = 0.5f, d.idle_clip = KD.clip, d.t = KD.t;
        d.anchor[0] = KD.at[0] + x, d.anchor[1] = KD.at[1] + y, d.anchor[2] = KD.at[2] + KD.place[2];
        d.anchor_rot[2] = d.heading = KD.h - KD.place[3];
        memcpy(d.goal, d.anchor, sizeof d.goal);
    }
    osk_actors_set_directive(KD.ref, &d);
}
static void kes_mount_end(void) {
    if (KD.on == 2) {
        kd_tell(1);
        if (KD.own_eyes && A.camera.mode == OSK_CAMERA_THIRD) A.camera.mode = OSK_CAMERA_FIRST;
    }
    memset(&KD, 0, sizeof KD);
}
static int kes_mount_begin(u32 dragon) {
    kes_mount_end();
    KD.on = 1, KD.ref = dragon, KD.clip = osk_path_key("meshes/actors/dragon/animations/killmoves/2_dragonmount.hkx");
    return 1;
}
static void kd_event(void *user, const OskAnimEvent *ev, const char *e) {
    f32 m[12];
    (void)user, (void)ev;
    if (e && osk_actors_node_xform(KD.ref, osk_anim_name_hash("NPC COM [COM ]"), m)) cb_actor_event(NULL, KD.ref, e + (!strncmp(e, "2_", 2) ? 2 : 0), (const f32[3]){m[3], m[7], m[11]});
}
static void kes_feeds(u32 on, int vampire) {
    OskActorState a;
    f32 m[12], p[12];
    if (KI.on || KD.on || !osk_actors_get_loaded(on, &a)) return;
    memset(&KI, 0, sizeof KI);
    memcpy(KI.at, A.player.pos, 12), memcpy(KI.from, A.player.pos, 12), KI.turned = A.player.heading;
    const int lies = osk_actors_node_xform(on, osk_anim_name_hash("NPC Head [Head]"), m) && osk_actors_node_xform(on, osk_anim_name_hash("NPC Pelvis [Pelv]"), p) &&
                     hypotf(m[3] - p[3], m[7] - p[7]) > 25.f;
    const f32 up = a.pos[2] - A.player.pos[2], to[2] = {(lies ? p[3] : a.pos[0]) - KI.from[0], (lies ? p[7] : a.pos[1]) - KI.from[1]};
    if (hypotf(to[0], to[1]) > 300.f) return;
    KI.turn = atan2f(to[0], to[1]);
    if (vampire) {
        int left = 0;
        if (lies) { /* square to the bed, where the head is */
            const f32 l = hypotf(m[3] - p[3], m[7] - p[7]), u[2] = {(m[3] - p[3]) / l, (m[7] - p[7]) / l};
            const f32 side = to[0] * u[1] - to[1] * u[0] > 0.f ? 1.f : -1.f, ahead[2] = {u[1] * side, -u[0] * side};
            KI.turn = atan2f(ahead[0], ahead[1]), KI.bed = 1;
            left = u[0] * ahead[1] - u[1] * ahead[0] > 0.f;
            KI.head[0] = m[3], KI.head[1] = m[7], KI.head[2] = m[11];
        }
        snprintf(KI.name, sizeof KI.name, "vampire_feed_bed%s%s%s", up < 25.f ? "roll" : "", left ? "left" : "right", up < 25.f ? "_kneeling" : "");
    } else snprintf(KI.name, sizeof KI.name, "cannibal_feed%s", up >= 41.f ? "standing" : "crouching");
    KI.on = 1;
}
static int kes_feeds_frame(f32 dt) {
    if (KI.on == 1) {
        KI.way = osk_body_clip_ask(KI.name), KI.wait += dt;
        if (!KI.way && KI.wait < 3.f) return 0;
        if (KI.way <= 0) { memset(&KI, 0, sizeof KI); return 0; }
        f32 c[12], x, y;
        KI.len = osk_body_clip_duration(KI.way), KI.on = 2, KI.own_eyes = A.camera.mode == OSK_CAMERA_FIRST;
        if (KI.own_eyes) A.camera.mode = OSK_CAMERA_THIRD;
        if (osk_body_clip_bone(KI.way, "NPC Head [Head]", KI.len * 0.5f, c)) {
            km_turn(KI.turn, c[3], c[7], &x, &y);
            const f32 d[2] = {KI.head[0] - x - KI.from[0], KI.head[1] - y - KI.from[1]};
            if (KI.bed && hypotf(d[0], d[1]) < 80.f) KI.at[0] += d[0], KI.at[1] += d[1];
            if (getenv("OSK_QUEST_TRACE")) OSK_LOGI("TRACE %s: his head at %.0f %.0f %.0f of the clip, %.0f %.0f from there", KI.name, (double)c[3], (double)c[7], (double)c[11], (double)d[0], (double)d[1]);
        }
        OSK_LOGI("app: the player plays %s (%.1f s)", KI.name, (double)KI.len);
    }
    const f32 t0 = KI.t;
    KI.t = fminf(KI.t + dt, KI.len);
    osk_body_clip_events(KI.way, t0, KI.t, sit_event, NULL);
    const f32 u = fminf(1.f, fminf(KI.t, KI.len - KI.t) * 2.f), s = u * u * (3.f - 2.f * u), r = fminf(1.f, KI.t * 2.f);
    f32 p[3];
    for (int i = 0; i < 3; i++) p[i] = KI.from[i] + (KI.at[i] - KI.from[i]) * s;
    sit_place(p, KI.turned + remainderf(KI.turn - KI.turned, 6.2831853f) * r);
    if (KI.t < KI.len) return 1;
    if (KI.own_eyes && A.camera.mode == OSK_CAMERA_THIRD) A.camera.mode = OSK_CAMERA_FIRST, A.camera.yaw = A.player.heading, A.camera.has_smooth = 0;
    memset(&KI, 0, sizeof KI);
    return 1;
}
static int kes_mount_frame(f32 dt) { /* 1: he is on his way up */
    OskActorState a;
    if (KI.on) return dt <= 0.f ? KI.on == 2 : kes_feeds_frame(dt);
    if (!KD.on) return 0;
    if (dt <= 0.f) return KD.on == 2;
    if (!osk_actors_get_loaded(KD.ref, &a) || a.dead) {
        if (KD.on == 1) OSK_LOGI("quest: %08x is not there to be got up on", (unsigned)KD.ref);
        kes_mount_end();
        return 0;
    }
    if (KD.on == 1) {
        const int way = osk_body_clip_ask("killmoves/dragonmount"), it = osk_actors_clip_ready(KD.ref, KD.clip, KD.place);
        KD.wait += dt;
        const f32 far = hypotf(a.pos[0] - A.player.pos[0], a.pos[1] - A.player.pos[1]);
        if (way < 0 || it < 0 || KD.wait > 3.f || far > 3000.f) {
            OSK_LOGI("quest: no getting up on %08x (%d %d, %.0f apart, %d)", (unsigned)KD.ref, way, it, (double)far, osk_actors_can_pair(KD.ref));
            kes_mount_end();
            return 0;
        }
        if (!way || !it) return 0;
        f32 x, y;
        KD.way = way, KD.h = a.heading + KD.place[3];
        km_turn(KD.h, KD.place[0], KD.place[1], &x, &y);
        KD.at[0] = a.pos[0] - x, KD.at[1] = a.pos[1] - y, KD.at[2] = a.pos[2];
        memcpy(KD.from, far > 600.f ? KD.at : A.player.pos, sizeof KD.from), KD.turned = A.player.heading;
        KD.len = osk_body_clip_duration(way), KD.own_eyes = A.camera.mode == OSK_CAMERA_FIRST, KD.on = 2;
        if (KD.own_eyes) A.camera.mode = OSK_CAMERA_THIRD;
        OSK_LOGI("quest: up on %08x (%.1f s)", (unsigned)KD.ref, (double)KD.len);
    }
    const f32 t0 = KD.t, u = fminf(1.f, KD.t * 2.f), s = u * u * (3.f - 2.f * u);
    f32 p[3];
    KD.t = fminf(KD.t + dt, KD.len);
    kd_tell(0);
    osk_actors_clip_events(KD.ref, KD.clip, t0, KD.t, kd_event, NULL);
    for (int i = 0; i < 3; i++) p[i] = KD.from[i] + (KD.at[i] - KD.from[i]) * s;
    sit_place(p, KD.turned + remainderf(KD.h - KD.turned, 6.2831853f) * s);
    if (KD.t >= KD.len && (KD.wait += dt) > 5.f) kes_mount_end(); /* (the script has not moved him) */
    return 1;
}
static void kes_mount_body(OskBodyFrame *bf) {
    if (KI.on == 2) bf->clip = KI.way, bf->clip_t = fminf(KI.t, KI.len * 0.999f), bf->clip1 = 0, bf->clip_w = fminf(1.f, fminf(KI.t, KI.len - KI.t) * 4.f + 0.1f);
    if (KD.on == 2) bf->clip = KD.way, bf->clip_t = fminf(KD.t, KD.len * 0.999f), bf->clip1 = 0, bf->clip_w = fminf(1.f, KD.t * 4.f + 0.1f);
}
static void kes_mount_camera(void) { /* the clip has it: from behind them, then left in the air, looking after them */
    f32 c[12], right[3], ahead[3];
    if (KD.on != 2 || !osk_body_clip_bone(KD.way, "Camera3rd [Cam3]", fminf(KD.t, KD.len * 0.999f), c)) return;
    km_turn(KD.h, c[3], c[7], &A.camera.pos[0], &A.camera.pos[1]);
    for (int i = 0; i < 3; i++) A.camera.pos[i] = i < 2 ? A.camera.pos[i] + KD.at[i] : KD.at[2] + c[11];
    km_turn(KD.h, c[0], c[4], &right[0], &right[1]), right[2] = c[8];
    km_turn(KD.h, c[1], c[5], &ahead[0], &ahead[1]), ahead[2] = c[9];
    camera_face(right, ahead);
    A.camera.actor_fade = 1.f;
}

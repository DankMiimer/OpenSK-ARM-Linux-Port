/* The end of app/app.c: what falls or flies onto somebody hurts him: a rock down a slope, a pot from a shelf, what is thrown. The
 * original goes by the thing's mass and speed (fPhysicsDamage1Mass .. 3Damage, fPhysicsDamageSpeed*); upstream's loose things hurt
 * nobody. Skyrim.esm has only the first mass, the other values stand in the program: [ASSUMED] here. */
#define KT_LIGHT 20.f  /* fPhysicsDamage1Mass, kg: nothing lighter hurts */
#define KT_LEAST 350.f /* [ASSUMED] units a second, onto him: a fall of a little over a metre */
#define KT_TRAP 171.f  /* a trap's rock: from here on its script counts it (PhysicsTrapHit.damageVelocityThreshold: 6, metres a second squared) */
#define KT_SPEED 500.f /* [ASSUMED] as fast it does what stands here: */
static const struct { f32 kg, hurts; } kHeavy[3] = {{KT_LIGHT, 5.f}, {50.f, 12.f}, {100.f, 25.f}}; /* [ASSUMED] but for the 20 */
int kes_phys_free(u32 h, u32 *layer); /* physics.c: neither carried nor moved by a script */
int kes_phys_touches(u32 h, const f32 lo[3], const f32 hi[3], f32 r);
static struct { u32 h, whom; f32 c[3], v[3], way, until; } s_kt[OSK_PHYS_SLOTS]; /* each as it was a frame ago */
static struct { f32 clock, until; u32 held; } KT; /* what he has let go of last */

static void kt_hits(u32 who, u32 npc, u32 thing, int trap, const f32 at[3], const f32 v[3], f32 kg, f32 speed) {
    if (trap) { /* its script says what it does */
        OSK_LOGI("physics: %08x of a trap falls on %08x at %.0f", (unsigned)thing, (unsigned)who, (double)speed);
        osk_app_prop_touches(thing, osk_quest_ref_base(osk_quest_app_sys(), thing), who, v, at);
        return;
    }
    f32 hurts = 0.f;
    for (u32 i = 0; i < 3u; i++) if (kg >= kHeavy[i].kg) hurts = kHeavy[i].hurts;
    hurts *= speed < 3.f * KT_SPEED ? speed / KT_SPEED : 3.f;
    const int his = thing && thing == KT.held && KT.clock < KT.until;
    OSK_LOGI("physics: %08x falls on %08x: %.0f kg at %.0f, %.1f damage%s", (unsigned)thing, (unsigned)who, (double)kg, (double)speed, (double)hurts, his ? ", the player's doing" : "");
    if (who == 0x14u) {
        const f32 from[3] = {at[0] - v[0], at[1] - v[1], at[2] - v[2]};
        live_av_set(who, OSK_AV_IDX_HEALTH, OSK_QAV_MOD, -hurts);
        flash_blow(from), flash_bleeds(hurts), cry(CRY('H', 'I', 'T', '_'), 1);
        return;
    }
    OskCombatant *c = osk_combatant_get(who);
    const int hostile = c && c->flags & OSK_CBT_F_HOSTILE, k = cb_cap(who);
    const f32 push[3] = {v[0] * 0.2f, v[1] * 0.2f, 0.f};
    if (!live_av_set(who, OSK_AV_IDX_HEALTH, OSK_QAV_MOD, his ? -hurts * osk_difficulty_dealt : -hurts)) return;
    cb_shout(who, OSK_FOURCC('H', 'I', 'T', '_'));
    osk_actors_hit_flinch(who, push, 0.4f);
    if (!his || !(c = osk_combatant_get(who))) return;
    const int dead = (c->flags & OSK_CBT_F_DEAD) != 0;
    if (!dead) cb_angers(c);
    crime_of_blow(c, npc, k >= 0 && CB.cap_dragon[k], dead, hostile);
}
static void kes_things_frame(f32 dt) {
    if (!(dt > 0.f)) return;
    KT.clock += dt;
    if (s_grab.active && !s_grab.is_ragdoll) KT.held = s_grab.ref_id, KT.until = KT.clock + 5.f;
    if (!app_phys_near()) return;
    OskActorState as[64];
    u32 h[OSK_PHYS_SLOTS], na = 0;
    int asked = 0;
    const u32 n = osk_phys_list(h, OSK_PHYS_SLOTS);
    for (u32 i = 0; i < n; i++) {
        const u32 slot = (h[i] & 0xFFFFu) - 1u;
        f32 c[3], v[3], w[3], r = 0.f;
        u32 layer = 0;
        if (slot >= OSK_PHYS_SLOTS || !osk_phys_sphere(h[i], c, &r) || !osk_phys_velocity(h[i], v, w)) continue;
        const int known = s_kt[slot].h == h[i];
        const f32 *c0 = s_kt[slot].c, *v0 = s_kt[slot].v, speed = known ? sqrtf(v0[0] * v0[0] + v0[1] * v0[1] + v0[2] * v0[2]) : 0.f;
        if (!known) s_kt[slot].h = h[i], s_kt[slot].whom = 0;
        s_kt[slot].way = speed > KT_TRAP ? s_kt[slot].way + speed * dt : 0.f; /* (what jerks where it lies hurts nobody) */
        const f32 kg = speed > KT_TRAP && s_kt[slot].way > 50.f ? osk_phys_mass(h[i]) : 0.f;
        if (kg >= KT_LIGHT && !(osk_phys_user(h[i]) & APP_PHYS_BALL) && kes_phys_free(h[i], &layer) && layer != OSK_PHYS_LAYER_DEBRIS_SMALL) {
            const u32 thing = (u32)osk_phys_user(h[i]);
            const int trap = layer == OSK_PHYS_LAYER_TRAP && osk_quest_app_sys() && osk_quest_hears_hit(osk_quest_app_sys(), thing, osk_quest_ref_base(osk_quest_app_sys(), thing));
            const f32 least = trap ? KT_TRAP : KT_LEAST;
            if (speed < least) goto next;
            const f32 to[3] = {c0[0] + v0[0] * dt * 1.2f, c0[1] + v0[1] * dt * 1.2f, c0[2] + v0[2] * dt * 1.2f};
            if (!asked) na = osk_actors_list(as, 64), asked = 1;
            for (u32 k = 0; k <= na; k++) {
                const int me = k == na;
                if (me ? A.camera.mode == OSK_CAMERA_FREE || CB.pc.dead : !as[k].loaded || as[k].dead || !(as[k].cap_radius > 0.f)) continue;
                const u32 who = me ? 0x14u : as[k].ref_id;
                if (s_kt[slot].whom == who && KT.clock < s_kt[slot].until) continue;
                const f32 *feet = me ? A.player.pos : as[k].pos, ch = me ? 128.f : as[k].cap_height;
                const f32 cr = me ? 22.f : fminf(as[k].cap_radius, 0.25f * ch); /* (what others walk round is wider than he is) */
                const f32 lo[3] = {feet[0], feet[1], feet[2] + cr}, hi[3] = {feet[0], feet[1], feet[2] + (ch > 2.f * cr ? ch - cr : cr)};
                const f32 reach = cr + r + 8.f;
                f32 s = 0.f, t = 0.f;
                if (osk_combat_seg_seg_dist2(c0, to, lo, hi, &s, &t) > reach * reach) continue;
                f32 d[3], l = 0.f;
                for (int a = 0; a < 3; a++) d[a] = lo[a] + (hi[a] - lo[a]) * t - c0[a], l += d[a] * d[a];
                const f32 onto = l > 1.f ? (d[0] * v0[0] + d[1] * v0[1] + d[2] * v0[2]) / sqrtf(l) : speed;
                if (onto < least || !kes_phys_touches(h[i], lo, hi, cr + 8.f)) continue; /* it goes by */
                s_kt[slot].whom = who, s_kt[slot].until = KT.clock + 1.f;
                kt_hits(who, me ? 7u : as[k].npc_id, thing, trap, c0, v0, kg, onto);
            }
        }
    next:
        memcpy(s_kt[slot].c, c, sizeof c), memcpy(s_kt[slot].v, v, sizeof v);
    }
}

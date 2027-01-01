/* Part of the engine's game/player_body.c (screen.py puts it there): a blow struck while walking. The legs walk on and the
 * upper body strikes; the engine leaves the hips with the legs, so that all of the turn, up to 100 degrees, is in the lowest
 * joint of the back, and the belly is wrung thin. Skyrim's own clips for it (1hm_walkfwdattackright.hkx) turn the hips half
 * the way and the back a little more in each of its bones. So does this; the chest points where the blow has it. */
static void kes_q_mul(const f32 a[4], const f32 b[4], f32 q[4]) {
    const f32 x = b[0], y = b[1], z = b[2], w = b[3];
    q[0] = a[3] * x + a[0] * w + a[1] * z - a[2] * y;
    q[1] = a[3] * y - a[0] * z + a[1] * w + a[2] * x;
    q[2] = a[3] * z + a[0] * y - a[1] * x + a[2] * w;
    q[3] = a[3] * w - a[0] * x - a[1] * y - a[2] * z;
}
/* The bone points `want` in the model, turned by `angle` about the upright; its parent points `par`. */
static void kes_q_set(OskAnimPose *p, int bone, const f32 par[4], f32 want[4], f32 angle) {
    const f32 up[4] = {0.f, 0.f, sinf(0.5f * angle), cosf(0.5f * angle)}, back[4] = {-par[0], -par[1], -par[2], par[3]};
    f32 q[4];
    kes_q_mul(up, want, q);
    memcpy(want, q, sizeof q);
    kes_q_mul(back, want, q);
    p->qx[bone] = q[0], p->qy[bone] = q[1], p->qz[bone] = q[2], p->qw[bone] = q[3];
}
static void kes_strike(const BRig *r, OskAnimPose *legs, OskAnimPose *act, f32 w) {
    const int com = r->spine >= 0 ? r->skel.parent[r->spine] : -1;
    if (com < 0 || r->hips < 0 || r->skel.parent[r->hips] != com || r->spines[1] < 0 || r->spines[2] < 0 ||
        r->skel.parent[r->spines[1]] != r->spine || r->skel.parent[r->spines[2]] != r->spines[1]) {
        spine_keep(r, legs, act);
        return;
    }
    static const f32 share[3] = {0.6f, 0.8f, 1.f};
    f32 par[4], hips[4], blow[4], back[3][4], thigh[2][4];
    bone_turn(r, legs, com, par);
    bone_turn(r, legs, r->hips, hips);
    bone_turn(r, act, r->hips, blow);
    for (int i = 0; i < 3; i++) bone_turn(r, act, r->spines[i], back[i]);
    for (int i = 0; i < 2; i++) if (r->thigh[i] >= 0) bone_turn(r, legs, r->thigh[i], thigh[i]);
    /* how far the blow turns the hips from where the legs have them */
    const f32 inv[4] = {-hips[0], -hips[1], -hips[2], hips[3]};
    f32 d[4];
    kes_q_mul(blow, inv, d);
    f32 turn = 2.f * atan2f(d[2], d[3]);
    if (turn > 3.14159265f) turn -= 6.2831853f;
    if (turn < -3.14159265f) turn += 6.2831853f;
    kes_q_set(legs, r->hips, par, hips, 0.5f * w * turn);
    for (int i = 0; i < 2; i++) /* the legs stay on their way */
        if (r->thigh[i] >= 0 && r->skel.parent[r->thigh[i]] == r->hips) kes_q_set(legs, r->thigh[i], hips, thigh[i], 0.f);
    for (int i = 0; i < 3; i++) kes_q_set(act, r->spines[i], i ? back[i - 1] : par, back[i], (share[i] - 1.f) * turn);
}

/* Jumping, falling and landing as Skyrim's own graph has them (0_master.hkx, RootBehaviorGraph): who stands jumps with
 * MT_Jump, who goes somewhere with MT_JumpFast and its two sideways fellows; the fall takes over from each clip's own JumpFall
 * event, within half a second; the landing is there within a tenth, and from its end on (JumpLandEnd) it melts into what the
 * legs do. The engine had the standing jump for all, played on into the landing at its own end while still in the air, and then
 * held the crouch of the landing for a third of a second, gliding on at full speed; it did so for every bump on the way too. */
enum { KA_JUMP = 0, KA_JUMP_R, KA_JUMP_L, KA_FALL_R, KA_FALL_L, KA_LAND_R, KA_LAND_L,
       KA_TURN, KA_CLIPS = KA_TURN + 12 }; /* turning on the spot: weapon away, one hand, two, a bow, magic, sneaking; right and left */
static struct {
    OskAnimClip clip[KA_CLIPS];
    void *mem[KA_CLIPS];
    f32 top, x, y; /* the highest he was since he left the ground, and the way he goes */
    u8 jumped, fast, land;
    f32 yaw, last, rate, turn_w, turn_t; /* the way his body faces; how fast he turns on the spot, and the steps he takes for it */
    u8 turn, set, on;
} KA;
static void kes_air_free(void) {
    for (int i = 0; i < KA_CLIPS; i++) free(KA.mem[i]);
    memset(&KA, 0, sizeof KA);
}
static void kes_air_load(void) {
    static const char *const name[KA_CLIPS] = {"mt_jumpfast", "mt_jumpfastright", "mt_jumpfastleft", "mt_jumpfallright", "mt_jumpfallleft",
                                               "mt_jumplandright", "mt_jumplandleft", "mt_turnright180", "mt_turnleft180",
                                               "1hm_turnright180", "1hm_turnleft180", "2hm_turnright180", "2hm_turnleft180",
                                               "bow_turnright180", "bow_turnleft180", "mag_turnright180", "mag_turnleft180",
                                               "sneak_turnright180", "sneak_turnleft180"};
    kes_air_free();
    u32 n = 0;
    for (int i = 0; B.r3.ok && i < KA_CLIPS; i++) {
        char path[160];
        u32 size = 0;
        snprintf(path, sizeof path, "%s%s.hkx", kDir3, name[i]);
        void *p = load_payload(osk_path_key(path), &size);
        if (!p) continue;
        if (osk_anim_clip_bind(&KA.clip[i], p, size) != OSK_OK || !osk_anim_clip_matches(&KA.clip[i], &B.r3.base, &B.r3.base)) {
            B.tracked -= size;
            free(p);
            continue;
        }
        KA.mem[i] = p;
        n++;
    }
    OSK_LOGI("body: %u/%d clips of running jumps and of turning", n, KA_CLIPS);
}
static f32 kes_ease(f32 t) { return t <= 0.f ? 0.f : t >= 1.f ? 1.f : t * t * (3.f - 2.f * t); }

/* Into a blow, a guard, a stagger, and out of it again, over the times of the game's graphs (1hm_behavior, 0_master:
 * attackStart, bowAttackStart, StaggerPlayer 0.05 s, blockStart 0.1, bashStart 0.05 out of a guard and else 0.2; attackStop,
 * blockStop, staggerStop 0.2, from the end on). The engine began to leave a blow before its end, and a guard let down was gone
 * from one picture to the next: what had ended was not drawn any more. */
static struct { u32 act; f32 t, w, in; } KO;
static int kes_lingers(u32 a) { return (a >= OSK_BODY_ACT_ATTACK_R && a <= OSK_BODY_ACT_STAGGER) || (a >= OSK_BODY_ACT_BOW_DRAW && a <= OSK_BODY_ACT_BASH_POWER); }
static f32 kes_act_in(u32 was, u32 a) {
    const int guard = was == OSK_BODY_ACT_BLOCK || was == OSK_BODY_ACT_BLOCK_HIT;
    switch (a) {
    case OSK_BODY_ACT_POWER: return was == OSK_BODY_ACT_ATTACK_R || was == OSK_BODY_ACT_ATTACK_L ? 0.09f : 0.05f;
    case OSK_BODY_ACT_BLOCK: return guard || was >= OSK_BODY_ACT_BASH_INTRO ? 0.2f : 0.1f; /* (blockHitStop, bashRelease) */
    case OSK_BODY_ACT_BASH_INTRO: case OSK_BODY_ACT_BASH: case OSK_BODY_ACT_BASH_POWER: return guard || was >= OSK_BODY_ACT_BASH_INTRO ? 0.05f : 0.2f;
    default: return 0.05f;
    }
}
static int kes_act_step(const OskBodyFrame *f, f32 dt) { /* 0: the engine's way */
    const u32 a = f->action;
    if (!a && KO.act) {
        KO.t += dt, KO.w -= dt * 5.f;
        if (KO.w <= 0.f || B.riding) KO.w = 0.f, KO.act = 0;
        B.act_w = kes_ease(KO.w);
        return 1;
    }
    if (!kes_lingers(a) || B.riding) {
        KO.act = 0, KO.w = B.act_w;
        return 0;
    }
    if (KO.act != a || f->action_t < KO.t) {
        KO.in = kes_act_in(KO.act, a);
        if (KO.act && KO.act != a && KO.w > 0.f && B.from_w >= 1.f) B.from_act = KO.act, B.from_t = KO.t, B.from_len = KO.in, B.from_w = 0.f;
    }
    KO.act = a, KO.t = f->action_t;
    KO.w = fminf(KO.w + dt / KO.in, 1.f);
    B.act_w = kes_ease(KO.w);
    return 1;
}
static const OskBodyFrame *kes_act_frame(const OskBodyFrame *f) { /* with what he comes out of */
    static OskBodyFrame out;
    if (f->action || !KO.act) return f;
    out = *f, out.action = KO.act, out.action_t = KO.t;
    return &out;
}
/* moveStart, moveStop: the first person's arms take longer */
static f32 kes_walk_rate(const OskBodyFrame *f, f32 want) {
    return f->first_person ? (f->weapon_drawn ? 1.f / 0.35f : 4.f) : want > B.walk_w ? 5.f : 1.f / 0.3f;
}
/* Returns 1 while he counts as on the ground. */
static int kes_air_step(const OskBodyFrame *f, f32 dt) {
    if (f->jumped) KA.jumped = 1, KA.top = f->pos[2], KA.fast = f->speed > 5.f, B.t_air = 0.f;
    int ground = 1;
    if (f->grounded || f->swimming) {
        /* a drop he could have stepped down is no landing */
        if (!B.was_grounded && !f->swimming && (KA.jumped || KA.top - f->pos[2] > 40.f)) KA.land = 1, B.t_land = 0.f;
        if (f->swimming) KA.land = 0;
        KA.jumped = 0, KA.top = f->pos[2], B.air_grace = 0.f;
    } else {
        if (f->pos[2] > KA.top) KA.top = f->pos[2];
        if (!KA.jumped && B.was_grounded) B.t_air = 1e3f, KA.fast = f->speed > 5.f; /* off a ledge: at once the fall */
        B.air_grace += dt, B.t_air += dt;
        ground = !KA.jumped && B.air_grace < 0.4f && KA.top - f->pos[2] < 24.f;
        if (!ground) KA.land = 0;
    }
    if (f->speed > 5.f) {
        const f32 k = ground ? 1.f : fminf(dt * 5.f, 1.f);
        KA.x += (sinf(f->move_dir) - KA.x) * k, KA.y += (cosf(f->move_dir) - KA.y) * k;
    }
    B.t_land += dt;
    B.land_w = KA.land ? fminf(B.t_land / 0.1f, 1.f) * (1.f - kes_ease((B.t_land - 0.0667f) / 0.6f)) : 0.f;
    if (B.land_w <= 0.f && B.t_land > 0.1f) KA.land = 0;
    return ground;
}
/* A clip and its sideways fellow, by the way he goes: ahead and back share one (JumpFastDirectionalBlend and the like). */
static void kes_air_clip(const BRig *r, const OskAnimClip *ahead, int right, int left, f32 t, int loop, OskAnimPose *out, OskAnimPose *tmp) {
    osk_anim_pose_bind(&r->skel, out);
    osk_anim_sample(ahead, osk_anim_time(ahead, t, loop), out);
    const int s = KA.x > 0.f ? right : left;
    if (r == &B.r3 && KA.fast && KA.mem[s]) {
        const f32 w = fabsf(atan2f(KA.x, fabsf(KA.y))) * (2.f / 3.14159265f);
        if (w > 0.02f) {
            osk_anim_pose_bind(&r->skel, tmp);
            osk_anim_sample(&KA.clip[s], osk_anim_time(&KA.clip[s], t, loop), tmp);
            osk_anim_blend(out, out, tmp, w, r->skel.bone_count);
        }
    }
    if (r->tail0 >= 0) osk_tails_sample(ahead, osk_anim_time(ahead, t, loop), B.t_idle, out);
}
static void kes_turn_pose(const BRig *r, OskAnimPose *to, OskAnimPose *a);
static void kes_air_blend(const BRig *r, int armed, OskAnimPose *to, const OskAnimPose *src, f32 w, OskAnimPose *save) {
    const u32 n = r->skel.bone_count;
    if (r == &B.r3 && armed && B.stance != OSK_STANCE_FISTS) {
        *save = *to;
        osk_anim_blend(to, to, src, w, n);
        blend_masked(to, save, 0.82f, r->arms, n); /* keep weapon/shield/bow stance on arms while legs & torso jump/land */
    } else {
        osk_anim_blend(to, to, src, w, n);
    }
}
static void kes_air_pose(const BRig *r, int armed, OskAnimPose *to, OskAnimPose *a, OskAnimPose *b, OskAnimPose *tmp) {
    const u32 n = r->skel.bone_count;
    kes_turn_pose(r, to, a);
    if (B.air_w > 0.f && (r->have[CL_JUMP] || r->have[CL_FALL])) {
        const int fast = r == &B.r3 && KA.fast && KA.mem[KA_JUMP];
        const f32 at = fast ? 0.3167f : 0.8333f; /* JumpFall, JumpFallDirectional */
        f32 w = !r->have[CL_FALL] ? 0.f : !fast && !r->have[CL_JUMP] ? 1.f : kes_ease((B.t_air - at) * 2.f);
        if (w < 1.f) {
            if (fast) kes_air_clip(r, &KA.clip[KA_JUMP], KA_JUMP_R, KA_JUMP_L, B.t_air, 0, a, tmp);
            else sample_into(r, CL_JUMP, B.t_air, 0, a);
        }
        if (w > 0.f) {
            kes_air_clip(r, &r->clip[CL_FALL], KA_FALL_R, KA_FALL_L, B.t_air > 900.f ? B.t_air - 1e3f : B.t_air - at, 1, b, tmp);
            if (w < 1.f) osk_anim_blend(a, a, b, w, n);
        }
        kes_air_blend(r, armed, to, w < 1.f ? a : b, B.air_w, tmp);
    }
    if (B.land_w > 0.f && r->have[CL_LAND]) {
        kes_air_clip(r, &r->clip[CL_LAND], KA_LAND_R, KA_LAND_L, B.t_land, 0, a, tmp);
        kes_air_blend(r, armed, to, a, B.land_w, tmp);
    }
}

/* Who stands with his weapon away can be looked at from all around, his body turns once he goes (the third person's free
 * rotation in the game); the engine turned him with every look. With the weapon out he does turn, and now steps while he does:
 * the engine spun him like a statue. */
static u8 s_kes_look;
void kes_body_look(int around) { s_kes_look = (u8)around; }
static f32 kes_wrap(f32 a) { return a - 6.2831853f * floorf(a / 6.2831853f + 0.5f); }
static f32 kes_facing(const OskBodyFrame *f, f32 dt) {
    const int own = f->clip || f->clip1 || f->mix || f->ride || f->swimming || f->first_person || f->hidden;
    const int stands = f->speed < 5.f && f->grounded && !own;
    if (own || !KA.on) KA.yaw = f->heading;
    else if (!s_kes_look || !stands || f->weapon_drawn || f->action != OSK_BODY_ACT_NONE) {
        const f32 d = kes_wrap(f->heading - KA.yaw), k = 1.f - expf(-14.f * dt);
        KA.yaw = fabsf(d) < 0.02f || f->weapon_drawn ? f->heading : kes_wrap(KA.yaw + d * k);
    }
    const f32 d = KA.on ? kes_wrap(KA.yaw - KA.last) : 0.f;
    KA.on = 1, KA.last = KA.yaw;
    KA.rate += ((dt > 1e-4f && fabsf(d) < 1.f ? d / dt : 0.f) - KA.rate) * fminf(dt * 12.f, 1.f);
    const f32 fast = fabsf(KA.rate);
    int turns = stands && fast > (KA.turn_w > 0.f ? 0.25f : 0.5f);
    if (turns) {
        const int magic = BH.magic[0] || BH.magic[1];
        const u8 set = f->sneaking ? 5 : !f->weapon_drawn ? 0 : magic ? 4 : B.stance == OSK_STANCE_BOW ? 3
                 : B.stance == OSK_STANCE_GREATSWORD || B.stance == OSK_STANCE_TWO_HANDED ? 2 : 1;
        const u8 left = KA.rate < 0.f; /* (clockwise is to the right) */
        if (KA.turn_w <= 0.f) KA.set = set, KA.turn = left;
        else if (KA.set != set || KA.turn != left) turns = 0; /* the other way about: these steps end first */
    }
    KA.turn_w = approach(KA.turn_w, turns ? 1.f : 0.f, stands ? 5.f : 10.f, dt);
    /* a clip turns by half a circle in its time */
    const OskAnimClip *c = &KA.clip[KA_TURN + KA.set * 2 + KA.turn];
    if (KA.turn_w <= 0.f || !KA.mem[KA_TURN + KA.set * 2 + KA.turn]) KA.turn_t = 0.f;
    else KA.turn_t += dt * fminf(fmaxf(fast * c->duration / 3.14159265f, 0.5f), 2.f);
    return KA.yaw;
}
static void kes_turn_pose(const BRig *r, OskAnimPose *to, OskAnimPose *a) {
    const int k = KA_TURN + KA.set * 2 + KA.turn;
    if (r != &B.r3 || KA.turn_w <= 0.f || !KA.mem[k]) return;
    const f32 at = osk_anim_time(&KA.clip[k], KA.turn_t, 1);
    osk_anim_pose_bind(&r->skel, a);
    osk_anim_sample(&KA.clip[k], at, a);
    if (r->tail0 >= 0) osk_tails_sample(&r->clip[CL_IDLE], at, B.t_idle, a);
    osk_anim_blend(to, to, a, kes_ease(KA.turn_w) * (1.f - B.walk_w), r->skel.bone_count);
}

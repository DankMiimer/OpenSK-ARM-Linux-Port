/* The end of quest/quest_more.c: what scripts ask for and OpenSK-Vita noted, but nobody saw.
 *   ash piles       Actor.AttachAshPile (what fire and lightning leave, ghosts, dragon priests, the reanimated): the body vanished and
 *                   nothing lay there. The pile is a thing of its own; it is searched through the body, which is still there, unseen
 *   script wear     what Actor.EquipItem and UnequipItem did (kes_wear.h)
 *   abilities       what creatures are born with: glowing eyes, trails, powers
 *   hooks           ObjectReference.MoveToNode: weapon racks, plaques, the flags of the war maps
 *   stray spells    who takes one ill */
#include <osk/records_ui.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

u32 kes_script_wear(const OskQuestSys *qs, u32 ref, int on, u32 *item, u32 cap) {
    u32 n = 0, b;
    for (u32 i = 0; ref && i < qs->kv_cap && n < cap; i++)
        if (qs->kv[i].kind && osk_q_kv_slot_ab(&qs->kv[i], KV_EQUIP, ref, &b) && b && (qs->kv[i].val != 0) == (on != 0)) item[n++] = b;
    return n;
}

int kes_is_ash(u32 base) { /* DefaultAshPile1, 2, Ghost, Ice, DarkGhost, GhostBlack */
    return base == 0x1Bu || base == 0x22u || base == 0x101048u || base == 0x1069E4u || base == 0x10C649u || base == 0x10D6EFu;
}
/* The thing that lies there for a body, 0 = none. */
static u32 ash_of(const OskQuestSys *qs, u32 body) {
    for (u32 i = 0; qs && body && i < qs->kv_cap; i++)
        if (qs->kv[i].kind == KV_COMMANDER && qs->kv[i].val == body && kes_is_ash(osk_quest_dynamic_base(qs, qs->kv[i].a))) return qs->kv[i].a;
    return 0;
}
/* What the pile is called, on the prompt. */
int kes_ash_name(OskQuestSys *qs, u32 body, char *out, u32 cap) {
    const u32 ash = qs && osk_quest_actor_state(qs, body) & OSK_QAS_ASH_PILE ? ash_of(qs, body) : 0;
    OskRecUnam u;
    if (!ash || !qs->cb.form_row || !qs->cb.form_row(qs->cb.user, OSK_FOURCC('U', 'N', 'A', 'M'), osk_quest_dynamic_base(qs, ash), &u, sizeof u) || !u.name) return 0;
    const char *s = osk_q_str(qs, u.name);
    if (s && s[0]) snprintf(out, cap, "%s", s);
    return s && s[0];
}
/* The body went on falling and rolled away: the pile lies where it does, since the pile is searched through the body. */
void kes_ash_follow(OskQuestSys *qs, u32 body, const f32 pos[3]) {
    const u32 ash = osk_quest_actor_state(qs, body) & OSK_QAS_ASH_PILE ? ash_of(qs, body) : 0;
    f32 p[3], rot[3];
    u32 w = 0, cl = 0;
    if (!ash || !osk_q_ref_loc(qs, ash, p, rot, &w, &cl) || hypotf(p[0] - pos[0], p[1] - pos[1]) < 12.f) return;
    place(qs, ash, pos, rot, w, cl);
}
int kes_ash_pile(OskQuestSys *qs, u32 body, u32 base, const f32 pos[3], f32 heading) {
    if (!base) base = 0x1Bu;
    if (!kes_is_ash(base) || ash_of(qs, body)) return 0;
    const u32 ash = osk_quest_spawn(qs, base, pos, heading, 0);
    u32 *k = ash ? osk_q_kv(qs, KV_COMMANDER, ash, 0, 1) : NULL;
    if (k) *k = body;
    return ash != 0;
}
/* They live again: whole, to be seen, and the pile is gone. */
void kes_ash_gone(OskQuestSys *qs, u32 body) {
    if (!(osk_quest_actor_state(qs, body) & OSK_QAS_ASH_PILE)) return;
    for (u32 ash; (ash = ash_of(qs, body)) != 0;) {
        RefState *r = osk_q_ref(qs, ash, 0);
        osk_q_kv_remove(qs, KV_COMMANDER, ash, 0);
        if (r) r->flags |= RS_DELETED, osk_q_bump_enable_gen(qs);
    }
    osk_quest_set_actor_state(qs, body, OSK_QAS_ASH_PILE, 0);
    osk_q_x_set(qs, body, OSK_QX_ALPHA, 0);
}

/* The abilities creatures are born with (the race's list and their own). OpenSK-Vita started the scripts of those with a shader
 * only: no draugr's eyes shone, no flame atronach burnt, a spriggan called no animals, a wisp mother made no shades and nothing
 * told an ability's scripts that its owner was struck or died. They run while the actor is loaded and awake (DraugrFXScript and
 * the like ask GetSleepState, and look again when it gets up). */
int kes_ability(OskQuestSys *qs, u32 who, u32 mgef, int on); /* the end of quest/quest_ai.c; on -1: without a word to its scripts */
void kes_ability_list(OskQuestSys *qs);
#define KES_LIVES 96u
static struct KesLife { u32 ref, npc; u8 died, seen; } s_life[KES_LIVES];
void kes_abilities_reset(void) { memset(s_life, 0, sizeof s_life); } /* a new game, a loaded save */
static u32 life_effects(OskQuestSys *qs, u32 ref, u32 npc, u32 *mgef, u32 cap) {
    if (!qs->cb.form_row || !qs->cb.form_list || !qs->bind) return 0;
    const u32 own = osk_q_ref_base(qs, ref);
    const OskRecNpc *l = osk_q_npc_part(qs, own ? own : npc, OSK_TPL_SPELL_LIST), *t = osk_q_npc_part(qs, own ? own : npc, OSK_TPL_TRAITS);
    u32 race = own ? osk_q_race_of(qs, ref) : 0;
    if (!l && npc) l = osk_q_npc_part(qs, npc, OSK_TPL_SPELL_LIST);
    if (!t && npc) t = osk_q_npc_part(qs, npc, OSK_TPL_TRAITS);
    if (!race && t) race = t->race;
    const OskRecRace *r = race && qs->t.race ? (const OskRecRace *)osk_rec_find(qs->t.race, race) : NULL;
    const u32 *sp[2] = {l ? osk_q_list(qs->t.npc, l->spells, 1) : NULL, r ? osk_q_list(qs->t.race, r->spells, 1) : NULL};
    const u32 ns[2] = {sp[0] ? l->spells.count : 0, sp[1] ? r->spells.count : 0};
    u32 n = 0;
    for (u32 k = 0; k < 2; k++)
        for (u32 i = 0; i < ns[k]; i++) {
            OskRecSpel s;
            u32 e[4 * 8];
            if (!qs->cb.form_row(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), sp[k][i], &s, sizeof s) || s.type != OSK_SPEL_ABILITY) continue;
            const u32 ne = qs->cb.form_list(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), s.effects, 4, e, 8);
            for (u32 j = 0; j < ne && n < cap; j++) {
                OskRecMgef m;
                if (s.cond_mask >> j & 1u || !osk_script_bindings_find(qs->bind, e[4 * j]) ||
                    !qs->cb.form_row(qs->cb.user, OSK_FOURCC('M', 'G', 'E', 'F'), e[4 * j], &m, sizeof m) || m.conditions || (!k && m.hit_shader))
                    continue; /* (osk_quest_actor_visual_abilities starts those) */
                mgef[n++] = e[4 * j];
            }
        }
    return n;
}
static void life_all(OskQuestSys *qs, const struct KesLife *l, int on) {
    u32 e[12];
    const u32 n = life_effects(qs, l->ref, l->npc, e, 12);
    for (u32 i = 0; i < n; i++) kes_ability(qs, l->ref, e[i], on);
}
/* Who is loaded now: how = 0 waits or sleeps, 1 awake, 2 dead. Twice a second. */
void kes_abilities(OskQuestSys *qs, const u32 *ref, const u32 *npc, const u8 *how, u32 n) {
    for (u32 k = 0; k < KES_LIVES; k++) s_life[k].seen = 0;
    for (u32 i = 0; i < n; i++) {
        struct KesLife *l = NULL, *spare = NULL;
        for (u32 k = 0; k < KES_LIVES && !l; k++)
            if (s_life[k].ref == ref[i]) l = &s_life[k];
            else if (!s_life[k].ref && !spare) spare = &s_life[k];
        if (l) {
            l->seen = 1;
            if (how[i] == 2) l->died = 1;
            else if (l->died) life_all(qs, l, -1), l->died = 0, life_all(qs, l, 1); /* lives again */
            continue;
        }
        if (how[i] != 1 || !spare) continue;
        *spare = (struct KesLife){ref[i], npc[i], 0, 1};
        life_all(qs, spare, 1);
    }
    for (u32 k = 0; k < KES_LIVES; k++)
        if (s_life[k].ref && !s_life[k].seen) {
            life_all(qs, &s_life[k], s_life[k].died ? -1 : 0);
            memset(&s_life[k], 0, sizeof s_life[k]);
        }
    kes_ability_list(qs);
}
/* What SetScale made of somebody, 0 = nothing. */
f32 kes_script_scale(const OskQuestSys *qs, u32 ref) {
    const u32 s = qs && ref ? osk_q_x(qs, ref, OSK_QX_SCALE) : 0;
    return s ? bits_f(s) : 0.f;
}

/* ObjectReference.MoveToNode: the hooks of weapon racks and plaques (WeaponRackActivateSCRIPT puts every weapon there, the inns'
 * and shops' own as well as the player's), which lay at the foot of the rack; and the flags on the jarls'
 * war maps (CWMapActivatorScript), which all stood in one spot. Where the nodes are in the model, by its base. */
static const struct { u8 rack; const char *kind; f32 at[3], r[9]; } kRackPivot[] = {
    {0, "Sword", {0.00f, 4.64f, 112.00f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, 1.000f, 0.000f, -1.000f, 0.000f}},
    {0, "Mace", {0.00f, 4.64f, 107.73f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, 1.000f, 0.000f, -1.000f, 0.000f}},
    {0, "BattleAxe", {0.00f, 5.35f, 83.45f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, -1.000f, 0.000f, 1.000f, 0.000f}},
    {0, "GreatSword", {0.00f, 4.64f, 115.17f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, 1.000f, 0.000f, -1.000f, 0.000f}},
    {0, "Warhammer", {0.00f, 5.41f, 77.56f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.078f, -0.997f, 0.000f, 0.997f, 0.078f}},
    {0, "WarAxe", {0.00f, 4.64f, 76.73f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, -1.000f, 0.000f, 1.000f, 0.000f}},
    {0, "Bow", {5.92f, 5.96f, 95.84f}, {0.980f, 0.199f, 0.000f, 0.000f, 0.000f, 1.000f, 0.199f, -0.980f, 0.000f}},
    {0, "Staff", {0.00f, 5.69f, 89.41f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, -1.000f, 0.000f, 1.000f, 0.000f}},
    {0, "Dagger", {0.00f, 4.36f, 98.48f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.096f, 0.995f, 0.000f, -0.995f, 0.096f}},
    {1, "Sword", {-31.09f, 2.63f, 0.00f}, {0.000f, 1.000f, 0.000f, 0.000f, 0.000f, 1.000f, 1.000f, 0.000f, 0.000f}},
    {1, "Mace", {11.87f, 2.63f, 0.23f}, {0.000f, -1.000f, 0.000f, 0.000f, 0.000f, 1.000f, -1.000f, 0.000f, 0.000f}},
    {1, "BattleAxe", {-10.13f, 3.33f, -6.30f}, {0.284f, 0.959f, 0.000f, 0.000f, 0.000f, -1.000f, -0.959f, 0.284f, 0.000f}},
    {1, "GreatSword", {-30.18f, 2.63f, 0.23f}, {0.000f, 1.000f, 0.000f, 0.000f, 0.000f, 1.000f, 1.000f, 0.000f, 0.000f}},
    {1, "Warhammer", {21.22f, 3.40f, -5.00f}, {0.292f, -0.956f, 0.000f, 0.000f, 0.000f, -1.000f, 0.956f, 0.292f, 0.000f}},
    {1, "WarAxe", {-13.26f, 2.63f, -6.34f}, {0.301f, 0.954f, 0.000f, 0.000f, 0.000f, -1.000f, -0.954f, 0.301f, 0.000f}},
    {1, "Bow", {-0.00f, 3.94f, -0.27f}, {0.000f, 1.000f, 0.000f, 0.000f, 0.000f, 1.000f, 1.000f, 0.000f, 0.000f}},
    {1, "Staff", {21.22f, 3.40f, -5.00f}, {0.292f, -0.956f, 0.000f, 0.000f, 0.000f, -1.000f, 0.956f, 0.292f, 0.000f}},
    {1, "Dagger", {-11.46f, 3.41f, 0.23f}, {0.000f, 0.995f, -0.096f, 0.000f, 0.096f, 0.995f, 1.000f, 0.000f, 0.000f}},
    {2, "Sword", {20.00f, 3.15f, 31.76f}, {0.831f, -0.556f, 0.000f, 0.000f, 0.000f, 1.000f, -0.556f, -0.831f, 0.000f}},
    {2, "Mace", {14.00f, 4.05f, 6.09f}, {-0.565f, 0.701f, 0.435f, 0.701f, 0.131f, 0.701f, 0.435f, 0.701f, -0.565f}},
    {2, "BattleAxe", {-0.00f, 3.33f, -0.30f}, {0.707f, 0.707f, 0.000f, 0.000f, 0.000f, -1.000f, -0.707f, 0.707f, 0.000f}},
    {2, "GreatSword", {24.00f, 3.59f, 36.68f}, {0.831f, -0.556f, 0.000f, 0.000f, 0.000f, 1.000f, -0.556f, -0.831f, 0.000f}},
    {2, "Warhammer", {-0.00f, 3.40f, -7.56f}, {0.707f, 0.707f, 0.000f, 0.000f, 0.000f, -1.000f, -0.707f, 0.707f, 0.000f}},
    {2, "WarAxe", {14.00f, 4.05f, 6.09f}, {0.707f, 0.707f, 0.000f, 0.000f, 0.000f, -1.000f, -0.707f, 0.707f, 0.000f}},
    {2, "Staff", {16.00f, 3.40f, 7.63f}, {0.707f, 0.707f, 0.000f, 0.000f, 0.000f, -1.000f, -0.707f, 0.707f, 0.000f}},
    {3, "Sword", {-20.00f, 3.15f, 31.76f}, {0.831f, 0.556f, 0.000f, 0.000f, 0.000f, 1.000f, 0.556f, -0.831f, 0.000f}},
    {3, "Mace", {-13.99f, 4.05f, 6.09f}, {-0.537f, -0.551f, 0.639f, 0.701f, 0.131f, 0.701f, -0.470f, 0.824f, 0.316f}},
    {3, "BattleAxe", {-0.00f, 3.33f, -0.30f}, {-0.707f, -0.707f, 0.000f, 0.000f, 0.000f, 1.000f, -0.707f, 0.707f, 0.000f}},
    {3, "GreatSword", {-24.00f, 3.59f, 36.68f}, {0.831f, 0.556f, 0.000f, 0.000f, 0.000f, 1.000f, 0.556f, -0.831f, 0.000f}},
    {3, "Warhammer", {-0.00f, 3.40f, -7.56f}, {0.707f, -0.707f, 0.000f, 0.000f, 0.000f, -1.000f, 0.707f, 0.707f, 0.000f}},
    {3, "WarAxe", {-14.00f, 4.05f, 6.01f}, {0.831f, -0.556f, 0.000f, 0.000f, 0.000f, -1.000f, 0.556f, 0.831f, 0.000f}},
    {3, "Staff", {-16.00f, 3.40f, 7.63f}, {-0.707f, -0.707f, 0.000f, 0.000f, 0.000f, 1.000f, -0.707f, 0.707f, 0.000f}},
    {4, "Shield", {-0.00f, 4.27f, -0.00f}, {1.000f, 0.000f, 0.000f, 0.000f, 0.000f, -1.000f, 0.000f, 1.000f, 0.000f}},
    {5, "Dagger", {11.22f, -0.32f, 6.68f}, {0.000f, -1.000f, 0.000f, 0.937f, 0.000f, -0.350f, 0.350f, 0.000f, 0.937f}},
    {6, "Warhammer", {-17.22f, -6.93f, 61.69f}, {-0.292f, 0.956f, 0.000f, 0.940f, 0.287f, 0.182f, 0.174f, 0.053f, -0.983f}},
    {6, "Bow", {-1.97f, -1.98f, 59.88f}, {0.000f, -1.000f, 0.000f, 0.956f, 0.000f, -0.292f, 0.292f, 0.000f, 0.956f}},
    {6, "GreatSword", {35.90f, -1.65f, 59.96f}, {0.000f, -1.000f, 0.000f, 0.983f, 0.000f, -0.182f, 0.182f, 0.000f, 0.983f}},
    {6, "Mace", {-7.86f, -1.65f, 62.57f}, {0.000f, 1.000f, 0.000f, -0.824f, 0.000f, 0.566f, 0.566f, 0.000f, 0.824f}},
    {6, "Sword", {35.09f, -1.87f, 59.92f}, {0.000f, -1.000f, 0.000f, 0.983f, 0.000f, -0.182f, 0.182f, 0.000f, 0.983f}},
    {6, "Dagger", {9.82f, -1.51f, 59.23f}, {0.000f, -1.000f, 0.000f, 0.983f, 0.000f, -0.182f, 0.182f, 0.000f, 0.983f}},
    {6, "WarAxe", {17.27f, -8.10f, 58.76f}, {-0.301f, -0.954f, 0.000f, -0.938f, 0.296f, 0.182f, -0.174f, 0.055f, -0.983f}},
    {6, "BattleAxe", {14.13f, -8.19f, 59.46f}, {-0.284f, -0.959f, 0.000f, -0.943f, 0.279f, 0.182f, -0.175f, 0.052f, -0.983f}},
    {7, "CapSolitude", {-22.83f, 35.36f, 0.00f}, {0.952f, 0.246f, 0.181f, -0.266f, 0.959f, 0.096f, -0.150f, -0.140f, 0.979f}},
    {7, "CapWinterhold", {35.08f, 33.50f, 0.00f}, {0.916f, 0.398f, -0.047f, -0.389f, 0.912f, 0.133f, 0.096f, -0.104f, 0.990f}},
    {7, "CapWindhelm", {42.69f, 13.59f, 0.00f}, {0.906f, 0.422f, 0.015f, -0.423f, 0.906f, 0.032f, 0.000f, -0.035f, 0.999f}},
    {7, "CapRiften", {57.35f, -30.84f, 0.00f}, {0.878f, 0.461f, -0.129f, -0.467f, 0.884f, -0.020f, 0.105f, 0.078f, 0.991f}},
    {7, "CapWhiterun", {7.07f, -0.43f, 0.00f}, {0.827f, 0.562f, -0.019f, -0.558f, 0.824f, 0.097f, 0.070f, -0.070f, 0.995f}},
    {7, "CapFalkreath", {-10.37f, -28.57f, 0.00f}, {0.877f, 0.466f, 0.115f, -0.476f, 0.875f, 0.086f, -0.061f, -0.130f, 0.990f}},
    {7, "CapMorthal", {-12.85f, 21.13f, 0.00f}, {0.996f, -0.008f, -0.087f, 0.000f, 0.995f, -0.096f, 0.087f, 0.095f, 0.992f}},
    {7, "CapMarkarth", {-57.32f, 2.30f, 0.00f}, {0.933f, -0.316f, -0.173f, 0.328f, 0.943f, 0.051f, 0.147f, -0.105f, 0.984f}},
    {7, "TownKarthwasten", {-46.80f, 10.56f, 0.00f}, {0.930f, 0.367f, 0.000f, -0.367f, 0.930f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "TownDragonBridge", {-34.20f, 28.57f, 0.00f}, {0.911f, 0.406f, 0.070f, -0.411f, 0.908f, 0.087f, -0.028f, -0.108f, 0.994f}},
    {7, "TownRorikstead", {-29.65f, 0.53f, 0.00f}, {0.943f, 0.334f, 0.000f, -0.334f, 0.943f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "TownHelgen", {5.23f, -27.83f, 0.00f}, {0.954f, 0.284f, -0.100f, -0.282f, 0.959f, 0.030f, 0.105f, 0.000f, 0.995f}},
    {7, "TownIvarstead", {23.19f, -23.50f, 0.00f}, {0.903f, 0.431f, 0.000f, -0.431f, 0.903f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "TownShorsStone", {53.77f, -21.46f, 0.00f}, {0.943f, -0.334f, 0.000f, 0.334f, 0.943f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "TownRiverwood", {4.91f, -17.03f, 0.00f}, {0.874f, -0.477f, 0.092f, 0.475f, 0.879f, 0.050f, -0.105f, 0.000f, 0.995f}},
    {7, "FortSungard", {-25.65f, -9.81f, 0.00f}, {0.951f, -0.309f, 0.000f, 0.309f, 0.951f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "FortGreymoor", {-3.09f, -4.76f, 0.00f}, {0.566f, -0.824f, 0.000f, 0.824f, 0.566f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "FortHraggstad", {-38.45f, 36.54f, 0.00f}, {0.881f, -0.403f, -0.249f, 0.442f, 0.889f, 0.123f, 0.172f, -0.219f, 0.961f}},
    {7, "FortDunstad", {7.83f, 19.95f, 0.00f}, {1.000f, 0.000f, 0.000f, 0.000f, 1.000f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "FortKastav", {36.13f, 17.04f, 0.00f}, {0.932f, -0.361f, 0.021f, 0.352f, 0.918f, 0.185f, -0.086f, -0.165f, 0.983f}},
    {7, "FortAmol", {33.40f, -7.22f, 0.00f}, {0.809f, -0.588f, 0.000f, 0.588f, 0.809f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "FortGreenwall", {54.86f, -25.04f, 0.00f}, {0.910f, 0.415f, 0.000f, -0.415f, 0.910f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {7, "FortNeugrad", {8.81f, -30.43f, 0.00f}, {0.874f, -0.481f, 0.067f, 0.463f, 0.867f, 0.185f, -0.147f, -0.131f, 0.981f}},
    {7, "CapDawnStar", {10.12f, 34.47f, 0.00f}, {0.995f, 0.000f, 0.105f, -0.017f, 0.986f, 0.164f, -0.103f, -0.165f, 0.981f}},
    {7, "FortSnowhawk", {-22.55f, 22.50f, -0.24f}, {0.913f, -0.403f, -0.061f, 0.407f, 0.889f, 0.213f, -0.032f, -0.219f, 0.975f}},
    {8, "CapSolitude", {-22.79f, 35.90f, 0.00f}, {0.952f, 0.246f, 0.181f, -0.266f, 0.959f, 0.096f, -0.150f, -0.140f, 0.979f}},
    {8, "CapWinterhold", {34.90f, 33.25f, 0.00f}, {0.916f, 0.398f, -0.047f, -0.389f, 0.912f, 0.133f, 0.096f, -0.104f, 0.990f}},
    {8, "CapWindhelm", {42.68f, 13.38f, 0.00f}, {0.906f, 0.422f, 0.015f, -0.423f, 0.906f, 0.032f, 0.000f, -0.035f, 0.999f}},
    {8, "CapRiften", {57.77f, -30.79f, 0.00f}, {0.878f, 0.461f, -0.129f, -0.467f, 0.884f, -0.020f, 0.105f, 0.078f, 0.991f}},
    {8, "CapWhiterun", {7.19f, -0.58f, 0.00f}, {0.827f, 0.562f, -0.019f, -0.558f, 0.824f, 0.097f, 0.070f, -0.070f, 0.995f}},
    {8, "CapFalkreath", {-10.42f, -28.59f, 0.00f}, {0.877f, 0.466f, 0.115f, -0.476f, 0.875f, 0.086f, -0.061f, -0.130f, 0.990f}},
    {8, "CapMorthal", {-12.74f, 21.07f, 0.00f}, {0.996f, -0.008f, -0.087f, 0.000f, 0.995f, -0.096f, 0.087f, 0.095f, 0.992f}},
    {8, "CapMarkarth", {-57.53f, 2.47f, 0.00f}, {0.933f, -0.316f, -0.173f, 0.328f, 0.943f, 0.051f, 0.147f, -0.105f, 0.984f}},
    {8, "TownKarthwasten", {-46.80f, 10.44f, 0.00f}, {0.930f, 0.367f, 0.000f, -0.367f, 0.930f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "TownDragonBridge", {-34.20f, 28.45f, 0.00f}, {0.911f, 0.406f, 0.070f, -0.411f, 0.908f, 0.087f, -0.028f, -0.108f, 0.994f}},
    {8, "TownRorikstead", {-29.65f, 0.40f, 0.00f}, {0.943f, 0.334f, 0.000f, -0.334f, 0.943f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "TownHelgen", {5.23f, -27.95f, 0.00f}, {0.954f, 0.284f, -0.100f, -0.282f, 0.959f, 0.030f, 0.105f, 0.000f, 0.995f}},
    {8, "TownIvarstead", {23.19f, -23.63f, 0.00f}, {0.903f, 0.431f, 0.000f, -0.431f, 0.903f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "TownShorsStone", {53.77f, -21.58f, 0.00f}, {0.943f, -0.334f, 0.000f, 0.334f, 0.943f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "TownRiverwood", {4.91f, -17.15f, 0.00f}, {0.874f, -0.477f, 0.092f, 0.475f, 0.879f, 0.050f, -0.105f, 0.000f, 0.995f}},
    {8, "FortSungard", {-25.65f, -9.93f, 0.00f}, {0.951f, -0.309f, 0.000f, 0.309f, 0.951f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "FortGreymoor", {-3.09f, -4.88f, 0.00f}, {0.566f, -0.824f, 0.000f, 0.824f, 0.566f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "FortHraggstad", {-38.45f, 36.42f, 0.00f}, {0.881f, -0.403f, -0.249f, 0.442f, 0.889f, 0.123f, 0.172f, -0.219f, 0.961f}},
    {8, "FortDunstad", {7.83f, 19.83f, 0.00f}, {1.000f, 0.000f, 0.000f, 0.000f, 1.000f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "FortKastav", {36.13f, 16.92f, 0.00f}, {0.932f, -0.361f, 0.021f, 0.352f, 0.918f, 0.185f, -0.086f, -0.165f, 0.983f}},
    {8, "FortAmol", {33.40f, -7.34f, 0.00f}, {0.809f, -0.588f, 0.000f, 0.588f, 0.809f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "FortGreenwall", {54.86f, -25.16f, 0.00f}, {0.910f, 0.415f, 0.000f, -0.415f, 0.910f, 0.000f, 0.000f, 0.000f, 1.000f}},
    {8, "FortNeugrad", {8.81f, -30.55f, 0.00f}, {0.874f, -0.481f, 0.067f, 0.463f, 0.867f, 0.185f, -0.147f, -0.131f, 0.981f}},
    {8, "CapDawnStar", {10.12f, 34.20f, 0.00f}, {0.995f, 0.000f, 0.105f, -0.017f, 0.986f, 0.164f, -0.103f, -0.165f, 0.981f}},
    {8, "FortSnowhawk", {-22.67f, 22.02f, -0.17f}, {0.913f, -0.403f, -0.061f, 0.407f, 0.889f, 0.213f, -0.032f, -0.219f, 0.975f}},
};
static const struct { u32 base; u8 rack; } kRack[] = {
    {0x0008AF5Bu, 0}, {0x0006A4A3u, 0}, {0x0006ABBDu, 0}, {0x00084CF2u, 1}, {0x001019BCu, 1}, {0x000DB2A3u, 1}, {0x000E49BAu, 2}, {0x000E49C8u, 2},
    {0x000E49BCu, 3}, {0x000E49CCu, 3}, {0x0007400Du, 4}, {0x000E49CAu, 4}, {0x000D505Bu, 5}, {0x000E946Eu, 6},
    {0x000F083Au, 7}, {0x000F0874u, 8},
};
static int is_rack(u32 base) {
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kRack); i++) if (kRack[i].base == base) return kRack[i].rack < 7u;
    return 0;
}
/* A rack is a trigger too: it hears what is hung there (and then does not offer itself any more) and what is taken away again.
 * What hangs where is kept with the save (KV_COMMANDER: thing -> rack; the thing is no actor). */
static void rack_tell(OskQuestSys *qs, u32 rack, u32 name, u32 thing) {
    const OskScriptValue a = osk_script_obj(thing, 0);
    if (name == OSK_SCR_NONE || !qs->vm) return;
    if (osk_quest_vm_attach_on_demand(&(OskQuestVmUser){qs}, qs->vm, rack, 0)) osk_script_send_event(qs->vm, osk_script_obj(rack, 0), name, &a, 1);
    else osk_script_send_event_handled(qs->vm, osk_script_obj(rack, 0), name, &a, 1);
}
u32 kes_hung(const OskQuestSys *qs, u32 rack) { /* for GetTriggerObjectCount */
    u32 n = 0;
    if (rack && is_rack(osk_q_ref_base(qs, rack)))
        for (u32 i = 0; i < qs->kv_cap; i++) n += qs->kv[i].kind == KV_COMMANDER && qs->kv[i].val == rack;
    return n;
}
void kes_racks(OskQuestSys *qs, int (*gone)(u32 ref)) { /* twice a second */
    for (u32 i = 0; i < qs->kv_cap; i++) {
        if (qs->kv[i].kind != KV_COMMANDER) continue;
        const u32 thing = qs->kv[i].a, rack = qs->kv[i].val;
        if (!is_rack(osk_q_ref_base(qs, rack)) || !gone(thing)) continue;
        osk_q_kv_remove(qs, KV_COMMANDER, thing, 0);
        rack_tell(qs, rack, qs->n_ontriggerleave, thing);
        return; /* (the table has moved: the others next time) */
    }
}
static int kes_to_pivot(OskQuestSys *qs, u32 ref, u32 rack, const char *node) {
    const u32 base = osk_q_ref_base(qs, rack);
    f32 p[3], rot[3];
    u32 w = 0, cl = 0;
    for (u32 i = 0; node && i < OSK_ARRAY_COUNT(kRack); i++) {
        if (kRack[i].base != base) continue;
        for (u32 k = 0; k < OSK_ARRAY_COUNT(kRackPivot); k++) {
            const size_t n = strlen(kRackPivot[k].kind);
            if (kRackPivot[k].rack != kRack[i].rack || strncasecmp(node, kRackPivot[k].kind, n) || (node[n] && strcasecmp(node + n, "Pivot01"))) continue;
            if (!osk_q_ref_loc(qs, rack, p, rot, &w, &cl)) return 0;
            /* the rack's own turn (world.c wm_matrix), the node's, and the two together as angles again */
            const f32 cx = cosf(rot[0]), sx = sinf(rot[0]), cy = cosf(rot[1]), sy = sinf(rot[1]), cz = cosf(rot[2]), sz = sinf(rot[2]);
            const f32 a[9] = {cy * cz, cy * sz, -sy, sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy, cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy};
            const f32 *b = kRackPivot[k].r, *t = kRackPivot[k].at, scale = osk_quest_ref_scale(qs, rack);
            f32 m[9];
            for (int y = 0; y < 3; y++) {
                for (int x = 0; x < 3; x++) m[y * 3 + x] = a[y * 3] * b[x] + a[y * 3 + 1] * b[3 + x] + a[y * 3 + 2] * b[6 + x];
                p[y] += (a[y * 3] * t[0] + a[y * 3 + 1] * t[1] + a[y * 3 + 2] * t[2]) * (scale > 0.f ? scale : 1.f);
            }
            const f32 s = m[2] > 1.f ? 1.f : m[2] < -1.f ? -1.f : m[2];
            rot[1] = -asinf(s);
            if (fabsf(s) < 0.9999f) rot[0] = atan2f(m[5], m[8]), rot[2] = atan2f(m[1], m[0]);
            else rot[0] = 0.f, rot[2] = atan2f(-m[3], m[4]);
            place(qs, ref, p, rot, w, cl);
            if (is_rack(base)) {
                u32 *h = osk_q_kv(qs, KV_COMMANDER, ref, 0, 1);
                if (h && *h != rack) *h = rack, rack_tell(qs, rack, qs->n_ontriggerenter, ref);
            }
            if (getenv("OSK_QUEST_TRACE"))
                OSK_LOGI("TRACE %08X hangs on %08X %s (%.1f %.1f %.1f) turned %.3f %.3f %.3f", (unsigned)ref, (unsigned)rack, node, (double)p[0], (double)p[1], (double)p[2],
                         (double)rot[0], (double)rot[1], (double)rot[2]);
            return 1;
        }
    }
    return 0;
}
/* Saves from before there were hooks: OpenSK-Vita put the thing at the rack's foot, turned as the rack is (MoveToNode was MoveTo),
 * and the rack's script hangs things up only once. Whatever lies exactly there is hung up now. */
static struct { u32 ref[64]; u32 n; } s_hooks; /* looked at already */
void kes_racks_fresh(void) { s_hooks.n = 0; }
void kes_racks_mend(OskQuestSys *qs, u32 (*rack_at)(const f32 pos[3], int (*is)(u32 base))) {
    static const struct { u32 kw; const char *node; } kKind[] = {
        {0x0001E711u, "SwordPivot01"}, {0x0001E712u, "WarAxePivot01"}, {0x0001E714u, "MacePivot01"}, {0x0006D931u, "GreatSwordPivot01"}, {0x0006D932u, "BattleAxePivot01"},
        {0x0006D930u, "WarhammerPivot01"}, {0x0001E715u, "BowPivot01"}, {0x0001E716u, "StaffPivot01"}, {0x0001E713u, "DaggerPivot01"}, {0x000965B2u, "ShieldPivot01"}};
    for (u32 i = 0; i < qs->ref_cap; i++) {
        const RefState *r = &qs->refs[i];
        const u32 ref = r->form;
        if (!ref || !(r->flags & RS_MOVED) || r->flags & RS_DELETED || ref == OSK_PLAYER_REF || !osk_q_ref_loaded(qs, ref)) continue;
        u32 k = 0;
        while (k < s_hooks.n && s_hooks.ref[k] != ref) k++;
        if (k < s_hooks.n) continue;
        if (s_hooks.n < OSK_ARRAY_COUNT(s_hooks.ref)) s_hooks.ref[s_hooks.n++] = ref;
        else s_hooks.ref[ref % OSK_ARRAY_COUNT(s_hooks.ref)] = ref;
        if (osk_q_kv(qs, KV_COMMANDER, ref, 0, 0)) continue;
        const u32 base = osk_q_ref_base(qs, ref);
        const char *node = NULL;
        for (k = 0; k < OSK_ARRAY_COUNT(kKind) && !node; k++) if (osk_q_item_has_keyword(qs, base, kKind[k].kw) == 1) node = kKind[k].node;
        const u32 rack = node ? rack_at(r->pos, is_rack) : 0;
        if (rack && kes_to_pivot(qs, ref, rack, node)) return; /* (the table may have moved: the others next time) */
    }
}
/* A spell meant for another struck it: only friends, allies and its own side are let off. */
int kes_takes_ill(OskQuestSys *qs, u32 struck, u32 by) {
    return qs && !osk_q_same_side(qs, struck, by) && osk_q_actor_relation(qs, struck, by) < 2 && relation_rank(qs, struck, by) < 1 && !osk_quest_ignores_combat(qs, struck) &&
           !osk_quest_brawls(qs, struck) && !osk_quest_brawls(qs, by);
}

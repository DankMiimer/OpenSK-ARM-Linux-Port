/* The end of app/people.c: whose clothes, by which rule (kes_wear.h).
 *   their outfit    the one a script gave (Actor.SetOutfit), else their record's; without what was taken from them, or what a
 *                   script took off
 *   followers       of what they were given the better armour in each place, and the best weapon, shield and arrows of all they have
 *   mannequins      whatever is on them
 *   the dead        keep on what they had on, less what is taken */
#include "kes_wear.h"
#include "asset/pak.h"
#include "inventory/inv_internal.h"

#define KES_MANNEQUIN_RACE 0x0010760Au
#define KES_SHIELD 0x200u
static struct { u32 ref, was; } s_mates[32]; /* who died a follower: the dead are nobody's */
static int kes_mate(OskQuestSys *qs, u32 ref) {
    const u32 k = (ref ^ ref >> 8) % OSK_ARRAY_COUNT(s_mates);
    if (osk_quest_is_teammate(qs, ref)) { s_mates[k].ref = ref; return 1; }
    if (s_mates[k].ref != ref) return 0;
    if (osk_quest_ref_dead(qs, ref)) return 1;
    s_mates[k].ref = 0;
    return 0;
}
static int in_list(const u32 *l, u32 n, u32 f) {
    for (u32 i = 0; i < n; i++) if (l[i] == f) return 1;
    return 0;
}
/* Pieces whose meshes are all there: better in the old ones than without a body. */
static int kes_drawn(const OskDressWho *w, u32 form) {
    u32 row[8][4], covers = 0;
    const u32 n = osk_items_worn_by(form, w->race, w->female, row, 8, &covers), m = n || !w->armor_race ? n : osk_items_worn_by(form, w->armor_race, w->female, row, 8, &covers);
    for (u32 i = 0; i < m; i++) if (!osk_assets_find((u64)row[i][0] | (u64)row[i][1] << 32, NULL)) return 0;
    return m > 0;
}
u32 kes_wear_mark(u32 ref) {
    OskQuestSys *qs = osk_quest_app_sys();
    if (!qs) return 0;
    const u32 things = kes_things_mark(ref), outfit = osk_quest_actor_outfit(qs, ref, 0);
    return !things && !outfit ? 0 : (things * 31u + outfit * 2654435761u + (kes_mate(qs, ref) ? 7u : 0u)) | 1u;
}
static u32 record_level(const OskQuestPerson *p) { return p->level > 0 ? (u32)p->level : 1u; }
void kes_outfit_into(u32 ref, OskInventory *inv, u32 old, u32 now) {
    OskQuestPerson p;
    OskQuestSys *qs = osk_quest_app_sys();
    u32 form[96], n = 0, at = 0;
    if (!qs || old == now || !osk_quest_person(qs, ref, 0, 0, &p)) return;
    if (old) n = kes_outfit_roll(old, ref, record_level(&p), form, 96);
    else n = inv_roll_person(p.inventory, ref, record_level(&p), form, 96, &at);
    for (u32 i = at; i < n; i++) osk_inv_remove(inv, form[i], 1);
    n = kes_outfit_roll(now, ref, record_level(&p), form, 96);
    for (u32 i = 0; i < n; i++) if (osk_item_shown(form[i])) osk_inv_add(inv, form[i], 1, 0);
}
void kes_outfit_set(u32 ref, u32 old, u32 now) {
    OskQuestSys *qs = osk_quest_app_sys();
    const u32 base = kes_things_mark(ref) ? osk_quest_ref_base(qs, ref) : 0;
    OskInventory *inv = base && ref != 0x14u ? osk_loot_open(ref, base, OSK_CONT_KIND_CORPSE) : NULL;
    if (!inv) return;
    kes_outfit_into(ref, inv, old, now);
    osk_loot_touch(ref);
}
int kes_wear_any(u32 ref) {
    OskQuestSys *qs = osk_quest_app_sys();
    u32 one;
    return qs && (kes_things_mark(ref) || osk_quest_actor_outfit(qs, ref, 0) || kes_script_wear(qs, ref, 1, &one, 1) || kes_script_wear(qs, ref, 0, &one, 1));
}
u32 kes_wear_over(u32 ref, const OskDressWho *w, OskDress *d) {
    OskQuestSys *qs = osk_quest_app_sys();
    static KesThing ch[96];
    static u32 form[96], piece[96 + 96], arms[96 + 96];
    static u8 given[96 + 96];
    static f32 rating[96 + 96];
    u32 on[16], off[16], n = 0, np = 0, na = 0, at = 0, what = 0;
    if (!qs || !ref || ref == 0x14u) return 0;
    const u32 outfit = osk_quest_actor_outfit(qs, ref, 0), nch = kes_things_changed(ref, ch, OSK_ARRAY_COUNT(ch));
    const u32 non = kes_script_wear(qs, ref, 1, on, 16), noff = kes_script_wear(qs, ref, 0, off, 16);
    if (!outfit && !nch && !non && !noff) return 0;
    const int doll = w->race == KES_MANNEQUIN_RACE, mate = doll || kes_mate(qs, ref), dead = osk_quest_ref_dead(qs, ref);
    OskItemInfo it;
    n = inv_roll_person(w->inventory, ref, w->level, form, 96, &at);
    if (outfit) n = at + kes_outfit_roll(outfit, ref, w->level, form + at, 96 - at), what |= KES_WEAR_CLOTHES;
    /* what goes on, scripts' first */
    u32 forced = 0, shield = 0;
    f32 shield_ar = -1.f;
    for (u32 i = 0; i < non; i++)
        if (osk_items_get(on[i], &it) && it.kind == OSK_ITEM_ARMOR && !(it.biped & KES_SHIELD) && kes_drawn(w, on[i])) piece[np] = on[i], given[np] = 0, rating[np++] = 0.f;
    const u32 first = np;
    for (u32 i = 0; i < n; i++) {
        int gone = in_list(off, noff, form[i]);
        for (u32 k = 0; k < nch && !gone; k++) gone = ch[k].form == form[i] && ch[k].now <= 0 && !(outfit && i >= at && !dead);
        if (!osk_items_get(form[i], &it)) continue;
        const int worn = i >= at && it.kind == OSK_ITEM_ARMOR;
        if (gone) {
            what |= worn ? KES_WEAR_CLOTHES : 0u;
            what |= it.kind != OSK_ITEM_ARMOR || it.biped & KES_SHIELD ? KES_WEAR_ARMS : 0u;
            continue;
        }
        if (worn && outfit && !kes_drawn(w, form[i])) continue;
        if (worn) {
            piece[np] = form[i], given[np] = 0, rating[np++] = it.armor_rating;
            if (it.biped & KES_SHIELD) shield = form[i], shield_ar = it.armor_rating;
            const u32 slots = it.biped;
            for (u32 k = 0; k < first; k++) if (osk_items_get(piece[k], &it) && it.biped & slots) forced = 1;
        } else {
            arms[na++] = form[i];
            if (it.kind == OSK_ITEM_ARMOR && it.biped & KES_SHIELD && it.armor_rating > shield_ar) shield_ar = it.armor_rating;
        }
        if (i >= at && it.kind != OSK_ITEM_ARMOR && outfit) what |= KES_WEAR_ARMS;
    }
    if (forced) what |= KES_WEAR_CLOTHES;
    for (u32 k = 0; mate && k < nch && np < OSK_ARRAY_COUNT(piece) && na < OSK_ARRAY_COUNT(arms); k++) { /* what it was given */
        if (ch[k].now <= ch[k].was || !osk_items_get(ch[k].form, &it) || !it.playable) continue;
        if (it.kind == OSK_ITEM_ARMOR && !(it.biped & KES_SHIELD && !(it.biped & 4u))) {
            if (!in_list(piece, np, ch[k].form) && !in_list(off, noff, ch[k].form) && kes_drawn(w, ch[k].form))
                piece[np] = ch[k].form, given[np] = 1, rating[np++] = it.armor_rating, what |= KES_WEAR_CLOTHES;
        } else if (!doll) {
            if (it.kind == OSK_ITEM_ARMOR && it.armor_rating > shield_ar && shield) { /* a better shield than the outfit's */
                for (u32 i = first; i < np; i++) if (piece[i] == shield) piece[i] = 0;
                shield = 0, what |= KES_WEAR_CLOTHES;
            }
            arms[na++] = ch[k].form, what |= KES_WEAR_ARMS;
        }
    }
    if (!what) return 0;
    for (u32 i = first + 1; mate && i < np; i++) /* the better first; as good: the outfit's */
        for (u32 k = i; k > first && (rating[k] > rating[k - 1] || (rating[k] == rating[k - 1] && given[k] < given[k - 1])); k--) {
            const u32 f = piece[k]; const u8 g = given[k]; const f32 r = rating[k];
            piece[k] = piece[k - 1], given[k] = given[k - 1], rating[k] = rating[k - 1];
            piece[k - 1] = f, given[k - 1] = g, rating[k - 1] = r;
        }
    if (!(what & KES_WEAR_CLOTHES)) {
        static OskDress t;
        t = *d;
        kes_dress(w, piece, 0, arms, na, 1, &t);
        t.covered = d->covered;
        memcpy(d->held, t.held, sizeof d->held), d->held_n = t.held_n;
        d->weapon = t.weapon, d->shield = t.shield, d->ammo = t.ammo, d->staff = t.staff;
    } else kes_dress(w, piece, np, arms, na, (what & KES_WEAR_ARMS) != 0, d);
    return what;
}
u32 kes_wear_ask(u32 ref, u32 npc, const u32 skin[4], OskActorPerson *out) {
    OskQuestPerson p;
    static OskDress d;
    OskQuestSys *qs = osk_quest_app_sys();
    OskRecNpcLook b;
    if (!P.on || !qs || osk_quest_ref_race_set(qs, ref) || !osk_quest_person(qs, ref, npc, 0, &p)) return 0;
    memset(&b, 0, sizeof b);
    b.race = skin[0], b.pad0 = skin[1], b.flags = skin[2] ? OSK_LOOK_F_FEMALE : 0;
    memcpy(&b.weight, &skin[3], 4);
    const u32 what = dress(ref, &p, &b, -1, &d);
    out->covered = d.covered;
    memcpy(out->worn, d.worn, sizeof d.worn), out->worn_n = d.worn_n;
    memcpy(out->held, d.held, sizeof d.held), out->held_n = d.held_n;
    return what | 0x80000000u; /* (known) */
}

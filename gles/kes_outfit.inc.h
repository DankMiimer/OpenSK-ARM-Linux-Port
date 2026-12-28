/* The end of app/people.c: what scripts dress people in. OpenSK-Vita puts on what was given to somebody, and off what was taken from
 * them; an outfit a script gives (Delphine's armour, a prisoner's rags) was only noted, what a script takes off stayed on, and a
 * mannequin stood there bare (its race counts as a follower in dress()). */
#include "inventory/inv_internal.h"
u32 kes_outfit_roll(u32 outfit, u32 ref, u32 level, u32 *form, u32 cap); /* the end of inventory/loot.c */
int kes_looked_at(u32 ref);
u32 kes_script_wear(const OskQuestSys *qs, u32 ref, int on, u32 *item, u32 cap); /* kes_rules.inc.h */
void kes_dress_later(u32 ref); /* kes_rules_app.inc.h */

static int kes_redressed(u32 ref) {
    OskQuestSys *qs = osk_quest_app_sys();
    u32 one;
    return qs && ref != 0x14u && (osk_quest_actor_outfit(qs, ref, 0) || kes_script_wear(qs, ref, 0, &one, 1));
}
int kes_undressed(u32 ref) { return osk_actors_dressed(ref) || kes_redressed(ref); }

/* form: what the lists give somebody, their outfit from `at` on. The script's outfit takes its place. */
u32 kes_outfit_over(u32 ref, u32 level, u32 *form, u32 n, u32 at, u32 cap) {
    OskQuestSys *qs = osk_quest_app_sys();
    u32 off[16];
    if (!qs || !ref || ref == 0x14u) return n;
    const u32 outfit = osk_quest_actor_outfit(qs, ref, 0), k = kes_script_wear(qs, ref, 0, off, 16);
    if (outfit) n = at + kes_outfit_roll(outfit, ref, level, form + at, cap - at);
    for (u32 i = 0; i < n; i++)
        for (u32 j = 0; j < k; j++) if (form[i] == off[j]) form[i] = 0;
    return n;
}
/* It is among their things too, instead of the one they had: as they are first looked at, and when it changes (old: the script's
 * before, 0 their record's). */
void kes_outfit_into(u32 ref, OskInventory *inv, u32 old, u32 now) {
    OskQuestPerson p;
    OskQuestSys *qs = osk_quest_app_sys();
    u32 form[96], n = 0, at = 0;
    if (!qs || old == now || !osk_quest_person(qs, ref, 0, 0, &p)) return;
    const u32 level = p.level > 0 ? (u32)p.level : 1u;
    if (old) n = kes_outfit_roll(old, ref, level, form, 96);
    else n = inv_roll_person(p.inventory, ref, level, form, 96, &at);
    for (u32 i = at; i < n; i++) osk_inv_remove(inv, form[i], 1);
    n = kes_outfit_roll(now, ref, level, form, 96);
    for (u32 i = 0; i < n; i++) if (osk_item_shown(form[i])) osk_inv_add(inv, form[i], 1, 0);
}
void kes_outfit_set(u32 ref, u32 old, u32 now) {
    OskQuestSys *qs = osk_quest_app_sys();
    if (!qs || ref == 0x14u || old == now) return;
    const u32 base = kes_looked_at(ref) ? osk_quest_ref_base(qs, ref) : 0;
    OskInventory *inv = base ? osk_loot_open(ref, base, OSK_CONT_KIND_CORPSE) : NULL;
    if (inv) kes_outfit_into(ref, inv, old, now), osk_loot_touch(ref);
    kes_dress_later(ref);
}

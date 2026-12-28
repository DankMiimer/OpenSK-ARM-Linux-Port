/* The end of inventory/loot.c: what of somebody's things is not as they came (kes_wear.h). */
#include "kes_wear.h"

u32 kes_things_mark(u32 ref) {
    const ContSlot *s = ref ? find(ref) : NULL;
    if (!s || s->kind != OSK_CONT_KIND_CORPSE) return 0;
    u32 h = 2166136261u;
    for (u32 i = 0; i < s->inv.n; i++) {
        const OskInvStack *t = &s->inv.s[i];
        if (t->kind == OSK_ITEM_WEAPON || t->kind == OSK_ITEM_ARMOR || t->kind == OSK_ITEM_AMMO)
            h += (t->form * 2654435761u ^ (t->kind == OSK_ITEM_AMMO ? 1u : (u32)t->count)) * 16777619u; /* (in any order; arrows get fewer all the time) */
    }
    return h ? h : 1u;
}
static void thing(KesThing *o, u32 *n, u32 cap, const OskInvStack *t, int now) {
    if (t->kind != OSK_ITEM_WEAPON && t->kind != OSK_ITEM_ARMOR && t->kind != OSK_ITEM_AMMO) return;
    const u32 form = osk_item_base(t->form);
    u32 i = 0;
    while (i < *n && o[i].form != form) i++;
    if (i == *n) {
        if (i >= cap) return;
        o[(*n)++] = (KesThing){form, 0, 0};
    }
    if (now) o[i].now += t->count;
    else o[i].was += t->count;
}
u32 kes_things_changed(u32 ref, KesThing *out, u32 cap) {
    static OskInvStack st[256];
    OskInventory first;
    OskLootPerson who;
    const ContSlot *s = ref ? find(ref) : NULL;
    u32 n = 0, kept = 0, seed = osk_loot_seed(ref);
    if (!s || s->kind != OSK_CONT_KIND_CORPSE) return 0;
    for (u32 i = 0; i < s->inv.n; i++) thing(out, &n, cap, &s->inv.s[i], 1);
    /* the same rolls again as when they were first looked at (osk_loot_open_zone), but for what they hold by now */
    const u32 base = s->base, level = s->level;
    osk_inv_init(&first, st, OSK_ARRAY_COUNT(st));
    memset(&who, 0, sizeof who);
    if (s_person_fn && s_person_fn(ref, base, &who) && who.inventory) {
        who.level = level, who.weapon = who.shield = 0;
        resolve_person(&who, seed, &first);
    } else osk_loot_resolve_npc(base, seed, level, &first);
    if (s_extra) s_extra(ref, &first, &seed);
    for (u32 i = 0; i < first.n; i++) thing(out, &n, cap, &first.s[i], 0);
    osk_inv_clear(&first);
    for (u32 i = 0; i < n; i++)
        if ((out[i].now > out[i].was && out[i].now > 0) || (out[i].was > 0 && out[i].now <= 0)) out[kept++] = out[i];
    return kept;
}
int kes_things_gone(u32 ref, u32 form) {
    const ContSlot *s = ref ? find(ref) : NULL;
    if (!s || s->kind != OSK_CONT_KIND_CORPSE || !osk_item_shown(form)) return 0; /* (what is not for the player is never in it) */
    for (u32 i = 0; i < s->inv.n; i++) if (osk_item_base(s->inv.s[i].form) == osk_item_base(form) && s->inv.s[i].count > 0) return 0;
    return 1;
}
u32 kes_outfit_roll(u32 outfit, u32 ref, u32 level, u32 *form, u32 cap) {
    const OskRecLookup *t = inv_tab(INV_TAB_OTFT);
    OskRecOtft o;
    u32 item[32], seed = osk_loot_seed(ref);
    if (!t || !osk_rec_lookup_row(t, outfit, &o, sizeof o)) return 0;
    const u32 n = osk_rec_lookup_list(t, o.items, 1, item, 32);
    s_rolled.form = form, s_rolled.cap = cap, s_rolled.n = s_rolled.from = 0;
    for (u32 i = 0; i < n; i++) osk_loot_add_entry(item[i], 1, &seed, level ? level : 1u, NULL);
    s_rolled.form = NULL;
    return s_rolled.n;
}

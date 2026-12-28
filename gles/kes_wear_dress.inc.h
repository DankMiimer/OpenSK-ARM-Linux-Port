/* The end of inventory/dress.c: clothes and arms from a list (kes_wear.h). */
#include "kes_wear.h"

void kes_dress(const OskDressWho *w, const u32 *piece, u32 pieces, const u32 *things, u32 nthings, int arms, OskDress *o) {
    u8 prio[OSK_DRESS_WORN];
    u32 taken = 0;
    memset(prio, 0, sizeof prio);
    memset(o->worn, 0, sizeof o->worn);
    o->worn_n = o->covered = 0;
    for (u32 i = 0; i < pieces; i++) {
        OskRecArmo p;
        if (!osk_rec_lookup_row(inv_tab(INV_TAB_ARMO), piece[i], &p, sizeof p) || p.biped_flags & taken) continue;
        taken |= p.biped_flags;
        put_on(w, &p, o, prio);
    }
    if (!arms) return;
    memset(o->held, 0, sizeof o->held);
    o->held_n = o->weapon = o->shield = o->ammo = o->staff = 0;
    arm(w, things, nthings, o);
}

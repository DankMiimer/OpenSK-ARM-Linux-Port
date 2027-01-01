/* The end of quest/quest_more.c: what scripts ask for and OpenSK-Vita noted, but nobody saw.
 *   stray spells    who takes one ill */
#include <osk/records_ui.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* What SetScale made of somebody, 0 = nothing. */
f32 kes_script_scale(const OskQuestSys *qs, u32 ref) {
    const u32 s = qs && ref ? osk_q_x(qs, ref, OSK_QX_SCALE) : 0;
    return s ? bits_f(s) : 0.f;
}

/* A spell meant for another struck it: only friends, allies and its own side are let off. */
int kes_takes_ill(OskQuestSys *qs, u32 struck, u32 by) {
    return qs && !osk_q_same_side(qs, struck, by) && osk_q_actor_relation(qs, struck, by) < 2 && relation_rank(qs, struck, by) < 1 && !osk_quest_ignores_combat(qs, struck) &&
           !osk_quest_brawls(qs, struck) && !osk_quest_brawls(qs, by);
}

/* The end of quest/quest_ai.c. */
/* How good a friend of the player's an owner is, or the best of a household (kes_say.inc.h): 0 none .. 4. */
int kes_owner_rank(OskQuestSys *qs, u32 owner) {
    static struct { u32 owner; u8 n; u32 base[HOURS_WHO], ref[HOURS_WHO]; } known[24]; /* (who they are takes a look through all people) */
    static u32 next;
    u32 k = 0;
    if (!qs || !owner) return 0;
    while (k < OSK_ARRAY_COUNT(known) && known[k].owner != owner) k++;
    if (k == OSK_ARRAY_COUNT(known)) {
        k = next++ % OSK_ARRAY_COUNT(known);
        memset(&known[k], 0, sizeof known[k]);
        known[k].owner = owner;
        hours_people(qs, owner, known[k].base, known[k].ref, &known[k].n);
    }
    int best = 0;
    if (known[k].n == HOURS_WHO) return 0; /* no household: a town, a guild */
    for (u32 i = 0; i < known[k].n; i++) {
        const u32 who = known[k].ref[i] ? known[k].ref[i] : known[k].base[i];
        const int rank = known[k].ref[i] && osk_q_ref_dead(qs, who) ? 0 : osk_quest_player_rank(qs, who);
        if (rank > best) best = rank;
    }
    return best;
}

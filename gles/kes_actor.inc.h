/* The end of actor/actor.c. */
/* ObjectReference.SetScale on somebody: in place of what they were placed with. */
void kes_actor_scale(u32 ref, f32 scale) {
    Actor *a = ref ? find_actor(ref) : NULL;
    if (!a || scale < 0.05f || scale > 10.f) return;
    const OskRecActorRef *r = achr_row(ref);
    const OskRecNpcLook *L = r ? look_row(r->npc) : NULL;
    scale *= L && L->height > 0.f ? L->height : 1.f;
    if (fabsf(a->scale - scale) < 1e-3f) return;
    a->scale = scale;
    a->radius = 100.f * scale;
}

/* Sends somebody who has nothing better to do somewhere (kes_say.inc.h): out of the player's way, or after him. His package
 * waits (kes_busy); one who follows the player goes back to that when he is let go (followers_step). */
static u32 s_kes_sent[8];
static u32 *kes_sent(u32 ref) {
    for (u32 i = 0; i < OSK_ARRAY_COUNT(s_kes_sent); i++) if (s_kes_sent[i] == ref) return &s_kes_sent[i];
    return NULL;
}
int kes_send(u32 ref, const f32 to[3], int speed, f32 radius, int still) {
    Actor *a = ref ? find_actor(ref) : NULL;
    if (!a || a->combat_dead || a->km_on || a->combat_reach > 0.f || a->q_dir > 1) return 0;
    u32 *at = kes_sent(ref);
    if (!at) at = kes_sent(0);
    if (!at) return 0;
    OskActorDirective d;
    memset(&d, 0, sizeof d);
    d.kind = 1, d.speed = (u8)speed, d.radius = radius, d.still = still != 0, d.exact = radius < 32.f;
    memcpy(d.goal, to, sizeof d.goal);
    *at = ref, a->fol_owned = 0;
    osk_actors_set_directive(ref, &d);
    return 1;
}
void kes_unsend(u32 ref) {
    u32 *at = ref ? kes_sent(ref) : NULL;
    if (!at) return;
    *at = 0;
    osk_actors_set_directive(ref, NULL);
}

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

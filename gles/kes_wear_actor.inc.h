/* The end of actor/actor.c: off with the old meshes, on with the new (kes_wear.h). Actor.kes_wear: the number of what they wear now
 * (kes_wear_mark), 0 = not looked at since they came or since a script dressed them. */
#include "kes_wear.h"

#define WEAR_EVERY 16u /* frames between two looks at somebody */
#define WEAR_WAIT 6.f  /* seconds the new meshes have to come; then they are put on as they are */
static struct WearNew {
    u32 ref, n, head, covered;
    f32 t;
    u32 row[MAX_MESHES][4];
    OskResMesh res[MAX_MESHES];
    s16 skin[MAX_MESHES];
} s_wear[4]; /* new clothes on their way */
static u32 s_wear_told[16], s_wear_in, s_wear_out;

u32 kes_wear_next(void) { return s_wear_out != s_wear_in ? s_wear_told[s_wear_out++ % 16u] : 0; }
static void wear_tell(u32 ref) { if (s_wear_in - s_wear_out < 16u) s_wear_told[s_wear_in++ % 16u] = ref; }

/* The skin of whom the converter gave no bare body (they are always dressed the same): somebody's of their race and sex, the nearest in weight. */
static const OskRecNpcLook *wear_bare(const OskRecNpcLook *L) {
    const OskRecTableHeader *h = (const OskRecTableHeader *)G.body;
    static struct { const void *of; u32 race; u8 female; u8 weight; const OskRecNpcLook *b; } seen[8];
    static u32 at;
    const u8 female = (L->flags & OSK_LOOK_F_FEMALE) != 0, weight = (u8)(L->weight < 0.f ? 0.f : L->weight > 100.f ? 100.f : L->weight);
    const OskRecNpcLook *best = NULL;
    f32 off = 1e9f;
    for (u32 i = 0; i < 8u; i++) if (seen[i].of == G.body && seen[i].race == L->race && seen[i].female == female && seen[i].weight == weight) return seen[i].b;
    for (u32 i = 0; h && i < h->count; i++) {
        const OskRecNpcLook *b = (const OskRecNpcLook *)((const u8 *)h + h->rows_offset + (size_t)i * h->row_size);
        if (b->race != L->race || ((b->flags & OSK_LOOK_F_FEMALE) != 0) != female || !osk_look_head_first(b->flags, b->meshes.count)) continue;
        const f32 d = fabsf(b->weight - L->weight);
        if (d < off) off = d, best = b;
    }
    seen[at % 8u].of = G.body, seen[at % 8u].race = L->race, seen[at % 8u].female = female, seen[at % 8u].weight = weight, seen[at++ % 8u].b = best;
    return best;
}
static void wear_drop(struct WearNew *w) {
    for (u32 m = 0; m < w->n; m++) {
        if (w->res[m]) osk_res_release(w->res[m]);
        if (w->skin[m] >= 0 && G.skins[w->skin[m]].refs) G.skins[w->skin[m]].refs--;
    }
    memset(w, 0, sizeof *w);
}
/* The skin p leaves bare and what it wears, from a row of `table` ('BODY', or 'NPCA' of one who came with nothing on). */
static u32 wear_rows(const void *table, const OskRecNpcLook *B, const OskActorPerson *p, u32 (*out)[4], u32 cap) {
    const u32 *bl = osk_rec_list(table, B->meshes, 4), head = osk_look_head_first(B->flags, B->meshes.count);
    u32 n = 0;
    for (u32 i = 0; i < head && n < cap; i++) { /* (as person_meshes) */
        const u32 s = bl[i * 4 + 2];
        if (s & 4u ? p->covered & 4u : s & p->covered & 0x8Du) continue;
        memcpy(out[n++], bl + i * 4, 16);
    }
    for (u32 i = 0; i < p->worn_n && n < cap; i++) memcpy(out[n++], p->worn[i], 16);
    return n;
}
/* Whose skin for one of that look, and in which table: their own if the converter has it bare. */
static const OskRecNpcLook *wear_skin(const OskRecNpcLook *L, const void **table) {
    const OskRecNpcLook *b = L->traits_npc ? osk_actors_body(L->traits_npc) : NULL;
    *table = G.body;
    if (b) return b;
    if (!L->covered) return *table = G.npca, L;
    return wear_bare(L);
}
/* Off with the old, on with what has come. */
static void wear_put(Actor *a, struct WearNew *w) {
    u64 gore[2] = {0, 0};
    struct Sever *sv = a->sever ? &G.sever[a->sever - 1] : NULL;
    if (sv && sv->neck_m) gore[0] = G.skins[a->skin[sv->neck_m - 1]].key; /* a severed head's */
    if (sv && sv->gore_m) gore[1] = G.skins[a->skin[sv->gore_m - 1]].key;
    for (u32 m = 0; m < a->mesh_count; m++) {
        if (a->res[m]) osk_res_release(a->res[m]);
        if (a->skin[m] >= 0 && G.skins[a->skin[m]].refs) G.skins[a->skin[m]].refs--;
    }
    a->mesh_count = 0, a->mesh_off = a->mesh_bare = 0, a->body_first = 0;
    memset(a->pal, 0, sizeof a->pal);
    a->covered = w->covered, a->shod = (w->covered & 0x80u) != 0;
    a->head_first = MAX_MESHES, a->head_end = 0;
    for (u32 m = 0; m < w->n; m++) {
        if (m == w->head) a->head_first = (u8)m;
        a->res[m] = w->res[m], a->skin[m] = w->skin[m];
        a->mesh_slots[m] = w->row[m][2], a->mesh_arma[m] = w->row[m][3];
        osk_body_clip_begin(&a->clip[m], (u64)w->row[m][0] | (u64)w->row[m][1] << 32);
        a->mesh_count++;
    }
    w->n = 0;
    wear_drop(w);
    body_state(a);
    if (a->head_first < a->mesh_count) a->head_end = a->mesh_count;
    for (u32 g = 0; sv && g < 2; g++) {
        if (!gore[g]) continue;
        u8 at = 0;
        if (a->mesh_count < MAX_MESHES) mesh_add(a, gore[g], 0, 0), at = a->mesh_count;
        if (g) sv->gore_m = at;
        else sv->neck_m = at;
    }
    a->pal_cache_seq = a->model_seq - 1u;
    if (a->whole_t >= 0.f) a->whole_t = 0.f; /* (not seen yet: the wait begins again) */
    OSK_LOGI("actor: %08x wears something else now: %u meshes, covered %x", (unsigned)a->ref_id, a->mesh_count, (unsigned)a->covered);
}
/* The meshes of p: 0 = the same as on them now, 1 = on their way, -1 = no room (another time). */
static int wear_begin(Actor *a, const OskActorPerson *p) {
    static u32 put[MAX_LOOK][4];
    struct WearNew w;
    const OskRecActorRef *r = achr_row(a->ref_id);
    const OskRecNpcLook *own = a->dressed ? osk_actors_body(G.persons[a - G.actors].traits) : NULL, *L = own ? own : r ? look_row(r->npc) : NULL;
    const void *table = G.body;
    const OskRecNpcLook *B = own ? own : L ? wear_skin(L, &table) : NULL;
    if (!B) return 0;
    const u32 head_at = wear_rows(table, B, p, put, MAX_LOOK);
    u32 k = head_at;
    { /* and their own head */
        const u32 *ml = osk_rec_list(own ? G.body : G.npca, L->meshes, 4);
        for (u32 i = osk_look_head_first(L->flags, L->meshes.count); i < L->meshes.count && k < MAX_LOOK; i++) memcpy(put[k++], ml + i * 4, 16);
    }
    memset(&w, 0, sizeof w);
    w.ref = a->ref_id, w.covered = p->covered, w.head = MAX_MESHES;
    int heads = 0;
    for (u32 i = 0; i < k; i++) {
        if (is_shield(put[i][2])) continue; /* (rearm has it) */
        if (w.n >= MAX_MESHES) break;
        if (i >= head_at && !heads++) w.head = w.n;
        memcpy(w.row[w.n++], put[i], 16);
    }
    const u32 had = a->body_first ? a->body_first : a->head_end > a->head_first ? a->head_end : a->mesh_count;
    int same = had == w.n && a->covered == w.covered;
    for (u32 m = 0; m < w.n && same; m++) same = a->skin[m] >= 0 && G.skins[a->skin[m]].key == ((u64)w.row[m][0] | (u64)w.row[m][1] << 32);
    if (same) return 0;
    u32 slot = 0;
    while (slot < OSK_ARRAY_COUNT(s_wear) && s_wear[slot].ref && s_wear[slot].ref != a->ref_id) slot++;
    if (slot == OSK_ARRAY_COUNT(s_wear)) return -1;
    wear_drop(&s_wear[slot]);
    for (u32 m = 0; m < w.n; m++) {
        const u64 key = (u64)w.row[m][0] | (u64)w.row[m][1] << 32;
        w.res[m] = osk_res_mesh_acquire(key, 1.0f), w.skin[m] = skin_acquire(key, a->set);
    }
    s_wear[slot] = w;
    if (a->whole_t >= 0.f) wear_put(a, &s_wear[slot]);
    return 1;
}
/* What they hold: 0 = the same, 1 = done or on its way, -1 = not now. */
static int wear_arms(Actor *a, const OskActorPerson *p) {
    const AnimSet *S = &G.sets[a->set];
    u32 row[OSK_ACTOR_HELD][4], n = 0, had = 0;
    const u32 *now = osk_actors_held(a->ref_id, a->npc_id, &had);
    memset(row, 0, sizeof row);
    if (a->combat_dead) { /* the dead only lose things */
        for (u32 i = 0; now && i < had && n < OSK_ACTOR_HELD; i++) if (!kes_things_gone(a->ref_id, now[i * 4 + 3])) memcpy(row[n++], now + i * 4, 16);
        if (n == had) return 0;
    } else {
        n = p->held_n < OSK_ACTOR_HELD ? p->held_n : OSK_ACTOR_HELD;
        memcpy(row, p->held, n * sizeof row[0]);
        if (n == had && (!n || !memcmp(row, now, n * sizeof row[0]))) return 0;
    }
    int kind = 0;
    for (u32 i = 0; i < n && !kind; i++) kind = arm_kind_of(row[i][2]);
    if (!a->combat_dead && a->arm_st) return kind && osk_actors_rearm(a->ref_id, (const u32(*)[4])row, n) ? (a->kes_tell = 1) : -1; /* in hand: that away first */
    if (a->arm_next_n || a->km_on || a->disarmed || a->swimming) return -1;
    memcpy(a->arm_next, row, sizeof row);
    a->arm_next_n = (u8)n;
    const u8 fell = a->arm_dropped;
    rearm(a, S);
    a->arm_dropped = fell;
    return 1;
}
void kes_wear_step(f32 dt) {
    static OskActorPerson p; /* (big) */
    if (!G.ok || !G.persons || !G.body || !G.npca) return;
    for (u32 k = 0; k < OSK_ARRAY_COUNT(s_wear); k++) {
        struct WearNew *w = &s_wear[k];
        if (!w->ref) continue;
        Actor *a = find_actor(w->ref);
        if (!a) { wear_drop(w); continue; }
        u32 pending = 0;
        for (u32 m = 0; m < w->n; m++) {
            if (w->res[m]) osk_res_touch(w->res[m], osk_res_priority(a->dist, a->radius, 427.f, 2.f));
            const int failed = !w->res[m] || osk_res_state(w->res[m]) == OSK_RES_FAILED || w->skin[m] < 0 || G.skins[w->skin[m]].state == SKIN_FAILED;
            if (!failed && !(osk_res_mesh_gpu(w->res[m]) && G.skins[w->skin[m]].state == SKIN_READY)) pending++;
        }
        w->t += dt;
        if (!pending || w->t > WEAR_WAIT) wear_put(a, w);
    }
    for (u32 i = 0; i < G.cfg.max_actors; i++) {
        if (!G.actor_refs[i]) continue;
        Actor *a = &G.actors[i];
        const AnimSet *S = &G.sets[a->set];
        if (a->kes_tell && !a->arm_next_n) a->kes_tell = 0, wear_tell(a->ref_id);
        if ((a->kes_wear && (G.frame + i) % WEAR_EVERY) || !(S->set_flags & OSK_ASET_HUMAN) || !S->armed || S->arm_built_in) continue;
        const u32 mark = kes_wear_mark(a->ref_id) | 1u;
        if (mark == a->kes_wear) continue;
        if (!a->kes_changed && !kes_wear_any(a->ref_id)) { a->kes_wear = mark; continue; }
        const OskRecActorRef *r = achr_row(a->ref_id);
        const OskActorPerson *was = a->dressed ? &G.persons[i] : NULL;
        const OskRecNpcLook *b = was ? osk_actors_body(was->traits) : NULL, *L = b ? b : r ? look_row(r->npc) : NULL;
        if (!r || !L) { a->kes_wear = mark; continue; }
        const void *table;
        if (!b) b = wear_skin(L, &table);
        u32 skin[4] = {L->race, b && b->pad0 ? b->pad0 : 0x19u /* DefaultRace */, (L->flags & OSK_LOOK_F_FEMALE) != 0, 0};
        memcpy(&skin[3], &L->weight, 4);
        memset(&p, 0, sizeof p);
        const u32 what = kes_wear_ask(a->ref_id, r->npc, skin, &p);
        if (!what || (!(what & (KES_WEAR_CLOTHES | KES_WEAR_ARMS)) && !a->kes_changed)) { a->kes_wear = mark; continue; } /* as they came */
        p.npc = was ? was->npc : a->npc_id, p.traits = was ? was->traits : osk_actors_traits_npc(a->ref_id);
        const u32 changed = a->kes_changed | (what & (KES_WEAR_CLOTHES | KES_WEAR_ARMS));
        const int arms = changed & KES_WEAR_ARMS ? wear_arms(a, &p) : 0, clothes = changed & KES_WEAR_CLOTHES ? wear_begin(a, &p) : 0;
        if (arms < 0 || clothes < 0) { /* again in a while */
            if (!a->kes_wear) a->kes_wear = 2u;
        } else a->kes_wear = mark;
        if (clothes > 0) { /* (osk_actors_armor_skilled reads them there) */
            u32 held[OSK_ACTOR_HELD][4], n = 0;
            const u32 *h = osk_actors_held(a->ref_id, a->npc_id, &n);
            n = h ? n < OSK_ACTOR_HELD ? n : OSK_ACTOR_HELD : 0;
            memset(held, 0, sizeof held);
            if (n) memcpy(held, h, n * sizeof held[0]);
            G.persons[i] = p;
            memcpy(G.persons[i].held, held, sizeof held), G.persons[i].held_n = n;
            a->dressed = 1;
        }
        a->kes_changed = (u8)changed;
        if (arms > 0 || clothes > 0) wear_tell(a->ref_id);
    }
}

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

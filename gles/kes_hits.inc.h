/* The end of app/app_magic.c: what a spell shows on whoever it strikes (a magic effect's Hit Effect Art): the light about somebody who
 * is healed, calmed, frightened, turned, paralysed or whose soul is trapped, the flames of a cloak. OpenSK-Vita showed it for spells the
 * player casts on themself alone, and for 1.6 s at that.
 *   FX Persist (a flag of the effect): it stays as long as the effect does; without, it is played once, as the glow on the body is */
#include <osk/records_ext.h>

#define KES_HITS 32u
#define KES_HITS_FAR 5000.f
static struct KesHit {
    u32 target, mgef; /* target 0 = the player; mgef 0 = free */
    u64 model;
    u32 node;
    f32 left;
    u8 stays, active;
    KesArt art;
} s_kes_hit[KES_HITS];
static u32 s_kes_hits;

/* The streams, bolts and burning ground of this frame, for what catches fire (kes_spell_passes; what flies is told where it flies). */
static void kes_spells_pass(void) {
    f32 to[3];
    if (!osk_quest_app_sys() || !(M.last_dt > 0.f)) return;
    for (int h = 0; h < OSK_MAGIC_HANDS; h++) {
        const OskMagicCaster *c = &M.m.hand[h];
        if (c->state == OSK_MAGIC_ST_CASTING && c->spell && c->spell->cast_type == OSK_CAST_CONCENTRATION && c->spell->delivery != OSK_DELIVERY_SELF) {
            for (int k = 0; k < 3; k++) to[k] = c->origin[k] + c->dir[k] * c->stream_len;
            kes_spell_passes(c->origin, to, 16.f, 0x14u, c->spell);
        }
        if (c->bolt) {
            for (int k = 0; k < 3; k++) to[k] = c->beam_flash_origin[k] + c->beam_flash_dir[k] * c->beam_flash_len;
            kes_spell_passes(c->beam_flash_origin, to, 8.f, 0x14u, c->bolt);
        }
    }
    for (u32 i = 0; i < OSK_MAGIC_MAX_NPC; i++) {
        const OskMagicNpcCast *c = &M.m.npc[i];
        if (!c->live || c->ward || !c->spell || c->spell->delivery == OSK_DELIVERY_SELF) continue;
        for (int k = 0; k < 3; k++) to[k] = c->origin[k] + c->dir[k] * c->stream_len;
        kes_spell_passes(c->origin, to, 16.f, c->caster, c->spell);
    }
    for (u32 i = 0; i < OSK_MAGIC_MAX_HAZARDS; i++) {
        const OskMagicHazard *z = &M.m.hazard[i];
        if (z->live && z->def) kes_spell_passes(z->pos, z->pos, fminf(z->radius, 64.f), z->caster, &z->def->payload);
    }
}
/* How long the glow of an effect that does not persist is there: until it begins to fade by itself. */
f32 kes_shader_once(u32 efsh) {
    const OskRecEfsh *r = osk_rec_efsh(efsh);
    if (!r) return 1.f;
    const f32 fill = r->d.fill_alpha_fade_in + r->d.fill_full_alpha_time, edge = r->d.edge_alpha_fade_in + r->d.edge_full_alpha_time,
              gives = r->d.birth_ramp_up + r->d.birth_full + r->d.birth_ramp_down;
    return fminf(10.f, fmaxf(0.1f, fmaxf(gives, fmaxf(fill, edge))));
}
static int kes_hit_bone(u32 ref, u32 node, f32 m[12]) {
    if (node) return ref ? osk_actors_node_xform(ref, node, m) : osk_body_node_xform(node, m);
    if (!ref) return osk_body_effects_xform(m);
    if (osk_actors_node_xform(ref, osk_anim_name_hash("MagicEffectsNode"), m)) return 1;
    if (!osk_actors_node_xform(ref, 0, m)) return 0;
    m[11] += 64.f;
    return 1;
}
int kes_hit_shown(u32 target, u64 model) {
    for (u32 i = 0; i < KES_HITS; i++) if (s_kes_hit[i].mgef && s_kes_hit[i].target == target && s_kes_hit[i].model == model) return 1;
    return 0;
}
/* An effect of `s` has worked on `target`. held: a spell that goes on and on, once a frame. */
void kes_spell_shows(u32 target, const OskMagicSpell *s, const OskMagicEffect *e, u32 caster, f32 lasts, int held) {
    if (e->flags & OSK_MGEF_F_NO_HIT_EFFECT || (held && s->delivery == OSK_DELIVERY_SELF)) return; /* (the latter: art_frame, npc_art_frame) */
    struct KesHit *h = NULL;
    for (u32 i = 0; i < KES_HITS; i++) {
        struct KesHit *x = &s_kes_hit[i];
        if (!x->mgef) { if (!h) h = x; continue; }
        if (x->target != target || x->mgef != e->mgef) continue;
        x->left = fmaxf(x->left, held ? 0.4f : x->stays ? lasts : 1.6f);
        return;
    }
    OskRecMgef m;
    OskRecArto a;
    if (!h || !osk_rec_lookup_row(&M.data.mgef, e->mgef, &m, sizeof m) || !m.hit_art || !osk_rec_lookup_row(&M.data.arto, m.hit_art, &a, sizeof a)) return;
    if (!osk_art_has(a.model_key) && !kes_art_pieces(a.model_key)) return;
    if (kes_hit_shown(target, a.model_key)) return; /* (another effect of the same spell) */
    memset(h, 0, sizeof *h);
    h->target = target, h->mgef = e->mgef, h->model = a.model_key;
    h->node = osk_body_clips_node(a.model_key);
    if (h->node == OSK_BODYFX_NODE_NONE) h->node = 0;
    h->stays = (e->flags & OSK_MGEF_F_FX_PERSIST) != 0;
    h->left = held ? 0.4f : h->stays ? fmaxf(lasts, 1.6f) : 1.6f;
    s_kes_hits++;
    OSK_LOGI("magic: %08x shows what %08x does to them (%s, %.1f s)", (unsigned)(target ? target : 0x14u), (unsigned)e->mgef, h->stays ? "as long as it lasts" : "once", (double)h->left);
    (void)caster;
}
static void kes_hits_frame(f32 dt) { /* with the bodies in their places, before the art moves on */
    if (!s_kes_hits) return;
    s_kes_hits = 0;
    for (u32 i = 0; i < KES_HITS; i++) {
        struct KesHit *h = &s_kes_hit[i];
        if (!h->mgef) continue;
        f32 p[3];
        OskActorState as;
        int on = (h->left -= dt) > 0.f;
        if (on && h->stays) { /* over before its time: dispelled, or its bearer has died */
            int up = 0;
            for (u32 k = 0; k < OSK_MAGIC_MAX_ACTIVE && !up; k++) up = M.m.active[k].remaining > 0.f && M.m.active[k].target == h->target && M.m.active[k].mgef == h->mgef;
            if (up) h->active = 1;
            else if (h->active) on = 0;
        }
        if (on && h->target)
            on = osk_actors_get_loaded(h->target, &as) && osk_actors_position(h->target, p, NULL) && hypotf(p[0] - M.pfeet[0], p[1] - M.pfeet[1]) < KES_HITS_FAR;
        if (!on) { kes_art_end(&h->art), memset(h, 0, sizeof *h); continue; }
        s_kes_hits++;
        if (dt > 0.f) kes_art_follow(&h->art, h->model, h->node, 0.f, kes_hit_bone, h->target);
    }
}
void kes_hits_reset(void) { /* another place, another game */
    for (u32 i = 0; i < KES_HITS; i++) if (s_kes_hit[i].mgef) kes_art_end(&s_kes_hit[i].art);
    memset(s_kes_hit, 0, sizeof s_kes_hit), s_kes_hits = 0;
}

/* A master spell's light about its caster, where it has parts for the hands and arms. */
static struct { OskArtId id[KES_ART_PARTS]; const OskMagicSpell *spell[KES_ART_PARTS]; } s_kes_rite;
static int kes_rite(const OskMagicSpell *s, u32 what, int fired) {
    KesArtPart p[KES_ART_PARTS];
    const u32 n = kes_art_parts(s->art_body, p);
    f32 m[12];
    for (u32 i = 0; i < n; i++) if (osk_body_node_xform(p[i].node, m)) art_cast(&s_kes_rite.id[i], &s_kes_rite.spell[i], s, p[i].part, m, 0, what, fired);
    return n != 0;
}
static void kes_rite_over(void) {
    for (u32 i = 0; i < KES_ART_PARTS; i++) art_release(&s_kes_rite.id[i]);
}
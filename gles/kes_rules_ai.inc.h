/* The end of quest/quest_ai.c: the scripts of abilities (kes_rules.inc.h) hear what happens to who has them, as those of a spell do. */
static struct { u32 who, mgef, n; } s_kes_ab[256];
static u32 s_kes_abs;
void kes_ability_list(OskQuestSys *qs) {
    s_kes_abs = 0;
    for (u32 i = 0; i < qs->kv_cap && s_kes_abs < OSK_ARRAY_COUNT(s_kes_ab); i++)
        if (qs->kv[i].kind == KV_ABILITY) s_kes_ab[s_kes_abs].who = qs->kv[i].val, s_kes_ab[s_kes_abs].mgef = qs->kv[i].a, s_kes_ab[s_kes_abs++].n = qs->kv[i].b;
}
int kes_ability(OskQuestSys *qs, u32 who, u32 mgef, int on) {
    if (on >= 0) return ability_effect(qs, who, mgef, on);
    const s32 had = ability_object(qs, mgef, who);
    if (had < 0) return 0;
    fx_object_over(qs, osk_script_obj(mgef, (u16)had));
    osk_q_kv_remove(qs, KV_ABILITY, mgef, (u32)had);
    return 1;
}
static void kes_ability_event(OskQuestSys *qs, u32 ref, u32 name, const OskScriptValue *args, u32 argc) {
    for (u32 i = 0; i < s_kes_abs; i++) {
        if (s_kes_ab[i].who != ref) continue;
        const u32 *k = osk_q_kv(qs, KV_ABILITY, s_kes_ab[i].mgef, s_kes_ab[i].n, 0);
        if (k && *k == ref) osk_script_send_event(qs->vm, osk_script_obj(s_kes_ab[i].mgef, (u16)s_kes_ab[i].n), name, args, argc);
    }
}
/* A spell a script or a package has somebody cast lasts as long as its record says (EFIT), not always OSK_Q_FX_SECONDS: a spriggan
 * called wolves for a minute and was out of its own faction after ten seconds, so they turned on it. 0 = that default. */
static f32 kes_spell_lasts(OskQuestSys *qs, u32 spell, u32 mgef) {
    OskRecSpel s;
    u32 e[4 * 8];
    if (!qs->cb.form_row || !qs->cb.form_list || !qs->cb.form_row(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), spell, &s, sizeof s)) return 0.f;
    const u32 n = qs->cb.form_list(qs->cb.user, OSK_FOURCC('S', 'P', 'E', 'L'), s.effects, 4, e, 8);
    for (u32 i = 0; i < n; i++) if (e[4 * i] == mgef) return (f32)e[4 * i + 3];
    return 0.f;
}

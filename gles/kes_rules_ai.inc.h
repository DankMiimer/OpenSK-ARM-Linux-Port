/* The end of quest/quest_ai.c. */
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

/* Included by the changed copy of actor/actor.c: how heads follow somebody. The engine's were its own estimates (spine, neck and
 * head took 15, 30 and 40 % of the turn, 70 degrees at most, 0.2 s), and only for people: no animal and no dragon looked at anyone.
 * In the original it is a part of each kind's behaviour graph (BSLookAtModifier): which bones, which way each of them faces, how far
 * it may turn, how much of the way it goes in a step (the way there and the way back), and how far to the side is too far.
 * What the graph does not say: how the turn is shared out. [ASSUMED] each bone takes its part of what is left, up to its limit
 * (all of it would twist a deer's forelegs, which hang on its rib cage), and a step is a sixtieth of a second. */
#define KES_LOOKS 6
typedef struct KesLook {
    const char *kind;
    u8 n, on_beyond, moving; /* bones; further to the side than that it still looks, as far as it goes; bones that only turn on the move */
    f32 limit, more;         /* degrees off its front; once it looks, so many more */
    struct { const char *bone; f32 fwd[3], limit, on, off; } b[KES_LOOKS];
} KesLook;
static const KesLook kKesLooks[] = {
    {"/character/", 4, 1, 0, 85.f, 10.f,
     {{"NPC Spine1 [Spn1]", {0.0000f, 0.9942f, -0.1071f}, 5.f, 0.12f, 0.015f},
      {"NPC Spine2 [Spn2]", {0.0000f, 0.9910f, 0.1336f}, 20.f, 0.12f, 0.015f},
      {"NPC Neck [Neck]", {0.0106f, 0.9815f, 0.1911f}, 20.f, 0.12f, 0.015f},
      {"NPC Head [Head]", {-0.0606f, 0.9977f, -0.0303f}, 30.f, 0.12f, 0.015f}}},
    {"cart", 4, 1, 0, 95.f, 15.f,
     {{"NPC Spine1 [Spn1]", {0.0000f, 1.0000f, 0.0000f}, 0.f, 0.12f, 0.015f},
      {"NPC Spine2 [Spn2]", {0.0000f, 1.0000f, 0.0000f}, 0.f, 0.12f, 0.015f},
      {"NPC Neck [Neck]", {0.0106f, 0.9815f, 0.1911f}, 20.f, 0.12f, 0.015f},
      {"NPC Head [Head]", {-0.0606f, 0.9977f, -0.0303f}, 30.f, 0.12f, 0.015f}}},
    {"/draugr/", 4, 1, 0, 65.f, 15.f,
     {{"NPC Spine1 [Spn1]", {0.0000f, 0.9988f, -0.0488f}, 180.f, 0.06f, 0.02f},
      {"NPC Spine2 [Spn2]", {0.0000f, 0.9910f, 0.1336f}, 180.f, 0.06f, 0.02f},
      {"NPC Neck [Neck]", {0.0100f, 0.9583f, 0.2857f}, 180.f, 0.06f, 0.02f},
      {"NPC Head [Head]", {0.0098f, 0.9990f, 0.0446f}, 180.f, 0.06f, 0.02f}}},
    {"/falmer/", 2, 0, 0, 60.f, 0.f,
     {{"NPC Neck", {0.0102f, 0.8516f, 0.5240f}, 180.f, 0.1f, 0.075f},
      {"NPC Head", {0.0084f, 0.9987f, 0.0504f}, 180.f, 0.1f, 0.075f}}},
    {"/giant/", 4, 0, 0, 75.f, 0.f,
     {{"NPC Spine2 [Spn2]", {0.0000f, 0.9910f, 0.1336f}, 90.f, 0.05f, 0.05f},
      {"NPC Neck [Neck]1", {0.0000f, 0.8962f, 0.4437f}, 180.f, 0.05f, 0.05f},
      {"NPC Neck [Neck]2", {0.0000f, 0.8231f, 0.5678f}, 180.f, 0.05f, 0.05f},
      {"NPC Head [Head]", {0.0000f, 0.9426f, 0.3338f}, 180.f, 0.05f, 0.05f}}},
    {"/hagraven/", 2, 0, 0, 65.f, 0.f,
     {{"NPC Neck [Neck]", {0.0000f, 1.0000f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Head [Head]", {0.0000f, 1.0000f, 0.0000f}, 180.f, 0.05f, 0.05f}}},
    {"/spriggan/", 2, 0, 0, 65.f, 0.f,
     {{"NPC Neck [Neck]", {0.0106f, 0.9901f, 0.1402f}, 180.f, 0.075f, 0.05f},
      {"NPC Head [Head]", {0.0107f, 0.9999f, 0.0002f}, 180.f, 0.075f, 0.05f}}},
    {"/troll/", 4, 0, 0, 60.f, 45.f,
     {{"NPC Spine1 [Spn1]", {0.0000f, 0.9979f, -0.0641f}, 180.f, 0.01f, 0.05f},
      {"NPC Spine2 [Spn2]", {0.0000f, 0.9797f, 0.2003f}, 180.f, 0.02f, 0.05f},
      {"NPC Neck [Neck]", {0.0020f, 0.8633f, 0.5046f}, 180.f, 0.05f, 0.05f},
      {"NPC Head [Head]", {0.0000f, 0.9981f, 0.0620f}, 180.f, 0.05f, 0.05f}}},
    {"/dragonpriest/", 2, 0, 0, 50.f, 0.f,
     {{"DragPriestNPC Neck [Neck]", {0.0100f, 0.9583f, 0.2857f}, 180.f, 0.05f, 0.05f},
      {"DragPriestNPC Head [Head]", {0.0098f, 0.9990f, 0.0446f}, 180.f, 0.05f, 0.05f}}},
    {"/atronachflame/", 2, 0, 0, 65.f, 0.f,
     {{"FireAtronach_Neck [Neck]", {0.0097f, 0.9996f, 0.0261f}, 180.f, 0.075f, 0.05f},
      {"FireAtronach_Head [Head]", {0.0093f, 0.9997f, -0.0236f}, 180.f, 0.075f, 0.05f}}},
    {"/werewolfbeast/", 2, 1, 0, 100.f, 45.f,
     {{"NPC Spine2 [Spn2]", {0.1909f, 0.5020f, 0.8436f}, 20.f, 0.05f, 0.05f},
      {"NPC Head [Head]", {0.1716f, 0.9132f, 0.3696f}, 120.f, 0.2f, 0.05f}}},
    {"/horse/", 6, 0, 0, 85.f, 0.f,
     {{"HorseSpine4", {0.0000f, -0.1713f, 0.9852f}, 180.f, 0.05f, 0.05f},
      {"HorseNeck1", {0.0000f, 0.8250f, 0.5651f}, 180.f, 0.05f, 0.05f},
      {"HorseNeck2", {0.0000f, 0.7764f, 0.6303f}, 180.f, 0.05f, 0.05f},
      {"HorseNeck3", {0.0000f, 0.7450f, 0.6671f}, 180.f, 0.05f, 0.05f},
      {"HorseNeck4", {0.0000f, 0.6629f, 0.7487f}, 180.f, 0.05f, 0.05f},
      {"HorseScull", {0.0000f, 0.0058f, 1.0000f}, 180.f, 0.05f, 0.05f}}},
    {"/dragon/", 6, 0, 0, 90.f, 20.f,
     {{"NPC Neck1", {1.0000f, -0.0049f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Neck2", {0.9930f, 0.1183f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Neck3", {0.8974f, -0.4411f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Neck4", {0.9853f, -0.1708f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Neck5", {0.9835f, 0.1812f, 0.0000f}, 180.f, 0.05f, 0.05f},
      {"NPC Head", {0.9939f, 0.1104f, 0.0000f}, 45.f, 0.05f, 0.05f}}},
    {"/bear/", 4, 0, 1, 65.f, 15.f,
     {{"NPC Ribcage", {0.7071f, 0.7071f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"NPC Neck1", {0.7020f, 0.7122f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"NPC Neck2", {0.9554f, 0.2954f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"NPC Head", {0.9776f, -0.2104f, 0.0000f}, 180.f, 0.075f, 0.05f}}},
    {"/canine/", 4, 0, 1, 90.f, 0.f,
     {{"Canine_Spine3", {0.0000f, -0.0232f, 0.9997f}, 90.f, 0.2f, 0.2f},
      {"Canine_Neck1", {0.0000f, 0.3857f, 0.9226f}, 120.f, 0.2f, 0.2f},
      {"Canine_Neck2", {0.0000f, 0.3104f, 0.9506f}, 90.f, 0.2f, 0.2f},
      {"Canine_Head", {0.0000f, -0.2546f, 0.9671f}, 180.f, 0.2f, 0.2f}}},
    {"/cow/", 5, 0, 1, 65.f, 10.f,
     {{"Ribcage", {0.0000f, -0.0064f, 1.0000f}, 180.f, 0.03f, 0.02f},
      {"Neck1", {0.9995f, -0.0324f, 0.0000f}, 11.5f, 0.03f, 0.02f},
      {"Neck2", {0.9987f, 0.0501f, 0.0000f}, 22.5f, 0.03f, 0.02f},
      {"Neck3", {0.9602f, 0.2794f, 0.0000f}, 22.5f, 0.03f, 0.02f},
      {"Scull", {0.7220f, -0.6919f, 0.0000f}, 22.5f, 0.03f, 0.02f}}},
    {"/deer/", 6, 0, 1, 90.f, 45.f,
     {{"ElkRibcage", {0.0000f, 0.2430f, 0.9700f}, 90.f, 0.05f, 0.05f},
      {"ElkNeck1", {0.0000f, -0.0771f, 0.9970f}, 90.f, 0.05f, 0.05f},
      {"ElkNeck2", {0.0000f, 0.1993f, 0.9799f}, 90.f, 0.05f, 0.05f},
      {"ElkNeck3", {0.0000f, 0.6695f, 0.7428f}, 90.f, 0.05f, 0.05f},
      {"ElkNeck4", {0.0000f, 0.8938f, 0.4484f}, 90.f, 0.05f, 0.05f},
      {"ElkScullBase", {0.0000f, 0.1468f, 0.9892f}, 90.f, 0.05f, 0.05f}}},
    {"/goat/", 6, 0, 1, 65.f, 0.f,
     {{"Goat_Spine3", {0.0000f, -0.0232f, 0.9997f}, 180.f, 0.075f, 0.05f},
      {"Goat_Neck1", {0.0053f, 0.0900f, 0.9959f}, 180.f, 0.075f, 0.05f},
      {"Goat_Neck2", {0.0049f, 0.3905f, 0.9206f}, 180.f, 0.075f, 0.05f},
      {"Goat_Neck3", {0.0044f, 0.5755f, 0.8178f}, 180.f, 0.075f, 0.05f},
      {"Goat_Neck4", {0.0036f, 0.7441f, 0.6681f}, 180.f, 0.075f, 0.05f},
      {"Goat_Head", {0.0059f, -0.2504f, 0.9681f}, 180.f, 0.075f, 0.05f}}},
    {"/horker/", 6, 0, 1, 65.f, 0.f,
     {{"Horker_Ribcage", {0.0000f, 0.1480f, 0.9890f}, 180.f, 0.05f, 0.05f},
      {"Horker_Neck1", {0.0052f, -0.1399f, 0.9902f}, 180.f, 0.05f, 0.05f},
      {"Horker_Neck2", {0.0052f, -0.1561f, 0.9877f}, 180.f, 0.05f, 0.05f},
      {"Horker_Neck3", {0.0052f, 0.0770f, 0.9970f}, 180.f, 0.05f, 0.05f},
      {"Horker_Neck4", {0.0052f, 0.0887f, 0.9960f}, 180.f, 0.05f, 0.05f},
      {"Horker_Head", {0.0011f, -0.9998f, 0.0196f}, 180.f, 0.05f, 0.05f}}},
    {"/mammoth/", 3, 0, 7, 65.f, 0.f,
     {{"Mammoth Spine 4", {0.0000f, 0.2302f, 0.9732f}, 180.f, 0.01f, 0.01f},
      {"Mammoth Neck", {0.8549f, 0.5188f, 0.0000f}, 180.f, 0.01f, 0.01f},
      {"Mammoth Head", {0.7219f, -0.6920f, 0.0000f}, 180.f, 0.01f, 0.01f}}},
    {"/sabrecat/", 5, 0, 1, 45.f, 0.f,
     {{"Sabrecat_Spine[Spn3]", {0.0000f, 0.1898f, 0.9818f}, 180.f, 0.075f, 0.05f},
      {"Sabrecat_Neck[Nek0]", {0.9475f, 0.3197f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"Sabrecat_Neck[Nek1]", {0.9526f, 0.3042f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"Sabrecat_Neck[Nek2]", {0.9998f, -0.0202f, 0.0000f}, 180.f, 0.075f, 0.05f},
      {"Sabrecat_Head [Head]", {0.8471f, -0.5314f, 0.0000f}, 180.f, 0.075f, 0.05f}}},
    {"/skeever/", 3, 0, 1, 65.f, 0.f,
     {{"SpineUpperSpine", {0.0000f, -0.2291f, 0.9734f}, 180.f, 0.1f, 0.075f},
      {"Neck", {0.0000f, 0.3826f, 0.9239f}, 180.f, 0.1f, 0.075f},
      {"Head", {0.0000f, 0.0000f, 1.0000f}, 180.f, 0.1f, 0.075f}}},
};
#define KES_LOOK_CART 1 /* row: who sits in a cart turns neck and head only */
/* What people do without looking about them: the states of mt_behavior that begin with HeadTrackingOff */
static const char kKesStill[] =
    "altar_leftexit altar_leftidle animobjectchairdrinkingidlevar1 animobjectchairdrinkingidlevar2 animobjectchaireatingidlevar1 "
    "animobjectchaireatingidlevar2 animobjectcheer animobjectcheers animobjectcheerslow animobjectdrinkcheers animobjectdrinkingidlestart "
    "animobjectdrinkingidlevar1 animobjectdrinkingidlevar2 animobjectdrinkwipe animobjecteatingidlestart animobjecteatingidlevar1 "
    "animobjecteatingidlevar2 animobjectflutelong animobjectfluteshort aobarstooldrink aobarstooldrinkslam aobarstooldrinkslamvar1 aobarstoolmugdrink "
    "aobarstoolpassoutwake aobartabledrink aobartabledrinkslam aobartabledrinkslamvar1 aobartablemugdrink aobartablepassoutwake aoexecutioneeenter "
    "aoexecutionerchop aoexecutionerchopplayer aoexecutionerenter aoexecutionguardchop bed_death bed_leftenter bed_leftexit bed_leftquickexit "
    "bed_leftsleep bed_rightenter bed_rightexit bed_rightquickexit bed_rightsleep bedroll_frontenter bedroll_frontexit bedroll_frontquickexit "
    "bedroll_frontsleep bedroll_leftenter bedroll_leftexit bedroll_leftquickexit bedroll_leftsleep bedroll_rightenter bedroll_rightexit "
    "bedroll_rightquickexit bedroll_rightsleep blacksmithanvilhammer bleedout_backward bleedout_forward bleedout_idle bleedout_left bleedout_right "
    "bleedout_transout bleedout_turnleft bleedout_turnright blleedout_transin cannibal_feedcrouching cannibal_feedstanding cartdriveridle "
    "cartprisoneraexit cartprisonerbexit cartprisonercexit cartprisonerdexit chair_soupidleeat chair_soupidleeattwice da02_boethiahpostenter "
    "da02_boethiahpostidle idleblessingkneel_enter idleblessingkneel_exit idleblessingkneel_loop idlebook_onepage idlebook_pagesturn idlebook_read "
    "idlebookdoublechecktable idlechairbook_onepage idlechairbook_pagesturn idlechairbook_read idlecoffin_exit idlecoffin_idle "
    "idlegreybeardmeditateentera idlegreybeardmeditateexita idlegreybeardmeditateidlea idlegreybeardmeditateidleb idlegreybeardmeditateidlec "
    "idlenoteread idlenoteread_enter idlenoteread_exit idlepraycrouched_enter idlepraycrouched_exit idlepraycrouched_loop idlewriteledgerwrite "
    "idlewritetablechairenter idlewritetablechairidle idlewritetablestandingenter idlewritetablestandingexit idlewritetablestandingidle "
    "mq105_silentbow mq201party_holdingdrinkr_drink mq206_felldirritualenter mq206_felldirritualexit mq206_felldirritualidlea mq206_felldirritualidleb "
    "mq206_felldirritualidlerecoil mt_idle_nervous_lookaround mt_idle_nervous_lookleft mt_idle_nervous_lookright mt_leverfloorpull mt_pointfar_01 "
    "mt_pointfar_02 paired_1hmsneakkillbacka paired_extractwerewolfspirit paired_huga paired_offsetboundstandingcut paired_ww_pairedfeedingwithhuman "
    "paired_ww_pairedheadsmash paired_ww_pairedheadthrow paired_ww_pairedmaulingwithhuman special_dwemerextractor special_hollowhornblow "
    "special_strhornblow special_surrender t02_ascendfemaleenter t02_ascendfemaleidle t02_ascendmaleenter t02_ascendmaleidle vampire_feed_bedleft "
    "vampire_feed_bedright vampire_feed_bedrollleft_kneeling vampire_feed_bedrollright_kneeling webidleunalerted"
    ;
static u64 *s_kes_still;
static u32 s_kes_still_n;
static int kes_key_cmp(const void *a, const void *b) { return *(const u64 *)a < *(const u64 *)b ? -1 : *(const u64 *)a > *(const u64 *)b; }
static void kes_still_open(void) {
    static const char *const dir[3] = {"", "male/", "female/"};
    u32 n = 0;
    if (s_kes_still) return;
    for (const char *p = kKesStill; *p; p++) n += p[1] == ' ' || !p[1];
    if (!(s_kes_still = (u64 *)malloc(sizeof(u64) * n * 3u))) return;
    G.tracked += sizeof(u64) * n * 3u;
    for (const char *p = kKesStill; *p;) {
        const u32 len = (u32)strcspn(p, " ");
        for (int d = 0; d < 3 && len && s_kes_still_n < n * 3u; d++) {
            char path[160];
            snprintf(path, sizeof path, "meshes/actors/character/animations/%s%.*s.hkx", dir[d], (int)len, p);
            s_kes_still[s_kes_still_n++] = osk_path_key(path);
        }
        p += len;
        while (*p == ' ') p++;
    }
    qsort(s_kes_still, s_kes_still_n, sizeof *s_kes_still, kes_key_cmp);
}
/* The bones of its row, by name, and for every bone how far down that chain it hangs */
static void kes_look_bones(AnimSet *S) {
    const char *sk = kes_kind(S);
    S->kes_lk = -1;
    memset(S->kes_sub, 0, sizeof S->kes_sub);
    for (u32 i = 0; i < sizeof kKesLooks / sizeof *kKesLooks && S->kes_lk < 0; i++)
        if (i != KES_LOOK_CART && strstr(sk, kKesLooks[i].kind)) S->kes_lk = (s8)i;
    if (S->kes_lk < 0) return;
    const KesLook *L = &kKesLooks[S->kes_lk];
    for (u32 i = 0; i < L->n; i++)
        if ((S->kes_lb[i] = (s16)osk_anim_skeleton_find(&S->skel, osk_anim_name_hash(L->b[i].bone))) < 0) { S->kes_lk = -1; return; }
    for (u32 b = 0; b < S->skel.bone_count && b < MAX_BONES; b++)
        for (s32 k = (s32)b, guard = 0; k >= 0 && guard < MAX_BONES && !S->kes_sub[b]; k = S->skel.parent[k], guard++)
            for (u32 i = 0; i < L->n; i++)
                if (k == S->kes_lb[i]) S->kes_sub[b] = (u8)(i + 1u);
}
static const KesLook *kes_look_of(const Actor *a, const AnimSet *S) {
    return S->kes_lk < 0 ? NULL : riding_clip(a) && !S->kes_lk ? &kKesLooks[KES_LOOK_CART] : &kKesLooks[S->kes_lk];
}
/* Not while it staggers, lies there or is held; people not in what kKesStill has; a beast not in its blows or its fidgets */
static int kes_may_look(const Actor *a, const AnimSet *S) {
    if (a->combat_dead || a->combat == 1 || a->rag || a->km_on || a->bl_st) return 0;
    if (S->set_flags & OSK_ASET_DRAGON) return a->dstate != DS_TAKEOFF && a->dstate != DS_LAND && a->dstate != DS_CRASH && !d_dying(a->dstate);
    if (!(S->set_flags & OSK_ASET_HUMAN)) return a->combat != 3 && !a->furn_state && !(a->fade_of & 0x1fffu);
    if (a->furn_state >= FS_ENTER && (a->furn_use == FU_BED_LEFT || a->furn_use == FU_BED_RIGHT || a->furn_use == FU_BEDROLL)) return 0;
    const u32 of = a->fade_of;
    u64 key = 0;
    if (of >= 1u && of <= QIDLE_MAX) key = S->qidle[of - 1u].key;
    else if (of >= 100u && of < 100u + FU_COUNT * FC_COUNT) {
        const FurnClip *f = furn_nth(S, (int)(of - 100u));
        key = f ? f->key : 0;
    }
    return !key || !s_kes_still || !bsearch(&key, s_kes_still, s_kes_still_n, sizeof key, kes_key_cmp);
}
static f32 kes_gain(f32 g, f32 dt) { return 1.f - powf(1.f - g, dt * 60.f); }
static void kes_head_track(Actor *a, const f32 player[3], f32 player_dz, const Actor *const *spk, int nspk, f32 dt) {
    const AnimSet *S = &G.sets[a->set];
    const KesLook *L = kes_look_of(a, S);
    const int dragon = (S->set_flags & OSK_ASET_DRAGON) != 0;
    f32 t[3], yaw = 0.f, pitch = 0.f;
    u32 tref = 0;
    int look = 0;
    if (a->speak_t > 0.f) a->speak_t -= dt;
    if (!L) { a->look_ref = 0; return; }
    if (kes_may_look(a, S) && a->dist < (dragon ? 8000.f : 3000.f)) {
        if (dragon && a->combat_reach > 0.f && a->dstate != DS_NONE)
            t[0] = a->combat_target[0], t[1] = a->combat_target[1], t[2] = a->combat_target[2] + LOOK_EYE_Z * 0.9f, tref = LOOK_PLAYER_REF, look = 1;
        else look = look_pick(a, player, player_dz, spk, nspk, dt, t, &tref);
    }
    if (look) {
        f32 w[12], h[3], d[3], l[3];
        actor_world(a, w);
        if (a->model_valid) { /* from where its head is drawn */
            const f32 *m = a->model[S->kes_lb[L->n - 1u]];
            for (int k = 0; k < 3; k++) h[k] = w[k * 4] * m[3] + w[k * 4 + 1] * m[7] + w[k * 4 + 2] * m[11] + w[k * 4 + 3];
        } else head_pos(a, h);
        for (int k = 0; k < 3; k++) d[k] = t[k] - h[k];
        for (int k = 0; k < 3; k++) l[k] = w[k] * d[0] + w[4 + k] * d[1] + w[8 + k] * d[2];
        const f32 flat = hypotf(l[0], l[1]), front = riding_clip(a) ? a->look_body : 0.f, deg = 0.01745329f;
        yaw = wrap_pi(atan2f(l[0], l[1]) - front), pitch = atan2f(l[2], flat);
        const f32 off = acosf(clampf(cosf(yaw) * cosf(pitch), -1.f, 1.f)), most = (L->limit + (a->kes_look_on ? L->more : 0.f)) * deg;
        if (hypotf(d[0], d[1]) < 8.f || (riding_clip(a) && !a->model_valid)) look = 0; /* (on top of it) */
        else if (off > most) {
            if (!L->on_beyond) look = 0;
            else {
                if (fabsf(yaw) > 2.6f && a->kes_look_on) yaw = a->look_yaw < 0.f ? -fabsf(yaw) : fabsf(yaw); /* (right behind him: not over the other shoulder) */
                yaw = clampf(yaw, -L->limit * deg, L->limit * deg), pitch = clampf(pitch, -L->limit * deg, L->limit * deg);
            }
        }
        if (look) {
            /* where it looks moves there by fHeadTrackSpeed*: 60 degrees a second, 200 with more than ten of them to go */
            const f32 y0 = a->kes_look_on ? a->look_yaw : a->look_cur, p0 = a->kes_look_on ? a->look_pitch : a->look_pcur;
            const f32 left = hypotf(yaw - y0, pitch - p0), step = (60.f + 140.f * clampf((left / deg - 5.f) / 5.f, 0.f, 1.f)) * deg * dt;
            if (left > step) yaw = y0 + (yaw - y0) * step / left, pitch = p0 + (pitch - p0) * step / left;
            a->look_yaw = yaw, a->look_pitch = pitch;
            a->kes_ld[0] = sinf(yaw + front) * cosf(pitch), a->kes_ld[1] = cosf(yaw + front) * cosf(pitch), a->kes_ld[2] = sinf(pitch);
        }
    }
    a->look_ref = look ? tref : 0;
    a->kes_look_on = (u8)look;
    /* what others ask of it: how far round he has his head */
    f32 far = 0.f;
    for (u32 i = 0; i < L->n; i++) far += L->b[i].limit * 0.01745329f;
    const f32 g = kes_gain(look ? L->b[L->n - 1u].on : L->b[L->n - 1u].off, dt);
    a->look_cur += ((look ? clampf(yaw, -far, far) : 0.f) - a->look_cur) * g;
    a->look_pcur += ((look ? clampf(pitch, -far, far) : 0.f) - a->look_pcur) * g;
    a->look_w += ((look ? 1.f : 0.f) - a->look_w) * g;
    G.stats.head_tracking += a->look_w > 0.05f;
}
/* (x, y, z) -> the turn that brings the unit vector p onto q, about the axis across both */
static void kes_onto(const f32 p[3], const f32 q[3], f32 R[9]) {
    const f32 v[3] = {p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0]};
    const f32 c = p[0] * q[0] + p[1] * q[1] + p[2] * q[2], k = 1.f / fmaxf(1.f + c, 1e-3f);
    R[0] = c + v[0] * v[0] * k, R[1] = v[0] * v[1] * k - v[2], R[2] = v[0] * v[2] * k + v[1];
    R[3] = v[0] * v[1] * k + v[2], R[4] = c + v[1] * v[1] * k, R[5] = v[1] * v[2] * k - v[0];
    R[6] = v[0] * v[2] * k - v[1], R[7] = v[1] * v[2] * k + v[0], R[8] = c + v[2] * v[2] * k;
}
static void kes_look_pose(Actor *a, const AnimSet *S, OskAnimMat34 *m) { /* (in the animation jobs) */
    const KesLook *L = kes_look_of(a, S);
    const int on = a->kes_look_on && a->look_w > 0.f;
    if (!L || (!on && !a->kes_look_is)) return;
    const f32 dt = a->model_valid ? clampf(G.clock - a->model_t, 0.f, 0.25f) : 1.f, *T = a->kes_ld;
    const int fight = S->set_flags & OSK_ASET_DRAGON && a->combat_reach > 0.f; /* BSLookAtModifier_m_onGain_Combat */
    f32 far = 0.f, gain = 0.f, had = -1.f;
    int left = 0;
    for (u32 i = 0; i < L->n; i++) left += L->b[i].limit > 0.f && !(L->moving >> i & 1u && a->speed < 1.f);
    for (u32 i = 0; i < L->n; i++) {
        const int b = S->kes_lb[i], turns = L->b[i].limit > 0.f && !(L->moving >> i & 1u && a->speed < 1.f);
        const f32 *f = L->b[i].fwd, *r = m[b], step = on ? fight ? 0.075f : L->b[i].on : L->b[i].off;
        f32 d[3], q[3], c[3], *cur = a->kes_look[i];
        for (int k = 0; k < 3; k++) d[k] = r[k * 4] * f[0] + r[k * 4 + 1] * f[1] + r[k * 4 + 2] * f[2];
        const f32 dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (!(dl > 1e-4f)) return;
        for (int k = 0; k < 3; k++) q[k] = d[k] /= dl;
        if (on && turns) { /* from where the clip has it, its share of the way to the one it looks at */
            const f32 way = acosf(clampf(d[0] * T[0] + d[1] * T[1] + d[2] * T[2], -1.f, 1.f)), lim = L->b[i].limit * 0.01745329f;
            const f32 go = fminf(way / (f32)left, lim);
            if (way > 1e-3f && way < 3.0f) {
                const f32 s = 1.f / sinf(way), kd = sinf(way - go) * s, kt = sinf(go) * s;
                for (int k = 0; k < 3; k++) q[k] = d[k] * kd + T[k] * kt;
            }
        }
        left -= turns;
        for (int k = 0; k < 3; k++) c[k] = (r[k] * q[0] + r[4 + k] * q[1] + r[8 + k] * q[2]) / dl; /* in the bone's own axes */
        if (!a->kes_look_is) memcpy(cur, f, 12);
        if (step != had) had = step, gain = kes_gain(step, dt);
        for (int k = 0; k < 3; k++) cur[k] += (c[k] - cur[k]) * gain;
        const f32 cl = sqrtf(cur[0] * cur[0] + cur[1] * cur[1] + cur[2] * cur[2]);
        if (!(cl > 1e-3f)) { memcpy(cur, f, 12); continue; }
        for (int k = 0; k < 3; k++) cur[k] /= cl;
        for (int k = 0; k < 3; k++) q[k] = (r[k * 4] * cur[0] + r[k * 4 + 1] * cur[1] + r[k * 4 + 2] * cur[2]) / dl;
        const f32 bent = 1.f - (q[0] * d[0] + q[1] * d[1] + q[2] * d[2]);
        if (bent > far) far = bent;
        if (bent < 1e-6f) continue;
        f32 R[9];
        kes_onto(d, q, R);
        const f32 px = r[3], py = r[7], pz = r[11];
        for (u32 j = 0; j < S->skel.bone_count && j < MAX_BONES; j++) {
            if (S->kes_sub[j] <= i) continue;
            f32 *n = m[j];
            for (int k = 0; k < 3; k++) {
                const f32 x = n[k], y = n[4 + k], z = n[8 + k];
                n[k] = R[0] * x + R[1] * y + R[2] * z, n[4 + k] = R[3] * x + R[4] * y + R[5] * z, n[8 + k] = R[6] * x + R[7] * y + R[8] * z;
            }
            const f32 x = n[3] - px, y = n[7] - py, z = n[11] - pz;
            n[3] = px + R[0] * x + R[1] * y + R[2] * z, n[7] = py + R[3] * x + R[4] * y + R[5] * z, n[11] = pz + R[6] * x + R[7] * y + R[8] * z;
        }
    }
    a->kes_look_is = on || far > 1e-6f;
}
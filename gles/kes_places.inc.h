/* The end of quest/quest_app.c. What the game's records say of the places people use, and the engine leaves unread:
 *   FURN ENAM, NAM0   the sides a seat is closed on: a chair at a table is left to the side, not into the table
 *   REFR XPRD         how long who patrols stays at a point of his round (guards, Sigrid with guests in the house)
 *   IDLM IDLA         what he does there meanwhile */
#include <osk/packages.h>

typedef struct { u32 form, place, closed; } KesShut;
typedef struct { u32 form; f32 stay; } KesStay;
typedef struct { u32 form, pose; } KesPose;
static KesShut *s_shut;
static KesStay *s_stay;
static KesPose *s_pose;
static u32 s_nshut, s_nstay, s_npose;

/* What people do at a marker, of what needs nothing in the hand: the idle and its clip. */
static const struct { u32 idle; const char *clip; } kPose[] = {
    {0x0002E52Au, "idlewarmhands"}, {0x000E8642u, "idlewarmhands"}, {0x000E8643u, "idlewarmhands_crouched"}, {0x00075C62u, "idlelookfar"},
    {0x00075C3Du, "idleexamine"}, {0x000977EDu, "idlestudy"}, {0x000FF7F4u, "mt_idle_a_arms_crossedloop"}, {0x0006FF0Fu, "searchingtable"},
    {0x0006FF14u, "searchingchest"}, {0x0006F300u, "idlepray"},
};

/* One of the two tables of single fields ('FSUB': base records, 'RSUB': placed references), before it is let go. */
void kes_places(const void *fsub, const void *rsub) {
    const u8 *t = (const u8 *)(fsub ? fsub : rsub);
    if (!t || (fsub ? s_shut != NULL : s_stay != NULL)) return;
    const OskRecTableHeader *h = (const OskRecTableHeader *)t;
    const u32 *keys = (const u32 *)(t + h->keys_offset);
    const OskRecFsub *row = (const OskRecFsub *)(t + h->rows_offset);
    for (int pass = 0; pass < 2; pass++) {
        u32 ns = 0, np = 0, nw = 0;
        for (u32 i = 0; i < h->count; i++) {
            const OskRecFsubEntry *e = (const OskRecFsubEntry *)osk_rec_list(t, row[i].entries, 3);
            const u32 n = e ? row[i].entries.count : 0;
            int posed = 0;
            for (u32 k = 0; k < n; k++) {
                if (e[k].scope != OSK_FSUB_NO_SCOPE) continue;
                if (rsub && e[k].tag == OSK_FOURCC('X', 'P', 'R', 'D') && !e[k].field) {
                    KesStay s = {keys[i], 0.f};
                    memcpy(&s.stay, &e[k].value, 4);
                    if (!(s.stay > 0.f)) continue;
                    if (pass) s_stay[nw] = s;
                    nw++;
                }
                if (fsub && e[k].tag == OSK_FOURCC('N', 'A', 'M', '0') && e[k].field & 1u && e[k].value & 15u)
                    for (u32 j = 0; j < n; j++) { /* (which of its places that is) */
                        if (e[j].tag != OSK_FOURCC('E', 'N', 'A', 'M') || e[j].scope != OSK_FSUB_NO_SCOPE || e[j].field != e[k].field / 2u) continue;
                        if (pass) s_shut[ns] = (KesShut){keys[i], e[j].value, e[k].value & 15u};
                        ns++;
                    }
                if (fsub && !posed && e[k].tag == OSK_FOURCC('I', 'D', 'L', 'A'))
                    for (u32 j = 0; j < OSK_ARRAY_COUNT(kPose) && !posed; j++) {
                        if (kPose[j].idle != e[k].value) continue;
                        if (pass) s_pose[np] = (KesPose){keys[i], j};
                        np++, posed = 1;
                    }
            }
        }
        if (pass) break;
        if (rsub) s_nstay = (s_stay = (KesStay *)calloc(nw + 1u, sizeof *s_stay)) ? nw : 0;
        else {
            s_nshut = (s_shut = (KesShut *)calloc(ns + 1u, sizeof *s_shut)) ? ns : 0;
            s_npose = (s_pose = (KesPose *)calloc(np + 1u, sizeof *s_pose)) ? np : 0;
        }
        if (rsub ? !s_stay : !s_shut || !s_pose) { s_nstay = rsub ? 0 : s_nstay; if (!rsub) s_nshut = s_npose = 0; return; }
    }
    if (rsub) OSK_LOGI("places: %u points where who patrols stays a while", (unsigned)s_nstay);
    else OSK_LOGI("places: %u seats closed on a side, %u markers with something to do", (unsigned)s_nshut, (unsigned)s_npose);
}

/* The first of the entries (in order of their forms, three or two words each) for one, or n. */
static u32 kes_first(const void *list, u32 n, u32 size, u32 form) {
    u32 lo = 0, hi = n;
    while (lo < hi) {
        const u32 mid = (lo + hi) / 2u;
        if (*(const u32 *)((const u8 *)list + (size_t)mid * size) < form) lo = mid + 1u;
        else hi = mid;
    }
    return lo < n && *(const u32 *)((const u8 *)list + (size_t)lo * size) == form ? lo : n;
}
u32 kes_side_closed(u32 furn, u32 place) {
    for (u32 i = kes_first(s_shut, s_nshut, sizeof *s_shut, furn); i < s_nshut && s_shut[i].form == furn; i++)
        if (s_shut[i].place == place) return s_shut[i].closed;
    return 0;
}
f32 kes_point_stay(u32 ref) {
    const u32 i = kes_first(s_stay, s_nstay, sizeof *s_stay, ref);
    return i < s_nstay ? s_stay[i].stay : 0.f;
}
const char *kes_marker_pose(u32 marker) {
    const u32 i = kes_first(s_pose, s_npose, sizeof *s_pose, marker);
    return i < s_npose ? kPose[s_pose[i].pose].clip : NULL;
}

/* Who is somewhere for a quest, and may move about there: what he does (OSK_PROC_*), 0 = he stays. */
u32 kes_ai_roams(const OskQuestSys *qs, u32 ref);
u32 kes_roams(u32 ref) { return osk_quest_app_sys() ? kes_ai_roams(osk_quest_app_sys(), ref) : 0; }/* The round of who is no quest's: the point after `node` (0: the nearest of it to `at`), its place, heading, stay and kind (0 any way
 * round, 1 furniture, 2 facing its way), its world and cell. 0 = there is none. */
u32 kes_ai_round(OskQuestSys *qs, u32 ref, u32 pack, u32 node, const f32 at[3], f32 o[6], u32 where[2]);
u32 kes_round_next(u32 ref, u32 pack, u32 node, const f32 at[3], f32 o[6], u32 where[2]) {
    return osk_quest_app_sys() ? kes_ai_round(osk_quest_app_sys(), ref, pack, node, at, o, where) : 0;
}
/* The package of his own list that has him walk a round at this hour, 0 = none. */
u32 kes_ai_own_round(OskQuestSys *qs, u32 ref, u32 npc, f32 hour);
u32 kes_own_round(u32 ref, u32 npc, f32 hour) { return osk_quest_app_sys() ? kes_ai_own_round(osk_quest_app_sys(), ref, npc, hour) : 0; }

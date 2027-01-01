/* The end of quest/quest_app.c. What the game's records say of the places people use, and the engine leaves unread:
 *   FURN ENAM, NAM0   the sides a seat is closed on: a chair at a table is left to the side, not into the table */
typedef struct { u32 form, place, closed; } KesShut;
static KesShut *s_shut;
static u32 s_nshut;

/* 'FSUB', the table of single fields of base records, before it is let go. */
void kes_places(const void *fsub) {
    const u8 *t = (const u8 *)fsub;
    if (!t || s_shut) return;
    const OskRecTableHeader *h = (const OskRecTableHeader *)t;
    const u32 *keys = (const u32 *)(t + h->keys_offset);
    const OskRecFsub *row = (const OskRecFsub *)(t + h->rows_offset);
    for (int pass = 0; pass < 2; pass++) {
        u32 ns = 0;
        for (u32 i = 0; i < h->count; i++) {
            const OskRecFsubEntry *e = (const OskRecFsubEntry *)osk_rec_list(t, row[i].entries, 3);
            const u32 n = e ? row[i].entries.count : 0;
            for (u32 k = 0; k < n; k++) {
                if (e[k].scope != OSK_FSUB_NO_SCOPE || e[k].tag != OSK_FOURCC('N', 'A', 'M', '0') || !(e[k].field & 1u) || !(e[k].value & 15u)) continue;
                for (u32 j = 0; j < n; j++) { /* (which of its places that is) */
                    if (e[j].tag != OSK_FOURCC('E', 'N', 'A', 'M') || e[j].scope != OSK_FSUB_NO_SCOPE || e[j].field != e[k].field / 2u) continue;
                    if (pass) s_shut[ns] = (KesShut){keys[i], e[j].value, e[k].value & 15u};
                    ns++;
                }
            }
        }
        if (!pass && !(s_shut = (KesShut *)calloc(ns + 1u, sizeof *s_shut))) return;
        s_nshut = pass ? ns : 0;
    }
    OSK_LOGI("places: %u seats closed on a side", (unsigned)s_nshut);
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

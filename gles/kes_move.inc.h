/* Part of actor.c. How people and beasts move over the ground, as the game has it: the speed, the turning and the gathering of
 * speed out of Skyrim.esm (MOVT, RACE), the clips for each speed out of the behaviour graphs (kes_gaits.inc.h), a pair of clips kept in
 * step by their footfalls, and the turns on the spot that have steps of their own. Dragons go their own way (kes_actor.inc.h). */
enum { KA_ANY = 0, KA_1H, KA_2H, KA_BOW, KA_FIGHT, KA_MAGIC, KA_SNEAK, KA_BLOCK, KA_STRIKE, KA_STRIKE2, KA_COUNT }; /* the first are AK_* */
#include "kes_gaits.inc.h"

/* Speeds (units a second): ahead walking and running, to the side, back. Turning (radians a second): standing, or at a walk; standing
 * ready to run; at a run. Seconds from standing to a full run, and back (RACE DATA, acceleration and deceleration rate: the
 * record does not say its unit [ASSUMED]). Seconds a graph takes from standing into a gait, and out of it. */
typedef struct KesMove { const char *kind; u8 arm; f32 speed[3][2], turn[3], up, down, go, stop; } KesMove;
#define KM_MAN {{80.1f, 370.f}, {80.f, 370.f}, {71.93f, 205.2f}}
static const KesMove kKesMoves[] = {
    {"/character/", KA_ANY, KM_MAN, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_1H, {{80.1f, 370.f}, {80.f, 370.f}, {45.45f, 205.2f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_MAGIC, {{80.1f, 370.f}, {80.f, 370.f}, {71.93f, 170.8f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_SNEAK, {{47.2f, 222.f}, {41.44f, 200.f}, {43.38f, 150.f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_BLOCK, {{81.f, 81.f}, {81.f, 81.f}, {71.f, 71.f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_STRIKE, {{80.1f, 288.f}, {80.f, 288.f}, {71.93f, 205.2f}}, {2.094f, 2.094f, 2.094f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/character/", KA_STRIKE2, {{75.78f, 180.3f}, {87.71f, 134.9f}, {75.43f, 104.7f}}, {2.094f, 2.094f, 2.094f}, 1.f, 1.f, 0.2f, 0.3f},
    {"/draugr/", KA_ANY, {{76.97f, 339.2f}, {76.97f, 339.2f}, {70.09f, 70.09f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/draugr/", KA_1H, {{92.25f, 345.4f}, {92.25f, 345.4f}, {70.09f, 70.09f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/draugr/", KA_2H, {{105.2f, 271.4f}, {105.2f, 271.4f}, {70.09f, 70.09f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/draugr/", KA_FIGHT, {{116.7f, 298.9f}, {116.7f, 298.9f}, {70.09f, 70.09f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/canine/character assets dog/", KA_ANY, {{74.54f, 500.1f}, {0}, {74.54f, 74.54f}}, {3.142f, 4.712f, 4.712f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/canine/", KA_ANY, {{74.54f, 555.6f}, {0}, {74.54f, 74.54f}}, {3.142f, 4.712f, 6.283f}, 0.6f, 2.f, 0.2f, 0.2f},
    {"/deer/", KA_ANY, {{169.8f, 833.f}, {0}, {123.8f, 123.8f}}, {1.571f, 3.142f, 1.571f}, 0.4f, 0.3f, 0.2f, 0.2f},
    {"/horse/", KA_ANY, {{125.1f, 450.f}, {0}, {108.1f, 108.1f}}, {1.571f, 4.712f, 4.712f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/cow/", KA_ANY, {{65.f, 525.5f}, {0}, {77.84f, 77.84f}}, {1.473f, 1.473f, 1.473f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/goat/", KA_ANY, {{62.13f, 360.f}, {0}, {39.65f, 39.65f}}, {3.142f, 4.712f, 4.712f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/chicken/", KA_ANY, {{34.71f, 251.9f}, {0}, {0}}, {1.473f, 1.473f, 1.473f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/hare/", KA_ANY, {{89.18f, 244.4f}, {0}, {0.f, 77.84f}}, {1.473f, 1.473f, 1.473f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/mudcrab/", KA_ANY, {{72.74f, 145.9f}, {72.74f, 145.9f}, {72.74f, 145.9f}}, {6.283f, 6.283f, 7.854f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/bear/", KA_ANY, {{59.82f, 638.1f}, {0}, {51.89f, 51.89f}}, {2.094f, 3.142f, 6.283f}, 0.8f, 0.7f, 0.2f, 0.2f},
    {"/sabrecat/", KA_ANY, {{113.1f, 563.f}, {0}, {66.79f, 66.79f}}, {4.189f, 4.189f, 6.283f}, 1.f, 4.f, 0.2f, 0.2f},
    {"/skeever/", KA_ANY, {{36.14f, 486.2f}, {0}, {36.14f, 36.14f}}, {3.142f, 3.142f, 6.283f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/horker/", KA_ANY, {{32.77f, 83.41f}, {0}, {32.77f, 32.77f}}, {1.571f, 3.142f, 4.712f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/slaughterfish/", KA_ANY, {{180.f, 360.f}, {0}, {15.f, 15.f}}, {3.142f, 4.712f, 4.712f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/mammoth/", KA_ANY, {{61.84f, 400.f}, {0}, {61.84f, 61.84f}}, {0.7854f, 0.7854f, 0.7854f}, 3.f, 3.f, 0.2f, 0.2f},
    {"/troll/", KA_ANY, {{102.7f, 269.5f}, {102.7f, 269.5f}, {83.11f, 83.11f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/falmer/", KA_BOW, {{100.4f, 100.4f}, {83.9f, 83.9f}, {81.55f, 81.55f}}, {3.142f, 3.142f, 3.142f}, 2.f, 2.f, 0.2f, 0.2f}, /* (its bow has no run) */
    {"/falmer/", KA_ANY, {{100.4f, 361.2f}, {83.9f, 213.8f}, {81.55f, 201.8f}}, {3.142f, 3.142f, 3.142f}, 2.f, 2.f, 0.2f, 0.2f},
    {"/frostbitespider/", KA_ANY, {{85.09f, 300.2f}, {90.09f, 154.2f}, {90.09f, 299.7f}}, {3.142f, 3.142f, 1.571f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/chaurus/", KA_ANY, {{85.51f, 350.3f}, {87.53f, 350.f}, {95.09f, 95.09f}}, {1.571f, 3.142f, 2.094f}, 0.7f, 0.6f, 0.4f, 0.4f},
    {"/giant/", KA_FIGHT, {{82.46f, 415.f}, {98.8f, 224.f}, {63.5f, 115.9f}}, {0.7854f, 2.094f, 2.094f}, 3.f, 3.f, 0.3f, 0.3f},
    {"/giant/", KA_ANY, {{61.84f, 61.84f}, {65.5f, 65.5f}, {54.43f, 54.43f}}, {0.7854f, 1.571f, 1.571f}, 3.f, 3.f, 0.3f, 0.3f},
    {"/hagraven/", KA_ANY, {{73.79f, 116.2f}, {73.79f, 116.2f}, {73.79f, 102.9f}}, {3.142f, 3.142f, 6.283f}, 2.f, 2.f, 0.2f, 0.2f},
    {"/spriggan/", KA_FIGHT, {{65.32f, 358.9f}, {67.93f, 358.9f}, {57.73f, 214.f}}, {1.571f, 1.571f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/spriggan/", KA_ANY, {{65.32f, 358.9f}, {90.57f, 358.9f}, {57.73f, 214.f}}, {1.571f, 1.571f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/werewolfbeast/", KA_ANY, {{70.f, 400.f}, {70.f, 400.f}, {70.f, 400.f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/dwarvenspider/", KA_ANY, {{99.8f, 284.7f}, {99.8f, 302.2f}, {100.f, 285.f}}, {3.84f, 3.84f, 3.84f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/dwarvenspherecenturion/", KA_BOW, {{192.f, 192.f}, {192.f, 192.f}, {192.f, 192.f}}, {1.571f, 1.571f, 1.571f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/dwarvenspherecenturion/", KA_ANY, {{192.f, 384.f}, {192.f, 384.f}, {192.f, 384.f}}, {1.571f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/dwarvensteamcenturion/", KA_FIGHT, {{96.f, 415.f}, {96.f, 220.f}, {96.f, 192.f}}, {1.178f, 2.094f, 2.094f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/dwarvensteamcenturion/", KA_ANY, {{96.f, 192.f}, {96.f, 192.f}, {96.f, 192.f}}, {1.178f, 1.178f, 1.178f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/icewraith/", KA_ANY, {{100.f, 319.7f}, {100.f, 319.7f}, {100.f, 319.7f}}, {12.57f, 12.57f, 12.57f}, 1.f, 1.f, 0.4f, 0.4f},
    {"/witchlight/", KA_ANY, {{500.f, 500.f}, {500.f, 500.f}, {500.f, 500.f}}, {6.283f, 6.283f, 6.283f}, 1.5f, 2.f, 0.2f, 0.2f},
    {"/wisp/", KA_ANY, {{100.f, 300.f}, {100.f, 300.f}, {100.f, 300.f}}, {6.283f, 6.283f, 6.283f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/dragonpriest/", KA_ANY, {{80.f, 300.f}, {80.f, 300.f}, {80.f, 300.f}}, {1.571f, 3.142f, 3.142f}, 4.f, 4.f, 0.2f, 0.2f},
    {"/atronachfrost/", KA_ANY, {{70.88f, 325.4f}, {70.27f, 276.5f}, {57.49f, 194.8f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.2f, 0.2f},
    {"/atronachflame/", KA_ANY, {{112.5f, 500.f}, {112.5f, 500.f}, {112.5f, 500.f}}, {3.142f, 3.142f, 3.142f}, 4.f, 4.f, 0.2f, 0.2f},
    {"/atronachstorm/", KA_ANY, {{100.f, 500.f}, {100.f, 500.f}, {100.f, 500.f}}, {3.142f, 3.142f, 3.142f}, 1.f, 1.f, 0.3f, 0.3f},
};
/* Turning on the spot with steps of its own, by a quarter and by half: left, right, and (people) straight into a walk. Where only
 * the left is there the game mirrors it (tools/install.py). */
static const struct { const char *kind, *clip[8]; } kKesTurns[] = {
    {"/character/", {"npc_turnleft90", "npc_turnleft180", "npc_turnright90", "npc_turnright180", "npc_turntowalkleft90", "npc_turntowalkleft180",
                     "npc_turntowalkright90", "npc_turntowalkright180"}},
    {"/canine/", {"turncannedl90", "turncannedl180", "turncannedr90", "turncannedr180"}},
    {"/skeever/", {"turncannedl90", "turncannedl180", "turncannedr90", "turncannedr180"}},
    {"/sabrecat/", {"turncannedl90", "turncannedl180", "turncannedr90", "turncannedr180"}},
    {"/horse/", {"turncannedl90", "turncannedl180", "turncannedr90", "turncannedr180"}},
    {"/bear/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/cow/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/goat/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/deer/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/horker/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/hare/", {"turncannedl90", "turncannedl180", "turncannedl90_mirrored", "turncannedl180_mirrored"}},
    {"/chicken/", {"turnlcannedl90", "turnlcannedl180", "turnlcannedl90_mirrored", "turnlcannedl180_mirrored"}},
    {"/mammoth/", {NULL, "turncannedl180", NULL, "turncannedl180_mirrored"}},
};
/* Their graphs keep no footfalls in step, or their clips have none that they look for. */
enum { KS_SYNC = 1, KS_SYNCFB = 2, KS_FOOT = 4 }; /* SyncLeft / SyncRight, SyncF_Left / SyncB_Right, FootLeft / FootRight */
static const struct { const char *kind; u8 by; } kKesSync[] = { /* what a kind's graph declares its sync points; all others SyncLeft / SyncRight */
    {"/character/", KS_FOOT}, {"/werewolfbeast/", KS_SYNC | KS_FOOT}, {"/mudcrab/", KS_SYNCFB}, {"/dragonpriest/", KS_SYNCFB}, {"/frostbitespider/", KS_SYNC | KS_SYNCFB},
    {"/chicken/", 0}, {"/hare/", 0}, {"/troll/", 0}, {"/falmer/", 0}, {"/chaurus/", 0}, {"/dwarvenspider/", 0}, {"/dwarvenspherecenturion/", 0},
    {"/slaughterfish/", 0}, {"/wisp/", 0}, {"/witchlight/", 0}, {"/atronachflame/", 0}, {"/atronachstorm/", 0}, {"/icewraith/", 0}};

#define KES_KNOTS 9
#define KES_NONE (-1)
#define KES_STATE_S 0.5f /* the four-legged: from the walking state of their graph into the running one */
#define KES_FADE_S 0.2f  /* into a turn and out of it */
typedef struct KesKnot { f32 v, rate, lean, far; s16 clip, l, r; } KesKnot; /* a clip: its number in the set's own, or -2 - CLIP_* */
typedef struct KesRow { u8 arm, way, n, run, cut; KesKnot k[KES_KNOTS]; } KesRow;
typedef struct KesSet {
    const KesMove *move[KA_COUNT];
    KesRow *row;
    FurnClip *clip, turn[8];
    f32 turn_end[8], turn_yaw[8]; /* when it lets go; how far round it has gone by then */
    u16 rows, clips;
    u8 marks;
} KesSet;

static f32 approach(f32 v, f32 target, f32 k);
static f32 clampf(f32 v, f32 lo, f32 hi);
static void local_to_world(f32 h, f32 dx, f32 dy, f32 out[2]);
static int cs_step(Actor *a, const OskCollisionWorld *col, f32 ux, f32 uy, f32 v, f32 dt);
static f32 cs_face(Actor *a, f32 tx, f32 ty, f32 rate, f32 dt);
static f32 turn_by(Actor *a, f32 dh, f32 rate, f32 dt);
static f32 kes_ease(f32 w) { return w <= 0.f ? 0.f : w >= 1.f ? 1.f : w * w * (3.f - 2.f * w); }
static const char *kes_kind(const AnimSet *S) { return S->desc && S->desc->skeleton ? S->desc->skeleton : ""; }

/* ---- the table of a set */
static const KesMove *kes_move_of(const char *sk, int arm) {
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kKesMoves); i++)
        if (kKesMoves[i].arm == arm && strstr(sk, kKesMoves[i].kind)) return &kKesMoves[i];
    return NULL;
}
static u64 kes_key(const AnimSet *S, const char *name, u32 len) { /* 0: the data does not have it */
    const char *sk = kes_kind(S), *d = strstr(sk, "actors/"), *e = d ? strstr(d, "/character assets") : NULL;
    char path[192];
    if (!e || !len) return 0;
    for (int k = S->set_flags & OSK_ASET_HUMAN ? 0 : 1; k < 2; k++) {
        snprintf(path, sizeof path, "%.*s/animations/%s%.*s.hkx", (int)(e - sk), sk, k ? "" : strstr(sk, "female") ? "female/" : "male/", (int)len, name);
        const u64 key = osk_path_key(path);
        if (osk_assets_find(key, NULL)) return key;
    }
    return 0;
}
static s16 kes_number(AnimSet *S, u64 key, u64 *keys, u32 *n) {
    if (!key) return KES_NONE;
    for (int c = 0; c < CLIP_COUNT; c++) if (S->have[c] && S->clip_key[c] == key) return (s16)(-2 - c);
    for (u32 i = 0; i < *n; i++) if (keys[i] == key) return (s16)i;
    keys[*n] = key;
    return (s16)(*n)++;
}
static void kes_row_read(AnimSet *S, KesRow *r, const char *t, u64 *keys, u32 *n) {
    int run = 0;
    while (*t) {
        KesKnot k = {0};
        char *e;
        k.v = strtof(t, &e), k.rate = strtof(e, &e), k.clip = k.l = k.r = KES_NONE;
        const char *name = e + 1, *q = name;
        while (*q && *q != ' ' && *q != '|' && *q != '#') q++;
        const u32 len = (u32)(q - name);
        k.clip = kes_number(S, kes_key(S, name, len), keys, n);
        if (*q == ' ') { /* ~degrees[:left:right] */
            char lean[2][64];
            k.lean = strtof(q + 2, &e) * 0.017453293f;
            if (*e == ':') {
                const char *m = strchr(e + 1, ':'), *z = m + 1;
                while (*z && *z != '|' && *z != '#') z++;
                snprintf(lean[0], sizeof lean[0], "%.*s", (int)(m - e - 1), e + 1), snprintf(lean[1], sizeof lean[1], "%.*s", (int)(z - m - 1), m + 1);
                e = (char *)z;
            } else {
                const u32 stem = len > 5 && !strncmp(q - 5, "_wolf", 5) ? len - 5 : len;
                for (int i = 0; i < 2; i++) snprintf(lean[i], sizeof lean[i], "%.*s%c%.*s", (int)stem, name, i ? 'r' : 'l', (int)(len - stem), name + stem);
            }
            q = e;
            if (k.clip != KES_NONE) k.l = kes_number(S, kes_key(S, lean[0], (u32)strlen(lean[0])), keys, n), k.r = kes_number(S, kes_key(S, lean[1], (u32)strlen(lean[1])), keys, n);
        }
        if (k.clip == KES_NONE || r->n >= KES_KNOTS) r->cut = 1;
        else {
            if (run && !r->run && r->n) r->run = r->n;
            r->k[r->n++] = k;
        }
        run |= *q == '#';
        t = *q ? q + 1 : q;
    }
}
static KesSet *kes_set(const AnimSet *set) { /* (made when it is first asked for) */
    AnimSet *S = (AnimSet *)set;
    if (S->kes || (S->set_flags & OSK_ASET_DRAGON)) return S->kes;
    KesSet *K = (KesSet *)calloc(1, sizeof *K);
    if (!K) return NULL;
    const char *sk = kes_kind(S), *dog = "/canine/character assets dog/";
    u32 rows = 0, n = 0;
#define KES_MINE(i) (strstr(sk, kKesGaits[i].kind) || (strstr(sk, dog) && kKesGaits[i].way && !strcmp(kKesGaits[i].kind, "/canine/")))
#define KES_KIN(i) (KES_MINE(i) && !(strstr(sk, dog) && !kKesGaits[i].way && strcmp(kKesGaits[i].kind, dog)))
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kKesGaits); i++) rows += KES_KIN(i);
    u64 *keys = rows ? (u64 *)malloc(rows * KES_KNOTS * 3 * sizeof *keys) : NULL;
    K->row = rows ? (KesRow *)calloc(rows, sizeof *K->row) : NULL;
    if (keys && K->row)
        for (u32 i = 0; i < OSK_ARRAY_COUNT(kKesGaits); i++) {
            if (!KES_KIN(i)) continue;
            KesRow *r = &K->row[K->rows];
            r->arm = kKesGaits[i].arm, r->way = kKesGaits[i].way;
            kes_row_read(S, r, kKesGaits[i].knots, keys, &n);
            if (r->n) K->rows++;
            else memset(r, 0, sizeof *r);
        }
#undef KES_MINE
#undef KES_KIN
    if (n && !(K->clip = (FurnClip *)calloc(n, sizeof *K->clip))) K->rows = 0, n = 0;
    for (u32 i = 0; i < n; i++) K->clip[i].key = keys[i];
    K->clips = (u16)n;
    free(keys);
    for (int c = 0; c < KA_COUNT; c++) K->move[c] = kes_move_of(sk, c);
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kKesTurns); i++) {
        if (!strstr(sk, kKesTurns[i].kind)) continue;
        for (int c = 0; c < 8; c++) if (kKesTurns[i].clip[c]) K->turn[c].key = kes_key(S, kKesTurns[i].clip[c], (u32)strlen(kKesTurns[i].clip[c]));
    }
    K->marks = KS_SYNC;
    for (u32 i = 0; i < OSK_ARRAY_COUNT(kKesSync); i++) if (strstr(sk, kKesSync[i].kind)) K->marks = kKesSync[i].by;
    track((ptrdiff_t)(sizeof *K + rows * sizeof *K->row + n * sizeof *K->clip));
    u32 cut = 0, turns = 0;
    for (u32 i = 0; i < K->rows; i++) cut += K->row[i].cut;
    for (int c = 0; c < 8; c++) turns += K->turn[c].key != 0;
    OSK_LOGI("actor: %s moves as in the game: %u gaits (%u with a clip the data does not have), %u clips of its own, %u turns", sk, (unsigned)K->rows, (unsigned)cut, (unsigned)n, (unsigned)turns);
    return S->kes = K;
}
static void kes_drop(AnimSet *S) {
    KesSet *K = S->kes;
    for (u32 i = 0; K && i < K->clips; i++) lazy_drop(&K->clip[i]);
    for (u32 i = 0; K && i < 8; i++) lazy_drop(&K->turn[i]);
}
static int kes_busy(const AnimSet *S) {
    const KesSet *K = S->kes;
    for (u32 i = 0; K && i < K->clips; i++) if (K->clip[i].pend_state == FP_FLIGHT) return 1;
    for (u32 i = 0; K && i < 8; i++) if (K->turn[i].pend_state == FP_FLIGHT) return 1;
    return 0;
}
static const OskAnimClip *kes_clip(const AnimSet *S, int c) {
    if (c <= -2) return S->have[-2 - c] ? &S->clip[-2 - c] : NULL;
    return c >= 0 && S->kes && c < S->kes->clips && S->kes->clip[c].ok ? &S->kes->clip[c].clip : NULL;
}
static const OskAnimClip *kes_want(const AnimSet *S, int c) { /* (its read is started here) */
    if (c >= 0) lazy_clip((AnimSet *)S, &S->kes->clip[c]);
    return kes_clip(S, c);
}

/* ---- how it goes about: what is in its hands, and what its movement record says to that */
static int kes_arm(const Actor *a, const AnimSet *S) {
    const int human = (S->set_flags & OSK_ASET_HUMAN) != 0;
    if (human && a->sneak_w > 0.5f) return KA_SNEAK;
    if (a->arm_out && a->arm_kind) return a->arm_kind;
    if (human && (a->mc_on || a->staff_out)) return KA_MAGIC;
    return a->combat_reach > 0.f || a->searching ? KA_FIGHT : KA_ANY;
}
static const KesMove *kes_moves(const Actor *a, const AnimSet *S) {
    const KesSet *K = S->kes;
    if (!K) return NULL;
    int arm = kes_arm(a, S);
    if ((S->set_flags & OSK_ASET_HUMAN) && arm != KA_SNEAK) arm = a->combat == 3 ? (arm == KA_2H ? KA_STRIKE2 : KA_STRIKE) : a->blocking ? KA_BLOCK : arm;
    const KesMove *m = K->move[arm];
    if (!m && arm != KA_ANY && arm < KA_FIGHT) m = K->move[KA_FIGHT];
    return m ? m : K->move[KA_ANY];
}
/* its walk and its run (units/s, scale 1) to `x`, eighths clockwise from ahead */
static void kes_speeds(const Actor *a, const AnimSet *S, f32 x, f32 *walk, f32 *run) {
    const KesMove *m = kes_moves(a, S);
    *walk = S->walk_speed, *run = S->have[CLIP_RUN] ? S->run_speed : S->walk_speed;
    if (!m) return;
    const f32 o = fabsf(x - 8.f * floorf((x + 4.f) / 8.f)), side = o <= 2.f ? 0.5f * o : 2.f - 0.5f * o;
    const f32 *p = m->speed[o <= 2.f ? 0 : 2], *q = m->speed[1];
    if (p[1] <= 0.f) p = m->speed[0];
    if (q[1] <= 0.f) q = p;
    *walk = p[0] + (q[0] - p[0]) * side, *run = p[1] + (q[1] - p[1]) * side;
    if (*walk <= 0.f) *walk = *run;
}
static int kes_runs(const AnimSet *S) { return S->have[CLIP_RUN] || (S->kes && S->kes->move[KA_ANY] && S->kes->move[KA_ANY]->speed[0][1] > S->kes->move[KA_ANY]->speed[0][0] * 1.05f); }
static f32 kes_turn(const Actor *a, const AnimSet *S) { /* radians a second */
    const KesMove *m = kes_moves(a, S);
    if (!m) return S->set_flags & OSK_ASET_DRAGON || S->turn_rate <= 0.f ? 3.142f : S->turn_rate;
    if (a->walk_w > 0.1f && a->kg.v > 1.f) return m->turn[a->kg.v > 0.5f * (m->speed[0][0] + m->speed[0][1]) ? 2 : 0];
    return m->turn[a->combat_reach > 0.f];
}
static f32 kes_chase_turn(const Actor *a) { return G.sets[a->set].set_flags & OSK_ASET_DRAGON ? 5.f : kes_turn(a, &G.sets[a->set]); }
/* (after move_type: its speeds to the last digit) */
static void kes_type(AnimSet *S) {
    const KesMove *m = S->set_flags & OSK_ASET_DRAGON ? NULL : kes_move_of(kes_kind(S), KA_ANY);
    if (m) S->walk_speed = m->speed[0][0], S->run_speed = m->speed[0][1];
}

/* ---- in step: a phase of one clip as the phase of another, foot by foot */
static int kes_marks(const OskAnimClip *c, u32 by, f32 m[2]) {
    static const char *const kFoot[3][2] = {{"SyncLeft", "SyncRight"}, {"SyncF_Left", "SyncB_Right"}, {"FootLeft", "FootRight"}};
    static u32 foot[3][2];
    if (!foot[2][1]) for (int k = 0; k < 6; k++) foot[k >> 1][k & 1] = osk_anim_name_hash(kFoot[k >> 1][k & 1]);
    if (!(c->duration > 0.f)) return 0;
    const OskAnimEvent *ev = (const OskAnimEvent *)(c->base + c->hdr->events_offset);
    for (u32 k = 0; k < 3; k++) {
        int has[2] = {0};
        for (u32 i = 0; (by >> k & 1) && i < c->hdr->event_count; i++)
            for (int s = 0; s < 2; s++) if (!has[s] && ev[i].hash == foot[k][s]) has[s] = 1, m[s] = ev[i].time / c->duration - floorf(ev[i].time / c->duration);
        if (!has[0] && !has[1]) continue;
        if (!has[0] || !has[1]) { /* one foot only: the other half a step on */
            const int s = has[0] ? 0 : 1;
            m[!s] = m[s] + (m[s] < 0.5f ? 0.5f : -0.5f);
        }
        return fabsf(m[0] - m[1]) > 0.02f ? 1 << k : 0;
    }
    return 0;
}
static f32 kes_frac(f32 v) { return v - floorf(v); }
static f32 kes_sync(const AnimSet *S, const OskAnimClip *from, const OskAnimClip *to, f32 ph) {
    f32 f[2], t[2];
    if (from == to || !from || !to || !S->kes || !S->kes->marks) return ph;
    const int by = kes_marks(from, S->kes->marks, f);
    if (!by || kes_marks(to, S->kes->marks, t) != by) return ph; /* (a left foot is only ever matched with a left foot) */
    const f32 d = kes_frac(f[1] - f[0]), x = kes_frac(ph - f[0]), g = kes_frac(t[1] - t[0]), q = g / d, r = (1.f - g) / (1.f - d);
    if (q > 3.f || q < 0.333f || r > 3.f || r < 0.333f) return kes_frac(ph + t[0] - f[0]); /* (marks that would have it rush through half its steps) */
    return kes_frac(x < d ? t[0] + x / d * kes_frac(t[1] - t[0]) : t[1] + (x - d) / (1.f - d) * kes_frac(t[0] - t[1]));
}

/* ---- which clips at which speed */
/* The rows for what it has in hand, to both sides of `x` (eighths clockwise from ahead); how much of the second. Kinds without
 * steps to the side have but one. */
static int kes_rows(const AnimSet *S, int arm, f32 x, KesRow *out[2], f32 *w) {
    KesSet *K = kes_set(S);
    x -= 8.f * floorf(x / 8.f);
    for (int go = 0; K && go < 3; go++) { /* a weapon it has no gait for: as it fights, as it walks about */
        const int want = go == 0 ? arm : go == 1 ? (S->set_flags & OSK_ASET_HUMAN ? KA_1H : KA_FIGHT) : KA_ANY;
        if (go && (want == arm || arm == KA_ANY || arm == KA_SNEAK)) continue;
        f32 lo = 9.f, hi = 9.f;
        out[0] = out[1] = NULL;
        for (u32 i = 0; i < K->rows; i++) {
            if (K->row[i].arm != want) continue;
            const f32 d = x - (f32)K->row[i].way, back = d < 0.f ? d + 8.f : d, on = back > 0.f ? 8.f - back : 0.f;
            if (back < lo) lo = back, out[0] = &K->row[i];
            if (on < hi) hi = on, out[1] = &K->row[i];
        }
        if (!out[0]) continue;
        *w = out[0] == out[1] || lo + hi <= 0.f ? 0.f : lo / (lo + hi);
        if (lo + hi > 2.01f) { /* (nothing between ahead and back) */
            if (*w > 0.5f) out[0] = out[1];
            out[1] = out[0], *w = 0.f;
        } else if (*w > 0.97f) out[0] = out[1], *w = 0.f;
        else if (*w < 0.03f) out[1] = out[0], *w = 0.f;
        return 1;
    }
    return 0;
}
/* It has steps for that way (55 degrees off at the most: no walking backwards to the side); -1 not read yet */
static int kes_steps(const Actor *a, const AnimSet *S, f32 x) {
    KesRow *r[2];
    f32 w;
    int read = 0;
    if (!kes_rows(S, kes_arm(a, S), x, r, &w)) return 0;
    const f32 o = fabsf(x - (f32)r[0]->way), off = o - 8.f * floorf(o / 8.f);
    if (w <= 0.f && fminf(off, 8.f - off) > 1.22f) return 0;
    for (u32 i = 0; i < r[0]->n; i++) read |= kes_want(S, r[0]->k[i].clip) != NULL;
    return read ? 1 : -1;
}
/* `beat`: steps, cycles of them a second. Between two clips that is what lies between, not how long they take: "8.2 at 0.1 times, 82
 * at once" is a foot that stands where it is put at any speed from the one to the other. */
typedef struct KesPace { const KesKnot *a, *b; f32 w, beat; } KesPace;
/* How fast its feet go there. The game looks up which mix of the clips gives the speed it wants (the graphs' "SpeedSampled"), so what counts
 * is what a clip covers, not the number it stands at; one that has no way in it (made on the spot) covers what its number says. */
static f32 kes_covers(const AnimSet *S, KesRow *r, KesKnot *k) {
    const OskAnimClip *c = kes_clip(S, k->clip);
    if (!(k->far > 0.f)) {
        f32 m[3] = {0}, yaw = 0.f;
        osk_anim_root_motion(c, &S->skel, 0.f, c->duration * 0.9999f, 0, m, &yaw);
        const KesKnot *own = k; /* (its number where it plays as it was made: a tenth of the pace is often written down as next to nothing) */
        for (u32 i = 0; i < r->n; i++) {
            const f32 d = fabsf(r->k[i].rate - 1.f) - fabsf(own->rate - 1.f);
            if (r->k[i].clip == k->clip && (d < -1e-3f || (d < 1e-3f && r->k[i].v > own->v))) own = &r->k[i];
        }
        const f32 way = sqrtf(m[0] * m[0] + m[1] * m[1]), says = own->v * c->duration / own->rate;
        k->far = way > 0.3f * says && way < 3.f * says ? way : fmaxf(says, 0.01f);
    }
    return k->far * k->rate / c->duration;
}
static int kes_chain(const AnimSet *S, KesRow *r, u32 from, u32 to, f32 v, KesPace *p) {
    const KesKnot *lo = NULL, *hi = NULL;
    f32 vl = 0.f, vh = 0.f;
    int gap = r->cut;
    for (u32 i = from; i < to; i++) {
        if (!kes_want(S, r->k[i].clip)) { gap = 1; continue; }
        const f32 e = kes_covers(S, r, &r->k[i]);
        if (e <= v) lo = &r->k[i], vl = e, hi = NULL;
        else if (!hi) hi = &r->k[i], vh = e;
    }
    if (!lo && !hi) return 0;
    const KesKnot *one = !lo ? hi : !hi ? lo : NULL;
    if (one) { /* outside: the last one goes on as it is, but for what is missing beyond it */
        const f32 e = lo ? vl : vh, k = gap && e > 0.f ? fminf(fmaxf(v / e, 0.1f), 3.f) : 1.f;
        p->a = p->b = one, p->w = 0.f, p->beat = one->rate * k / kes_clip(S, one->clip)->duration;
        return 1;
    }
    const f32 l = lo->rate / kes_clip(S, lo->clip)->duration, h = hi->rate / kes_clip(S, hi->clip)->duration;
    /* steps a second and the length of a step both go from the one to the other: where their product is v */
    const f32 qa = (h - l) * (hi->far - lo->far), qb = l * (hi->far - lo->far) + lo->far * (h - l), qc = vl - v, d = qb * qb - 4.f * qa * qc;
    f32 t = (v - vl) / (vh - vl);
    if (fabsf(qa) > 1e-4f && d >= 0.f) {
        const f32 q = sqrtf(d), t1 = (-qb + q) / (2.f * qa), t2 = (-qb - q) / (2.f * qa);
        t = t1 >= -1e-3f && t1 <= 1.001f ? t1 : t2 >= -1e-3f && t2 <= 1.001f ? t2 : t;
        t = clampf(t, 0.f, 1.f);
    }
    p->a = lo, p->b = hi, p->w = lo->clip == hi->clip ? 0.f : t, p->beat = l + (h - l) * t;
    return 1;
}
/* The pace of one row at `v`. The four-legged: the run is a state of its own, and `state` how far they are in it. */
static int kes_pace(const AnimSet *S, KesRow *r, f32 v, f32 state, KesPace *p) {
    const u32 mid = r->run ? r->run : r->n;
    const int ok = kes_chain(S, r, 0, mid, v, p);
    KesPace q;
    if (!r->run || !kes_chain(S, r, mid, r->n, v, &q)) return ok;
    const f32 run = ok ? kes_ease(state) : 1.f;
    if (run >= 1.f) *p = q;
    else if (run > 0.f) {
        p->a = p->w > 0.5f ? p->b : p->a, p->b = q.w > 0.5f ? q.b : q.a, p->w = p->a->clip == p->b->clip ? 0.f : run;
        p->beat += (q.beat - p->beat) * run;
    }
    return 1;
}
/* The pose and the clocks for `v` units/s (scale 1), going the way a->kg.dir. 0: its kind has no row, or nothing of it is read yet. */
static int kes_stride(Actor *a, const AnimSet *S, f32 v, f32 dt) {
    KesRow *r[2];
    KesPace p[2];
    f32 side;
    a->kg.on = 0;
    if (!kes_rows(S, kes_arm(a, S), a->kg.dir, r, &side)) return 0;
    if (r[0]->run) {
        const f32 edge = 0.5f * (r[0]->k[r[0]->run - 1].v + r[0]->k[r[0]->run].v) * (a->kg.run > 0.5f ? 0.94f : 1.06f), step = dt / KES_STATE_S;
        a->kg.run = v > edge ? fminf(a->kg.run + step, 1.f) : fmaxf(a->kg.run - step, 0.f);
    }
    if (side > 0.f) { /* two ways at once: what they cover together is shorter than either */
        const f32 c = cosf(0.78539816f * (f32)((r[1]->way - r[0]->way) & 7));
        v /= sqrtf(fmaxf((1.f - side) * (1.f - side) + side * side + 2.f * side * (1.f - side) * c, 0.25f));
    }
    const int first = kes_pace(S, r[0], v, a->kg.run, &p[0]);
    if (side > 0.f) {
        const int second = kes_pace(S, r[1], v, a->kg.run, &p[1]);
        if (!second) side = 0.f;
        else if (!first) p[0] = p[1], r[0] = r[1], side = 0.f;
        else p[0].beat += (p[1].beat - p[0].beat) * side;
        if (!first && !second) return 0;
    } else if (!first) return 0;
    if (!(p[0].beat > 0.f)) return 0;
    const KesPace *most = side > 0.5f ? &p[1] : &p[0];
    const KesKnot *m = most->w > 0.5f ? most->b : most->a;
    if (a->kg.m != m->clip) {
        a->phase = kes_sync(S, a->kg.was ? kes_clip(S, a->kg.m) : NULL, kes_clip(S, m->clip), a->phase);
        a->kg.m = m->clip;
    }
    f32 cycle = 1.f / p[0].beat;
    if (a->swim_w > 0.f) cycle += (S->swim[SW_FORWARD].clip.duration - cycle) * a->swim_w;
    a->kg.cycle = cycle;
    a->phase = kes_frac(a->phase + dt / cycle);
    a->t_walk = a->phase * S->clip[CLIP_WALK].duration;
    { /* into the bend */
        const f32 rate = dt > 1e-4f && a->kg.was ? wrap_pi(a->heading - a->kg.h) / dt : 0.f, to = m->lean > 0.f ? clampf(rate / m->lean, -1.f, 1.f) : 0.f;
        a->kg.lean = approach(a->kg.lean, to, dt * 6.f);
        for (int i = 0; i < 2; i++) { /* (each of the two has its own bend) */
            const KesKnot *k = i ? p[0].b : p[0].a;
            const s16 l = a->kg.lean < 0.f ? k->l : k->r;
            a->kg.l[i] = k->lean > 0.f && fabsf(a->kg.lean) > 0.05f && kes_want(S, l) ? l : KES_NONE;
        }
        a->kg.h = a->heading;
    }
    for (int i = 0; i < 2; i++) a->kg.c[i][0] = p[side > 0.f ? i : 0].a->clip, a->kg.c[i][1] = p[side > 0.f ? i : 0].b->clip, a->kg.w[i] = p[side > 0.f ? i : 0].w;
    a->kg.side = side;
    a->kg.sn = r[0]->arm == KA_SNEAK;
    a->kg.back = r[0]->way > 2 && r[0]->way < 6 && r[0] == r[1]; /* (with nothing between it and ahead: anim_job fades from one into the other) */
    a->kg.on = a->kg.was = 1;
    return 1;
}
static void kes_walks(Actor *a, const AnimSet *S, f32 v, f32 dt) {
    if (kes_stride(a, S, v, dt)) return;
    const f32 wd = S->clip[CLIP_WALK].duration, rd = S->have[CLIP_RUN] ? S->clip[CLIP_RUN].duration : wd, cycle = (wd + (rd - wd) * a->run_w) / speed_k(a);
    a->kg.cycle = cycle;
    a->phase = kes_frac(a->phase + (cycle > 0.f ? dt / cycle : 0.f));
    a->t_walk = a->phase * wd;
}

/* ---- setting off, going on, stopping */
/* `x`: the way, eighths clockwise from where it faces. `run` 0 a walk .. 1 a run, `k` how much of that (0: it stands); a->kg.rest what
 * is left of the way, a->kg.cap the most it may do (both 0: no matter). The speed it has then is a->kg.v (scale 1, without speed_k):
 * no more than its race gathers, or loses, in that time. */
static void kes_go(Actor *a, const AnimSet *S, f32 x, f32 run, f32 k, f32 dt) {
    const f32 size = (a->scale > 0.1f ? a->scale : 1.f) * speed_k(a);
    f32 vw, vr;
    if (a->kg.frame == G.frame + 1u) dt = 0.f; /* (another way tried in the same frame) */
    a->kg.frame = G.frame + 1u;
    kes_set(S);
    if (dt > 0.f && G.clock - a->kg.at > 2.f * dt + 0.05f) a->kg.v = a->walk_w > 0.f ? a->speed / size : 0.f; /* (something else moved it meanwhile) */
    a->kg.at = G.clock;
    if (a->walk_w <= 0.f) a->phase = 0.f, a->kg.was = 0, a->kg.v = a->kg.run = 0.f, a->kg.dir = x; /* from its first frame */
    {
        const f32 off = x - a->kg.dir - 8.f * floorf((x - a->kg.dir) / 8.f + 0.5f), step = 8.f * dt; /* (from one of the eight to the next in an eighth of a second) */
        a->kg.dir += clampf(off, -step, step);
        a->kg.dir -= 8.f * floorf(a->kg.dir / 8.f);
    }
    kes_speeds(a, S, a->kg.dir, &vw, &vr);
    const KesMove *m = kes_moves(a, S);
    const f32 up = vr / (m ? m->up : 1.f), down = vr / (m ? m->down : 1.f);
    f32 want = (vw + (vr - vw) * clampf(run, 0.f, 1.f)) * clampf(k, 0.f, 1.f), brake = k < 1.f ? fmaxf(down, 1.5f * vr) : down; /* (a corner, no way on: at once) */
    if (a->swim_w > 0.f && kSwims[S->swims - 1].run > 0.f) want = fminf(want, kSwims[S->swims - 1].run);
    if (a->kg.rest > 0.f) want = fminf(want, sqrtf(2.f * down * a->kg.rest / size + 0.25f * vw * vw)); /* (there at half a walk) */
    if (a->kg.cap > 0.f && a->kg.cap < want * size) want = a->kg.cap / size, brake = 4.f * vr;
    a->kg.rest = a->kg.cap = 0.f;
    if (want >= a->kg.v) a->kg.v = fminf(a->kg.v + up * dt, want);
    else a->kg.v = fmaxf(a->kg.v - brake * dt, want);
    if (want > 0.f) a->walk_w = fminf(a->walk_w + dt / (m ? m->go : 0.2f), 1.f);
    else if (a->kg.v <= vw) a->walk_w = fmaxf(a->walk_w - dt / (m ? m->stop : 0.3f), 0.f);
    if (a->walk_w <= 0.f) a->kg.v = 0.f;
    a->run_w = vr > vw * 1.02f ? clampf((a->kg.v - vw) / (vr - vw), 0.f, 1.f) : 0.f;
    if (a->walk_w <= 0.f) { a->kg.on = a->kg.was = 0; return; }
    kes_walks(a, S, a->kg.v * speed_k(a), dt);
}
/* It stands, at once: the step it is in gives way. */
static void kes_stand(Actor *a, f32 dt) {
    const AnimSet *S = &G.sets[a->set];
    if (S->set_flags & OSK_ASET_DRAGON) { a->walk_w = approach(a->walk_w, 0.f, dt * 6.f); return; }
    const KesMove *m = kes_moves(a, S);
    if (a->walk_w > 0.f && a->kg.cycle > 0.f) a->phase = kes_frac(a->phase + dt / a->kg.cycle);
    a->walk_w = fmaxf(a->walk_w - dt / (m ? m->stop : 0.3f), 0.f);
    a->kg.v = 0.f, a->kg.at = G.clock;
    if (a->walk_w <= 0.f) a->kg.on = a->kg.was = 0;
}
/* Somebody else has moved it (a horse before its cart): the steps to that. */
static void kes_follow(Actor *a, const AnimSet *S, f32 dt) {
    const f32 v = a->speed / (a->scale > 0.1f ? a->scale : 1.f);
    const int goes = !a->q_still && v > 4.f;
    f32 vw, vr;
    kes_set(S), kes_speeds(a, S, 0.f, &vw, &vr);
    if (goes && a->walk_w <= 0.f) a->phase = 0.f, a->kg.was = 0;
    a->walk_w = goes ? fminf(a->walk_w + dt / 0.2f, 1.f) : fmaxf(a->walk_w - dt / 0.3f, 0.f);
    a->run_w = vr > vw * 1.02f ? clampf((v - vw) / (vr - vw), 0.f, 1.f) : 0.f;
    a->kg.v = v, a->kg.at = G.clock, a->kg.dir = 0.f;
    if (a->walk_w <= 0.f) { a->kg.on = a->kg.was = 0; return; }
    kes_walks(a, S, v, dt);
}
/* One step along (ux, uy), its eyes on its target. 1 done, 0 something is in the way, -1 it has no steps for that. */
static int gait_go(Actor *a, const AnimSet *S, const OskCollisionWorld *col, f32 ux, f32 uy, f32 dt) {
    cs_face(a, a->combat_target[0], a->combat_target[1], 5.f, dt);
    const f32 x = wrap_pi(atan2f(ux, uy) - a->heading) / 0.78539816f;
    const int has = kes_steps(a, S, x);
    if (!has) return -1;
    if (has < 0) { kes_stand(a, dt); a->speed = 0.f; return 1; }
    kes_go(a, S, x, 0.f, 1.f, dt);
    return cs_step(a, col, ux, uy, a->kg.v * a->scale, dt);
}
/* What is left of its way, `d` to the next point of it, less `near` */
static f32 kes_way_left(const Actor *a, f32 d, f32 near) {
    f32 l = d - near;
    for (u32 i = a->path_i; i + 1u < a->path_n && l < 1200.f; i++) l += hypotf(a->path[i + 1][0] - a->path[i][0], a->path[i + 1][1] - a->path[i][1]);
    return l > 1.f ? l : 1.f;
}

/* Its nose in a wall, as it walks: a stroll ends there; who has somewhere to be gets by after a moment. 1: let it. */
static int kes_nosed(Actor *a, f32 dt) {
    if (a->speed <= 1.f || a->combat_reach > 0.f) return 0;
    if (G.clock < a->kg.nose_by && G.clock > a->kg.nose_by - 2.f) return 1;
    if (G.clock - a->kg.nose_at > 2.f * dt + 0.05f || G.clock < a->kg.nose_at) a->kg.nose = 0.f;
    a->kg.nose_at = G.clock, a->kg.nose += dt;
    if (a->kg.nose < 0.8f) return 0;
    a->kg.nose = 0.f;
    if (a->mode == MODE_WALK && a->furn_state == FS_NONE) {
        a->mode = MODE_IDLE, a->path_n = 0, a->timer = 2.f + 4.f * rng_f(&a->rng);
        return 0;
    }
    a->kg.nose_by = G.clock + 1.5f;
    return 1;
}

/* ---- the poses */
static int kes_moving(const Actor *a, const AnimSet *S) {
    if (!a->kg.on || !kes_clip(S, a->kg.m)) return 0;
    for (int i = 0; i < 2; i++) if (!kes_clip(S, a->kg.c[i][0]) || !kes_clip(S, a->kg.c[i][1])) return 0;
    return 1;
}
static f32 kes_phase(const Actor *a, const AnimSet *S, const OskAnimClip *c) { return a->kg.on ? kes_sync(S, kes_clip(S, a->kg.m), c, a->phase) : a->phase; }
static void kes_gait_pose(const Actor *a, const AnimSet *S, OskAnimPose *out, OskAnimPose *tmp) {
    const f32 lean = clampf((fabsf(a->kg.lean) - 0.05f) / 0.95f, 0.f, 1.f);
    f32 has = 0.f; /* what has gone into it */
    for (int i = 0; i < 4; i++) {
        const f32 row = i < 2 ? 1.f - a->kg.side : a->kg.side, w = row * (i & 1 ? a->kg.w[i >> 1] : 1.f - a->kg.w[i >> 1]);
        if (w < 0.001f) continue;
        const OskAnimClip *two[2] = {kes_clip(S, a->kg.c[i >> 1][i & 1]), kes_clip(S, a->kg.l[i & 1])};
        for (int k = 0; k < 2; k++) {
            const f32 part = two[1] ? w * (k ? lean : 1.f - lean) : k ? 0.f : w;
            if (part < 0.001f) continue;
            OskAnimPose *to = has > 0.f ? tmp : out;
            osk_anim_pose_bind(&S->skel, to);
            pose_sample(a, S, two[k], kes_phase(a, S, two[k]) * two[k]->duration, to);
            has += part;
            if (to == tmp) osk_anim_blend(out, out, tmp, part / has, S->skel.bone_count);
        }
    }
}
/* its gait upright; under a crouch that is nearly down only as good as it shows */
static void kes_walk_pose(const Actor *a, const AnimSet *S, OskAnimPose *out, OskAnimPose *tmp) {
    if (!a->kg.sn) { kes_gait_pose(a, S, out, tmp); return; }
    const OskAnimClip *c = &S->clip[a->run_w > 0.5f && S->have[CLIP_RUN] ? CLIP_RUN : CLIP_WALK];
    osk_anim_pose_bind(&S->skel, out);
    pose_sample(a, S, c, kes_phase(a, S, c) * c->duration, out);
}

/* ---- turning on the spot */
static f32 kes_turn_w(const Actor *a) {
    const f32 in = a->kg.tt / KES_FADE_S, out = a->kg.tp ? 1.f - a->kg.tx / KES_FADE_S : 1.f;
    return kes_ease(in < out ? in : out);
}
static const OskAnimClip *kes_turn_clip(const Actor *a, const AnimSet *S) { return a->kg.tc && S->kes && S->kes->turn[a->kg.tc - 1].ok ? &S->kes->turn[a->kg.tc - 1].clip : NULL; }
/* A turn by `dh` (+ to its right) from standing: an eighth or more has steps of its own, half a turn others. `walk`: and off. */
/* walk: 0 on the spot, 1 stepping off (some 60 units: only with more way than that before him), 2 on the spot before he sets out */
static int kes_turn_start(Actor *a, const AnimSet *S, f32 dh, int walk) {
    KesSet *K = kes_set(S);
    if (!K || a->kg.tc || fabsf(dh) < 0.7854f || a->walk_w > 0.2f || a->swim_w > 0.f || kes_arm(a, S) != KA_ANY || a->sneak_w > 0.f || a->q_tied || (walk && a->blocked_t > 0.f)) return 0;
    const int i = (walk == 1 && K->turn[4].key ? 4 : 0) + (dh > 0.f ? 2 : 0) + (fabsf(dh) > 2.356f);
    FurnClip *c = &K->turn[i];
    if (!lazy_clip((AnimSet *)S, c)) return 0; /* (there is none, or it is being read: it shuffles round) */
    if (K->turn_end[i] <= 0.f) {
        const u32 h[2] = {osk_anim_name_hash("TurnInPlaceEnd"), osk_anim_name_hash("TurnToWalkEnd")};
        const OskAnimEvent *ev = (const OskAnimEvent *)(c->clip.base + c->clip.hdr->events_offset);
        f32 p[3], y0 = 0.f, y1 = 0.f, end = c->clip.duration;
        for (u32 e = 0; e < c->clip.hdr->event_count; e++) if ((ev[e].hash == h[0] || ev[e].hash == h[1]) && ev[e].time > 0.3f) end = fminf(end, ev[e].time);
        osk_anim_root_motion(&c->clip, &S->skel, 0.f, 0.5f * end, 0, p, &y0);
        osk_anim_root_motion(&c->clip, &S->skel, 0.5f * end, 0.499f * end, 0, p, &y1);
        K->turn_end[i] = end, K->turn_yaw[i] = y0 + y1;
    }
    if (fabsf(K->turn_yaw[i]) < 0.5f) return 0;
    a->kg.tc = (u8)(i + 1), a->kg.tp = 0, a->kg.tt = a->kg.tx = a->kg.ty = 0.f;
    a->kg.th = a->heading, a->kg.td = dh, a->kg.ts = G.clock, a->kg.tf = G.frame;
    a->turn_v = 0.f;
    return 1;
}
/* On with it. 0: it is round, and goes on with what it was at. */
static int kes_turn_step(Actor *a, const AnimSet *S, const OskCollisionWorld *col, f32 dt) {
    if (a->kg.tf == G.frame) return !a->kg.tp;
    const KesSet *K = S->kes;
    const OskAnimClip *c = kes_turn_clip(a, S);
    a->kg.tf = G.frame, a->kg.ts = G.clock;
    if (!c) { a->kg.tc = 0; return 0; }
    const int i = a->kg.tc - 1;
    const f32 end = K->turn_end[i], yaw = K->turn_yaw[i];
    f32 p[3], y = 0.f, w[2];
    osk_anim_root_motion(c, &S->skel, a->kg.tt, fminf(dt, end - a->kg.tt), 0, p, &y);
    a->kg.ty += y, a->kg.tt += dt;
    const int done = a->kg.tt >= end;
    a->heading = wrap_pi(a->kg.th + (done ? a->kg.td : a->kg.td * a->kg.ty / yaw));
    local_to_world(wrap_pi(a->kg.th + 0.5f * (a->kg.td + yaw)), p[0] * a->scale, p[1] * a->scale, w);
    const f32 l = hypotf(w[0], w[1]);
    a->speed = 0.f;
    if (l > 1e-3f && dt > 1e-4f) cs_step(a, col, w[0] / l, w[1] / l, l / (dt * speed_k(a)), dt);
    if (!done) return 1;
    a->kg.tp = 1, a->kg.tx = 0.f;
    if (i >= 4) { /* into the first step of a walk */
        f32 vr;
        kes_speeds(a, S, 0.f, &a->kg.v, &vr);
        a->walk_w = 1.f, a->run_w = a->phase = a->kg.run = a->kg.dir = 0.f, a->kg.was = 0, a->kg.at = G.clock;
        a->speed = a->kg.v * a->scale * speed_k(a);
    }
    return 0;
}
/* Standing, on towards a heading `dh` off: the weight of the shuffling steps (turn_by). */
static f32 kes_turn_to(Actor *a, const AnimSet *S, f32 dh, f32 dt) {
    if (a->kg.tc && a->kg.tp && fabsf(dh) >= 0.7854f) return 0.f; /* (out of the last turn first) */
    return kes_turn_start(a, S, dh, 0) ? 0.f : turn_by(a, dh, kes_turn(a, S), dt);
}
/* Every frame: a turn that is over, or that nobody goes on with, gives way; so does the shuffle of one who fights. */
static void kes_turn_tick(Actor *a, f32 dt) {
    if (a->kg.tc) {
        if (!a->kg.tp && G.clock - a->kg.ts > 2.f * dt + 0.05f) a->kg.tp = 1, a->kg.tx = 0.f;
        if (a->kg.tp) {
            a->kg.tt += dt, a->kg.tx += dt;
            if (a->kg.tx >= KES_FADE_S) a->kg.tc = 0;
        }
    }
    if (a->kg.spin && G.frame - a->kg.spin > 1u) {
        a->turn_w = approach(a->turn_w, 0.f, dt * 6.f);
        if (a->turn_w < 0.01f) a->turn_w = 0.f, a->kg.spin = 0;
    }
}
static void kes_turn_pose(const Actor *a, const AnimSet *S, OskAnimPose *pa, OskAnimPose *pb) {
    const OskAnimClip *c = kes_turn_clip(a, S);
    const f32 w = c ? kes_turn_w(a) : 0.f;
    if (w <= 0.f) return;
    osk_anim_pose_bind(&S->skel, pb);
    pose_sample(a, S, c, osk_anim_time(c, a->kg.tt, 0), pb);
    osk_anim_blend(pa, pa, pb, w, S->skel.bone_count);
}
/* One who fights has turned by `step`: its feet go with it. */
static void kes_spin(Actor *a, f32 step, f32 dt) {
    const AnimSet *S = &G.sets[a->set];
    if ((S->set_flags & OSK_ASET_DRAGON) || dt < 1e-4f || !(S->have[CLIP_TURN_L] || S->have[CLIP_TURN_R])) return;
    const f32 v = step / dt, k = fabsf(v) > 0.3f && a->walk_w < 0.4f ? fminf(fabsf(v), 1.f) : 0.f;
    if (k > 0.f) a->turn_dir = v > 0.f ? 1.f : -1.f;
    a->turn_w = approach(a->turn_w, k, dt * 6.f), a->kg.spin = G.frame ? G.frame : 1u;
    if (a->turn_w < 0.01f && k == 0.f) { a->turn_w = 0.f; return; }
    const OskAnimClip *tc = (a->turn_dir < 0.f ? S->have[CLIP_TURN_L] : !S->have[CLIP_TURN_R]) ? &S->clip[CLIP_TURN_L] : &S->clip[CLIP_TURN_R];
    a->t_turn = osk_anim_time(tc, a->t_turn + dt * (S->turn_clip_rate > 0.f ? fmaxf(fabsf(v), 0.8f) / S->turn_clip_rate : 1.f), 1);
}

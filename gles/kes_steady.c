/* Sixty pictures a second, and steadily: what the limit 60 in the menu means (kes_quality.h).
 *
 * With the other limits something is left out when pictures have come late for a while (kes_smooth.c). At 60 every late picture is seen as
 * a jerk, and there is little time to spare. So here nobody waits for that: how long the graphics chip, the thread that talks to its
 * driver and the game's own were busy with the last few pictures is known, and each has to stay clear of a picture's turn.
 *
 * The chip: a ladder, from the whole picture down to half its width and height, with simpler shapes and small things left out (give) on
 * the way, and without smooth edges in the end. Some views are dear for their pixels, others for their corners, where a smaller picture
 * saves nothing: so the two take turns. What a rung saves is roughly known (cost), so the first step goes straight to the one that fits.
 * Back up it goes one by one, when there would have been room for a while; what goes wrong soon after waits twice as long the next time.
 *
 * The driver: what a draw costs differs by ten times between handhelds, and is measured here. The engine is told how many of them
 * there is time for, and leaves out the smallest and farthest things before it draws (kes_steady_gov), not after it was too much.
 *
 * Where all of that is not enough there are 40 until it is, which looks better than something between 45 and 60. */
#include "kes.h"
#include "kes_quality.h"

#include <stdio.h>
#include <string.h>

#define CHIP 0.875f  /* of a picture's turn */
#define ROOM 0.80f   /* and with the next rung up */
static float chip_most(void) { static int own = -1; if (own < 0) own = kes_env("KES_FILL", 0); return own ? (float)own / 100.f : CHIP; } /* KES_FILL: percent */
static float chip_room(void) { return chip_most() - (CHIP - ROOM); }
#define DRIVER 0.80f /* the processor is shared with others */
#define GIVES 4
/* Where the chip says itself when it is done (gxm_gles.c): so much earlier than it has to be, in 9 of 10 pictures, and the next rung up is tried;
 * less, in the last few or because pictures came late by it, and it is left again, mostly before one is seen to be late. Microseconds. */
#define SPARE 6000
#define PLENTY 11000 /* two rungs at once, and sooner */
#define SHORT 1500
#define AGAIN 6000000u /* a try that was too much costs little here: not longer than this until the next */
#define WAIT 1500000u
#define WAIT_MOST 48000000u
#define SOON 5000000u
#define RETRY 20000000u
#define EASY 11500.f /* microseconds of a picture, of 16667 */

static float s_give;          /* 0 .. 1 */
static float s_coarse = 1.f;  /* see kes_coarse */
static int s_draws;           /* so many at most, 0: as many as there are */
static float s_kept;          /* and so many there were (the engine's render thread) */
static float s_fixed, s_px;    /* (for the log) */
static unsigned s_kinds[10];
unsigned *kes_kinds;
static void kinds_say(void) { /* once a picture (the engine's render thread): those with far more than there is time for */
    static unsigned sum[10], n;
    static u64 from;
    if (!kes_kinds) { static int asked; if (!asked++ && kes_env("KES_STATS", 0) > 0) kes_kinds = s_kinds; return; }
    unsigned all = 0;
    for (int i = 1; i < 9; i++) all += s_kinds[i];
    if (s_draws && all > (unsigned)s_draws * 5u / 4u) { n++; for (int i = 0; i < 10; i++) sum[i] += s_kinds[i]; }
    memset(s_kinds, 0, sizeof s_kinds);
    const u64 now = kes_time_us();
    if (now - from < 2000000u) return;
    from = now;
    if (n) printf("kes: too many: %u pictures; of one: left out %u, far and large %u, far and twice as large %u, distant land %u, people %u, see-through %u, ground %u, near %u, other %u, outside %u\n", n,
                  sum[0] / n, sum[1] / n, sum[2] / n, sum[3] / n, sum[4] / n, sum[5] / n, sum[6] / n, sum[7] / n, sum[8] / n, sum[9] / n);
    memset(sum, 0, sizeof sum), n = 0;
}

int kes_steady(void) { return kes_cap() == 60 && !kes_fps_mode(); }
float kes_give(void) {
    static int own = -1;
    if (own < 0) own = kes_env("KES_GIVE", 0);
    return own > 0 ? (float)own / 100.f : __atomic_load_n((int *)&s_give, __ATOMIC_RELAXED) ? s_give : 0.f;
}
/* How much farther off a mesh may be from its own shape, in the engine's pixels: as many real ones with fewer of them on the screen. */
float kes_coarse(void) { return s_coarse * (1.f + 1.5f * kes_give()); }
void kes_coarse_by(int size) { s_coarse = size < 100 && size > 0 ? 100.f / (float)size : 1.f; }
float kes_caster_least(void) {
    static int own = -1;
    if (own < 0) own = kes_env("KES_CASTER", 0);
    return own > 0 ? (float)own / 100.f : 1.f;
}
/* The distant land half as far off again, all the time and not by what there is time for: the mountains would change their shape. In the same pictures
 * 1 % of the pixels differ, and it saves the chip 0.4 ms of 16.7. */
float kes_far_land(float px) { return kes_steady() ? 1.5f * px : px; }
int kes_steady_draws(void) {
    static int own = -1;
    if (own < 0) own = kes_env("KES_DRAWS", 0); /* (for measuring: always so many) */
    return !kes_steady() ? 0 : own ? own : s_draws;
}
void kes_steady_kept(unsigned draws, unsigned fixed, float px) {
    s_kept += ((float)draws - s_kept) * (s_kept > 0.f ? 0.15f : 1.f);
    s_fixed += ((float)fixed - s_fixed) * 0.15f, s_px += (px - s_px) * 0.15f;
    kinds_say();
}

static int s_sizes; /* so many there are */
static int s_room;
int kes_steady_room(void) { return s_room; }
static int s_edges; /* smooth edges are given up as well */
static struct Rung { int size, smooth, give; } s_rung[16];
static int s_rungs;
static void rung_put(int size, int smooth, int give) { if (s_rungs < 16) s_rung[s_rungs++] = (struct Rung){size, smooth, give}; }
static void ladder(void) { /* 100, 80, 70, 70 half simple, 64, 57, 57 simple, 50, 50 with plain edges; or what of it may be had */
    int give = 0;
    s_rungs = 0;
    for (int i = 0; i < s_sizes; i++) {
        const int size = kes_size((u32)i), last = i == s_sizes - 1;
        rung_put(size, 1, give);
        if (!give && (size <= 70 || last)) rung_put(size, 1, give = GIVES / 2);
        else if (give == GIVES / 2 && i == s_sizes - 2) rung_put(size, 1, give = GIVES);
        if (last && give < GIVES) rung_put(size, 1, give = GIVES);
    }
    if (s_edges) rung_put(kes_size((u32)(s_sizes - 1)), 0, GIVES);
}
static int last_rung(void) { return s_rungs - 1; }
static KesLook look_of(int at) { return (KesLook){.smooth = s_rung[at].smooth, .size = s_rung[at].size, .less = s_rung[at].give}; }
static float cost(int at) { /* against the whole picture */
    const KesLook l = look_of(at);
    const float k = (float)l.size / 100.f;
    return (0.6f + 0.4f * k * k) * (s_edges && l.smooth ? 1.08f : 1.f) * (l.less > 0 ? 1.f - 0.06f * (float)l.less : 1.f);
}

/* once a picture. busy: microseconds the chip, the drawing thread itself and the game were at work with it; clock: the chip's, a share of the highest it can have now */
KesLook kes_steady_look(const float busy[3], float clock, int late, int edges, int gap, u64 now) {
    static int at, n, skip, level = -1, slow, before; /* before: the rung at 60, while there are 40 */
    static float chip, draw, game;
    static u64 calm, tried, from, down;
    static u32 wait = WAIT, retry = RETRY, pictures;
    static u64 up; /* 60 are on trial since then */
    const float turn = 1e6f / (float)kes_fps();
    if (level != kes_level() || s_edges != edges || s_rung[0].size != kes_size(0)) { /* another ladder */
        level = kes_level(), s_edges = edges, at = 0, n = 0;
        for (s_sizes = 0; kes_size((u32)s_sizes); s_sizes++) {}
        if (!s_sizes) s_sizes = 1;
        ladder(), before = 0;
        while (at < last_rung() && s_rung[at].size > 70) at++; /* most handhelds need it */
    }
    KesLook l;
    if (gap) n = 0, skip = 4, calm = 0, wait = WAIT, from = now, pictures = 0, slow = 0;
    if (skip) skip--;
    else {
        const float k = ++n < 10 ? 1.f / (float)n : 0.1f;
        chip += (busy[0] * clock - chip) * k, draw += (busy[1] - draw) * k, game += (busy[2] - game) * k;
    }
    int to = at, spare = 0, lately = 0, missed = 0, all = 0, few_missed = 0;
    const int few = kes_chip_spare(12, &spare, &lately, &few_missed), told = few && kes_chip_spare(48, &spare, &all, &missed);
    if (few && n >= 8 && at < last_rung() && (few_missed > 1 || lately < SHORT)) {
        to += few_missed > 3 && at + 1 < last_rung() ? 2 : 1;
        if (tried && now - tried < SOON) wait = wait < AGAIN ? wait * 2u : AGAIN;
    } else if (few) {
        if (!told || at == 0 || spare < SPARE || missed) calm = 0;
        else if (!calm) calm = now;
        else if (now - calm > (spare >= PLENTY ? wait / 2u : wait < AGAIN ? wait : AGAIN)) to -= spare >= PLENTY && at > 1 ? 2 : 1, tried = now;
    } else if (n >= 8 && chip > turn * chip_most() && at < last_rung()) {
        while (to < last_rung() && chip * cost(to) / cost(at) > turn * (chip_room() + 0.03f)) to++;
        if (tried && now - tried < SOON) wait = wait < WAIT_MOST ? wait * 2u : WAIT_MOST;
    } else if (n >= 8 && at > 0 && chip * cost(at - 1) / cost(at) < turn * chip_room()) {
        if (!calm) calm = now;
        if (now - calm > wait) to--, tried = now;
    } else if (n >= 8) calm = 0;
    if (tried && now - tried > 4u * SOON) tried = 0, wait = WAIT;
    if (to != at || gap) kes_chip_forget();
    if (to != at) at = to, n = 0, skip = 3, calm = 0; /* three are on their way as it was */

    /* room for what is not in the ladder (the glow) */
    static u64 roomy;
    if (at > 0 || gap || kes_fps() != 60) roomy = 0, s_room = 0;
    else if (n >= 8 && chip > turn * (s_room ? chip_most() - 0.02f : chip_room() - 0.1f)) roomy = now, s_room = 0;
    else if (n >= 8 && !roomy) roomy = now;
    else if (roomy && now - roomy > 4000000u) s_room = 1;

    static u64 lit;
    if (now - lit > 1500000u) lit = now, kes_light_room(s_room ? 1 : at > last_rung() / 2 ? -1 : 0);

    /* the driver */
    if (n >= 8 && s_kept > 0.f) {
        const float fit = s_kept * turn * DRIVER / (draw > 1.f ? draw : 1.f);
        if (s_draws || draw > turn * DRIVER) s_draws = fit > 4000.f ? 4000 : fit < 60.f ? 60 : (int)fit;
        if (s_draws > (int)(s_kept * 1.6f) && draw < turn * DRIVER * 0.6f) s_draws = 0;
    }
    l = look_of(at);
    const float give = l.less > 0 ? (float)l.less / (float)GIVES : 0.f;
    s_give = give, l.less = 0, l.hold = 1, l.fps = 0;
    kes_coarse_by(l.size);

    /* does it come out right? */
    pictures++;
    if (now - from >= 2000000u) {
        const float fps = (float)pictures * 1e6f / (float)(now - from);
        if (kes_env("KES_STATS", 0) > 0)
            printf("kes: steady at %d: %.1f, rung %d of %d (%d %%%s, give %.2f); a picture: the chip %.1f ms at %.0f %% clock (%.1f to spare, %d late), drawing %.1f (%d draws, at most %d, %d fixed, %.0f px), the game %.1f\n", kes_fps(), (double)fps, at, last_rung(), l.size, l.smooth ? ", smooth" : "",
                   (double)give, (double)(chip / 1e3f), (double)(clock * 100.f), (double)(told ? (float)spare / 1e3f : -1.f), missed, (double)(draw / 1e3f), (int)s_kept, s_draws, (int)s_fixed, (double)s_px, (double)(game / 1e3f));
        from = now, pictures = 0;
        if (kes_fps() == 60) {
            slow = fps < 54.f && (at == last_rung() || draw > turn * 0.95f || game > turn * 0.95f) ? slow + 1 : 0;
            /* three times in a row; a try that has just begun and does not hold: twice */
            if (slow >= (up && now - up < 10000000u ? 2 : 3)) l.fps = 40, slow = 0, retry = down && now - down < 3u * retry ? (retry < 120000000u ? retry * 2u : retry) : RETRY, down = now, before = at;
        } else if (now - down > retry && chip * cost(last_rung()) / cost(at) < 1e6f / 60.f * chip_most() && game < 15500.f) {
            /* of the draws there are now, hardly more than what always has to be drawn can be left out */
            float least = s_kept > 0.f ? 1.5f * s_fixed / s_kept : 1.f;
            least = least < 0.5f ? 0.5f : least > 1.f ? 1.f : least;
            if (draw * least < 15000.f || now - down > 6u * (u64)retry) l.fps = 60, at = before > at ? before : at;
        }
        /* a light place after a heavy one: no need to wait, and nothing to give up */
        static int easy;
        easy = kes_fps() != 60 && !l.fps && draw < EASY && game < EASY && chip < EASY ? easy + 1 : 0;
        if (easy >= 2) l.fps = 60, easy = 0;
        if (l.fps) n = 0, skip = 3, calm = 0, s_draws = 0, up = l.fps == 60 ? now : 0;
    }
    if (gap && kes_fps() != 60) l.fps = 60;
    (void)late;
    return l;
}
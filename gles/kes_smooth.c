/* What is there time for? Two things can be had for less of the graphics chip's time: the world drawn with fewer pixels and made
 * larger (70 % of the width and height save two to three milliseconds a picture on a Mali-G31), and edges that are not smooth (four
 * samples a pixel: one and a half to two). Fewer pixels are hardly seen on screens as small as these, jagged edges are. So where the
 * chip does not keep up, one after the other: the world at 80 %, tiny things in the distance left out, the world at 70 %, larger
 * things left out, the world at 64 %, and last of all the smooth edges. Where there is time it all comes back, the other way round.
 *
 * Too much is when pictures come late (late_note, gxm_gles.c) and the chip is busy. How busy says little about how much more fits in:
 * with a turn to keep, a picture's triangles and its pixels are worked on one after the other, with more to do the next one's
 * triangles overlap with them, so the time measured comes near the whole turn long before pictures are late. So things come back on
 * trial, and wait twice as long after each time that went wrong. The time is that at the chip's highest clock: with little to do it
 * runs slower.
 *
 * And where nothing is left to give and there still are fewer than 34 pictures a second, now one refresh late and now two, there are 30,
 * always two refreshes each, which looks smoother. 40 have another try right here (Helgen's keep is one place: what was too much before
 * its door stayed at 30 behind it to the end): after some seconds in which the chip, the drawing and the game itself each had time for
 * it, or after a minute or with the next place that is loaded if only the last two had. For the chip's time does not say no: at 30 it
 * fills the longer turn, 31 to 33 ms with what took 25 at 40. What went wrong within a minute waits twice as long the next time.
 *
 * Other handhelds are faster. Where the chip, the drawing and the game would each be done in time for 60 pictures with nothing left out,
 * there are 60, until something has to be given for them: then 40 again, and the next try waits longer. And where the screen has more
 * pixels than the engine's picture (960x544 at most) and the chip has the time, the world is drawn as large as the screen (kes_over).
 *
 * That is the middle of the slider Graphics Quality. Below it the world never gets as large, above it does not become as small, and
 * edges are never or always smooth at its ends (kes_quality.c). Without a limit of the pictures' number this aims at 40 as well: it is
 * the picture of the limit 40 or a little less, and what time is left goes into more of them. */
#include "kes.h"
#include "kes_hooks.h"
#include "kes_quality.h"
#include "kes_vsync.h"

#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* of a picture's turn */
#define BUSY 0.88f  /* below, it is not the chip that is late */
#define MORE 0.975f /* up to here things that were left out come back */
#define ROOM 0.985f /* up to here the smooth edges are tried again */
#define SIZE 0.92f  /* and up to here a larger world */
#define TINY 16.f   /* pixels */
#define WAIT 4000000u
#define WAIT_MOST 64000000u /* each time they turned out to be too much soon after, it waits twice as long */

static int s_clock = -1, s_limit = -1;
static float s_top;

static void clock_open(void) {
    DIR *d = opendir("/sys/class/devfreq");
    const struct dirent *e;
    while (d && s_clock < 0 && (e = readdir(d))) {
        if (!strstr(e->d_name, "gpu") && !strstr(e->d_name, "mali")) continue;
        char path[400], text[512];
        snprintf(path, sizeof path, "/sys/class/devfreq/%s/available_frequencies", e->d_name);
        FILE *f = fopen(path, "r");
        if (f && fgets(text, sizeof text, f))
            for (char *p = text, *q;; p = q) {
                const double v = strtod(p, &q);
                if (q == p) break;
                if (v > s_top) s_top = (float)v;
            }
        if (f) fclose(f);
        snprintf(path, sizeof path, "/sys/class/devfreq/%s/cur_freq", e->d_name);
        if (s_top > 0.f) s_clock = open(path, O_RDONLY | O_CLOEXEC);
        snprintf(path, sizeof path, "/sys/class/devfreq/%s/max_freq", e->d_name);
        s_limit = open(path, O_RDONLY | O_CLOEXEC);
    }
    if (d) closedir(d);
}
static float s_share = 1.f;
float kes_clock_share(void) { return s_share; }
static float clock_share(void) { /* of the highest one there can be now (a warm chip may not go as far); 1 where nobody says */
    char text[32];
    static float most;
    static u32 asked;
    if (asked++ % 16u == 0) {
        const ssize_t n = s_limit < 0 ? 0 : pread(s_limit, text, sizeof text - 1, 0);
        text[n > 0 ? n : 0] = 0;
        most = (float)atof(text);
        if (!(most > 0.05f * s_top && most < s_top)) most = s_top;
    }
    const ssize_t n = s_clock < 0 ? 0 : pread(s_clock, text, sizeof text - 1, 0);
    if (n <= 0) return 1.f;
    text[n] = 0;
    const float k = (float)atof(text) / most;
    return s_share = k > 0.05f && k < 1.f ? k : 1.f;
}

static int sixty(void) { /* does the screen take 60 evenly? 60, 120 and 180 Hz do, 90 and 144 do not */
    const float n = 1e6f / 60.f / kes_vsync_every(), near = floorf(n + 0.5f);
    return near >= 1.f && fabsf(n - near) < 0.05f * near;
}

#define SLOW 34.f
#define FITS 21000.f /* microseconds of the 25000 a picture has at 40 */
#define PLACE 60000000u
#define ROOMY 8000000u
#define PROVED 60000000u
#define FAST 13000.f /* of the 16667 at 60 */
#define QUICK 10000000u
/* once a picture; spent: nothing is left to leave out; full: nothing is left out; work: microseconds the chip, the drawing and the game were busy with one.
 * Returns the pace there should be, 0: as it is. */
static int pace(u64 now, int gap, int spent, int full, const float work[3]) {
    static int bad;
    static u32 n, out;
    static float sum[3];
    static u64 from, down, up, wait = PLACE, again = ROOMY; /* up: 40 are on trial since then */
    static u64 calm, roomy; /* since when there is time for them: the processor, and the chip as well */
    static u32 less;
    static int bad60;
    static u64 quick, up60, down60, wait60 = QUICK;
    if (kes_cap() != KES_CAP_AUTO || kes_fps_mode()) return 0;
    if (gap) {
        n = out = less = 0, bad = bad60 = 0, from = now, calm = roomy = quick = 0, sum[0] = sum[1] = sum[2] = 0.f;
        if (kes_fps() != 30 || now - down < wait) return 0;
        if (wait < 480000000u) wait *= 2u;
        up = now;
        return 40;
    }
    n++, out += spent != 0, less += !full;
    for (int i = 0; i < 3; i++) sum[i] += work[i];
    if (now - from < 4000000u) return 0;
    const float fps = (float)n * 1e6f / (float)(now - from), gpu = sum[0] / (float)n, draw = sum[1] / (float)n, game = sum[2] / (float)n;
    const u64 began = from;
    const int slow = fps < SLOW && out > n / 2u, whole = less <= n / 8u;
    n = out = less = 0, from = now, sum[0] = sum[1] = sum[2] = 0.f;
    if (kes_env("KES_STATS", 0) > 0)
        printf("kes: at %d, a picture: the chip %.1f ms, drawing %.1f, the game %.1f%s\n", kes_fps(), (double)(gpu / 1e3f), (double)(draw / 1e3f), (double)(game / 1e3f), whole ? "" : ", things left out");
    if (kes_fps() == 60) {
        bad60 = fps < 56.f || !whole ? bad60 + 1 : 0;
        if (bad60 < 2) {
            if (up60 && now - up60 > PROVED) up60 = 0, wait60 = QUICK;
            return 0;
        }
        if (up60 && now - up60 <= PROVED && wait60 < 480000000u) wait60 *= 2u;
        bad60 = 0, up60 = 0, quick = 0, down60 = now;
        return 40;
    }
    if (kes_fps() == 40 && fps > 38.f && whole && gpu < FAST && draw < FAST && game < FAST && sixty()) {
        if (!quick) quick = began;
        if (now - quick >= QUICK && now - down60 >= wait60) {
            quick = 0, up60 = now, bad = 0, up = 0, again = ROOMY, wait = PLACE;
            return 60;
        }
    } else quick = 0;
    if (kes_fps() == 30) {
        bad = 0;
        if (fps < 29.f || draw > FITS || game > FITS) { calm = roomy = 0; return 0; }
        if (!calm) calm = began;
        if (gpu > FITS) roomy = 0;
        else if (!roomy) roomy = began;
        if (!roomy || now - roomy < again) {
            if (now - calm < ROOMY || now - down < wait) return 0;
            if (wait < 480000000u) wait *= 2u;
        }
        calm = roomy = 0, up = now;
        return 40;
    }
    bad = slow ? bad + 1 : 0;
    if (bad < 4) {
        if (up && now - up > PROVED) up = 0, again = ROOMY, wait = PLACE; /* that was right */
        return 0;
    }
    if (up && now - up <= PROVED && again < 256000000u) again *= 2u;
    bad = 0, up = 0, down = now;
    return 30;
}

static u8 s_sizes[8] = {100, 80, 70, 64, 57, 50}; /* percent of the width and the height; before them those that are larger than the engine's picture */
static int s_sizes_n = 6, s_whole; /* s_whole: where the 100 are */
#define SMALL (s_whole + 1) /* 80 %: so far before anything is left out */
static int s_most, s_least; /* of them, at this level */
int kes_size(u32 i) { return s_most + (int)i <= s_least ? s_sizes[s_most + (int)i] : 0; }
static int sizes_of(int level, int over) { /* 1: they are others now */
    static int of = -1, over_was = -1;
    if (of == level && over_was == over) return 0;
    of = level, over_was = over, s_most = s_least = 0;
    static const u8 k_less[] = {100, 80, 70, 64, 57, 50};
    s_whole = 0;
    if (over > 100) s_sizes[s_whole++] = (u8)over;
    if (over >= 150) s_sizes[s_whole++] = (u8)((over + 100) / 2);
    memcpy(s_sizes + s_whole, k_less, sizeof k_less), s_sizes_n = s_whole + (int)sizeof k_less;
    int most, least;
    kes_quality_sizes(&most, &least);
    if (most == 100) most = over;
    while (s_most < s_sizes_n - 1 && s_sizes[s_most] > most) s_most++;
    s_least = s_most;
    while (s_least < s_sizes_n - 1 && s_sizes[s_least + 1] >= least) s_least++;
    return 1;
}

/* once a picture; gpu: microseconds the graphics chip has worked so far; late: pictures do not keep their turn; draw: microseconds
 * the drawing took for the last one (below 0 where it waited for it and the work is counted with the next); idle: how long the game has waited for it so far */
KesLook kes_smooth(u32 gpu, u64 now, int late, int edges, int sizes, int draw, u32 idle) {
    static int on = 1, at, ready, hold, level = -1;
    static u32 before, n, tries, waited;
    static u64 last, since, until;
    static u32 wait = WAIT;
    static float share, sum, mean;
    if (!ready) ready = 1, clock_open();
    int another = level != kes_level();
    const int size_was = s_sizes[at];
    if (sizes_of(kes_level(), kes_over()) && !another) { /* the screen is known now, or it is another one */
        at = s_most;
        while (at < s_least && s_sizes[at] > size_was) at++;
    }
    if (another) level = kes_level();
    const int top = s_most, least = s_least, first = SMALL < top ? top : SMALL < least ? SMALL : least; /* most places need it */
    if (another) at = first, on = 1, hold = 0;
    if (kes_steady() && sizes) {
        static u32 own[3];
        u32 sum[3];
        kes_picture_sums(sum);
        const int long_ = now - last > 100000u;
        const u32 step = (u32)(now - last), rest = idle - waited;
        const float busy[3] = {(float)(gpu - before), (float)(sum[0] - own[0]), long_ || rest > step ? 0.f : (float)(step - rest)};
        own[0] = sum[0], before = gpu, last = now, waited = idle;
        if (n++ % 8u == 0) share = clock_share();
        return kes_steady_look(busy, share, late, edges, long_, now);
    }
    if (!kes_steady()) kes_coarse_by(0);
    const float turn = kes_free() ? 1e6f / 44.f : 1e6f / (float)kes_fps(), took = (float)(gpu - before), px = kes_cull_px();
    const int gap = now - last > 100000u; /* a place was loaded */
    static int spent; /* the last time it was late nothing could be done about it */
    const u32 step = gap ? 0u : (u32)(now - last), rest = idle - waited;
    float work[3] = {took * (share > 0.f ? share : 1.f), (float)draw, rest < step ? (float)(step - rest) : 0.f};
    const int full = s_sizes[at] >= 100 && (on || !edges) && px < 4.f; /* (the engine's own least is 1 to 2) */
    if (s_sizes[at] > 100 && kes_fps() == 40) work[0] *= 1e4f / ((float)s_sizes[at] * (float)s_sizes[at]); /* what the engine's own size would take */
    KesLook l = {on, s_sizes[at], 0, hold, pace(now, gap, spent, full, work)};
    if (l.fps == 60 && sizes && at < s_whole) at = s_whole, l.size = s_sizes[at]; /* more pictures first, then more pixels */
    before = gpu, last = now, waited = idle;
    if (another && !l.fps && kes_fps() == 30 && kes_cap() == KES_CAP_AUTO && !kes_fps_mode()) l.fps = 40; /* another picture, another chance */
    if (l.fps) until = 0, since = 0, wait = WAIT; /* another measure of what there is time for */
    if (gap || another) { /* another place, another chance */
        if (sizes && at < first) at = first;
        l.smooth = on, l.size = s_sizes[at], l.hold = hold;
        n = 0, sum = 0.f, wait = WAIT, until = 0, tries = 0, spent = 0;
        return l;
    }
    if (n % 8u == 0) share = clock_share();
    sum += took * share, n++;
    if (n >= 16u || !mean) mean = sum / (float)n;
    if (late) {
        const int most = sizes ? least : 0, seventy = s_whole + 2, last_but = most > seventy ? seventy : most, small = sizes ? first : 0;
        const int again = since && now - since < 30000000u; /* more was tried here not long ago */
        const int all = kes_cull_all(); /* the engine leaves out as much as it ever does (gfx_governor.h) */
        n = 0, sum = 0.f, l.hold = hold = 1;
        spent = all && (mean < turn * BUSY || (at >= most && !(edges && on)));
        if (mean < turn * BUSY) { l.less = 1; return l; }
        if (at < small) at++;
        else if (kes_light_any()) { kes_light_room(-1); return l; } /* (not what costs least, but what is seen least) */
        else if (!all && tries < (at < last_but ? 4u : 12u) && (px < TINY || at >= last_but)) { tries++, l.less = 1; return l; }
        else if (at < most) at++;
        else if (edges && on) on = 0;
        else return l;
        tries = 0, wait = again ? (wait < WAIT_MOST ? wait * 2u : WAIT_MOST) : WAIT;
        until = now + wait, since = 0;
    } else if (n >= 80u) {
        n = 0, sum = 0.f, tries = 0, spent = 0;
        l.hold = hold = mean > turn * MORE || (edges && !on);
        if (mean < turn * 0.8f) kes_light_room(at <= s_whole);
        if (now < until) return l;
        const float grow = at > top ? (float)(s_sizes[at - 1] * s_sizes[at - 1]) / (float)(s_sizes[at] * s_sizes[at]) : 1.f; /* all of the time for pixels, at worst */
        if (edges && !on && mean < turn * ROOM) on = 1;
        else if (sizes && at > s_whole + 2 && at > top && mean < turn * (SIZE + 0.02f)) at--; /* what was left out for it stays so */
        else if (sizes && at > top && mean < turn * SIZE && px <= TINY + 1.f && (at > s_whole || (px < 4.f && mean * grow < turn * SIZE))) at--;
        else return l;
        since = now;
    }
    l.smooth = on, l.size = s_sizes[at];
    return l;
}

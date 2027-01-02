/* What stands wholly behind something else is not drawn.
 *
 * In the market of Whiterun half of all draws and two fifths of the triangles leave not one pixel: the land behind the mountains, the
 * streets behind the houses. So after each picture of the world the graphics chip puts how far away everything in it is into a small
 * picture (gxm_gles.c far_take: the farthest of each few pixels), which is here a moment later. What is to be
 * drawn is looked up in it: where all that was seen in its place is nearer than its nearest corner, it is left out.
 *
 * The answer is two or three pictures old. So everything is done in that older picture's view, and an eye that has moved since can see
 * round an edge: the place looked at is made larger by as much as the nearest thing in it can have moved against what is behind. What
 * was outside that view counts as seen. Nothing is known about a place just arrived in, and then everything is drawn.
 *
 * KES_BEHIND=0: everything is drawn; 2: the same, but what would have been left out comes out black, and the pixels are counted;
 * 3, with KES_HIDDEN=1: the same, and the chip says what leaves no pixel, by what this here had to say about it. */
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kes.h"
#include "kes_behind.h"

typedef float V4 __attribute__((vector_size(16)));
#define LEVELS 6
#define TEXELS 10240u /* of the finest level */
typedef struct Map {
    KesSeen v;
    u64 came;
    u16 w[LEVELS], h[LEVELS];
    u16 *far_[LEVELS], *near_[LEVELS];
    u16 mem[2][TEXELS * 3u / 2u]; /* of what is nearest the finest level is the same one */
} Map;
static Map s_map[3];
static atomic_uint s_newest = 1u; /* the one between the two threads, | 4: nobody has looked at it */
static int s_give = 0, s_look = 2; /* the one being filled, the one in use */

static const Map *s_now; /* for this picture; NULL: everything is drawn */
static struct { V4 col[4]; float move, f, px, py, unit, per; int open; } V;
static u32 s_n; /* pictures */
__thread int kes_behind_why;
#define NO(k) { kes_behind_why = (k); return 0; }
static u32 s_why[16]; /* for the line at the end: why nothing could be said (kes_behind_say) */

float kes_behind_unit(float n, float f) { return 65535.f / log2f(f / n); }

/* Any thread, one at a time. */
void kes_behind_take(const u16 *px, const KesSeen *v) {
    Map *m = &s_map[s_give];
    if (v->w < 1 || v->h < 1 || (u32)v->w * (u32)v->h > TEXELS) return;
    m->v = *v;
    u32 at = 0, w = (u32)v->w, h = (u32)v->h;
    for (int l = 0; l < LEVELS; l++) {
        m->w[l] = (u16)w, m->h[l] = (u16)h, m->far_[l] = m->mem[0] + at, m->near_[l] = m->mem[1] + at;
        at += w * h, w = (w + 1u) / 2u, h = (h + 1u) / 2u;
    }
    memcpy(m->far_[0], px, (size_t)v->w * (size_t)v->h * 2u), m->near_[0] = m->far_[0];
    for (int l = 1; l < LEVELS; l++)
        for (u32 y = 0; y < m->h[l]; y++) {
            const u32 sw = m->w[l - 1], y0 = y * 2u, y1 = y0 + 1u < m->h[l - 1] ? y0 + 1u : y0;
            const u16 *fa = m->far_[l - 1] + y0 * sw, *fb = m->far_[l - 1] + y1 * sw, *na = m->near_[l - 1] + y0 * sw, *nb = m->near_[l - 1] + y1 * sw;
            u16 *fo = m->far_[l] + y * m->w[l], *no = m->near_[l] + y * m->w[l];
#define MORE(a, b) ((a) > (b) ? (a) : (b))
#define LESS(a, b) ((a) < (b) ? (a) : (b))
            for (u32 x = 0; x < sw / 2u; x++) {
                const u16 a = MORE(fa[x * 2u], fa[x * 2u + 1u]), b = MORE(fb[x * 2u], fb[x * 2u + 1u]), c = LESS(na[x * 2u], na[x * 2u + 1u]), d = LESS(nb[x * 2u], nb[x * 2u + 1u]);
                fo[x] = MORE(a, b), no[x] = LESS(c, d);
            }
            if (sw & 1u) fo[sw / 2u] = MORE(fa[sw - 1u], fb[sw - 1u]), no[sw / 2u] = LESS(na[sw - 1u], nb[sw - 1u]);
        }
    m->came = kes_time_us();
    s_give = (int)(atomic_exchange_explicit(&s_newest, (u32)s_give | 4u, memory_order_acq_rel) & 3u);
}

static int inverse(const float a[16], double o[16]) {
    double m[4][8];
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 8; k++) m[i][k] = k < 4 ? (double)a[i * 4 + k] : k - 4 == i;
    for (int c = 0; c < 4; c++) {
        int p = c;
        for (int i = c + 1; i < 4; i++) if (fabs(m[i][c]) > fabs(m[p][c])) p = i;
        if (fabs(m[p][c]) < 1e-12) return 0;
        for (int k = 0; k < 8; k++) { const double t = m[c][k]; m[c][k] = m[p][k], m[p][k] = t; }
        for (int i = 0; i < 4; i++) {
            if (i == c) continue;
            const double q = m[i][c] / m[c][c];
            for (int k = c; k < 8; k++) m[i][k] -= q * m[c][k];
        }
    }
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) o[i * 4 + k] = m[i][4 + k] / m[i][i];
    return 1;
}

/* A picture's drawing begins (the thread that hands it in). vp: row by row, on the left of a point; on: the world, by the player's eyes. */
void kes_behind_view(const float vp[16], const float cam[3], float n, float f, int on) {
    KesSeen v = {.n = ++s_n, .near_ = n, .far_ = f, .on = on && f > n && n > 0.f};
    memcpy(v.vp, vp, sizeof v.vp), memcpy(v.cam, cam, sizeof v.cam);
    s_now = NULL;
    if (!kes_behind_ready()) return;
    kes_behind_tag(&v);
    s_why[v.on ? 0 : 1]++;
    if (!v.on) return;
    if (atomic_load_explicit(&s_newest, memory_order_acquire) & 4u) s_look = (int)(atomic_exchange_explicit(&s_newest, (u32)s_look, memory_order_acq_rel) & 3u);
    const Map *m = &s_map[s_look];
    if (!m->came || v.n - m->v.n > 8u || kes_time_us() - m->came > 400000u || m->v.near_ != n || m->v.far_ != f) { s_why[!m->came ? 2 : v.n - m->v.n > 8u ? 3 : m->v.near_ != n || m->v.far_ != f ? 4 : 5]++; return; }
    s_why[10] += v.n - m->v.n, s_why[11]++;
    float d2 = 0.f;
    for (int a = 0; a < 3; a++) d2 += (cam[a] - m->v.cam[a]) * (cam[a] - m->v.cam[a]);
    if (!(d2 < 150.f * 150.f)) { s_why[6]++; return; }
    double inv[16];
    if (!inverse(vp, inv)) { s_why[7]++; return; }
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    const float *o = m->v.vp;
    for (int i = 0; i < 4; i++) { /* the corners of what is seen now, far out, as the older picture has them */
        const double p[4] = {i & 1 ? 1. : -1., i & 2 ? 1. : -1., 1., 1.};
        double q[4], c[4];
        for (int k = 0; k < 4; k++) q[k] = inv[k * 4] * p[0] + inv[k * 4 + 1] * p[1] + inv[k * 4 + 2] * p[2] + inv[k * 4 + 3] * p[3];
        for (int k = 0; k < 4; k++) c[k] = (double)o[k * 4] * q[0] / q[3] + (double)o[k * 4 + 1] * q[1] / q[3] + (double)o[k * 4 + 2] * q[2] / q[3] + (double)o[k * 4 + 3];
        if (!(c[3] > 1.)) { s_why[8]++; return; }
        const float x = (float)(c[0] / c[3]), y = (float)(c[1] / c[3]);
        x0 = fminf(x0, x), x1 = fmaxf(x1, x), y0 = fminf(y0, y), y1 = fmaxf(y1, y);
    }
    const float ex = 0.5f / (float)m->w[0], ey = 0.5f / (float)m->h[0];
    V.open = (x0 < -1.f - ex ? 1 : 0) | (x1 > 1.f + ex ? 2 : 0) | (y1 > 1.f + ey ? 4 : 0) | (y0 < -1.f - ey ? 8 : 0); /* seen now and not then: left, right, above, below */
    for (int k = 0; k < 4; k++) V.col[k] = (V4){o[k], o[4 + k], o[8 + k], o[12 + k]};
    V.px = (float)m->w[0] * 0.5f, V.py = (float)m->h[0] * 0.5f;
    V.f = V.px * sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]); /* texels a thing as wide as it is far away has */
    V.move = sqrtf(d2) + 5.f; /* people walk before things, too */
    V.unit = kes_behind_unit(n, f), V.per = 1.f / V.unit;
    s_now = m;
}
void kes_behind_say(void) {
    const u32 *w = s_why;
    if (w[0]) printf("behind: %u pictures of the world, %u others; not known: no answer yet %u, too old %u, another lens %u, late %u, a jump %u, no inverse %u, turned far %u; an answer was %.1f pictures old\n",
                     w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[11] ? (double)w[10] / w[11] : 0.);
}
int kes_behind_on(void) { return s_now != NULL; }

/* is everything in this part of the picture nearer than that? */
static int nearer(const Map *m, int l, int x, int y, const int r[4], u32 than) {
    if (m->far_[l][y * m->w[l] + x] < than) return 1;
    if (!l--) return 0;
    for (int b = y * 2; b <= y * 2 + 1; b++)
        for (int a = x * 2; a <= x * 2 + 1; a++)
            if (a >= r[0] >> l && a <= r[2] >> l && b >= r[1] >> l && b <= r[3] >> l && !nearer(m, l, a, b, r, than)) return 0;
    return 1;
}
static int covered(const Map *m, int x0, int y0, int x1, int y1, u32 than) {
    const int r[4] = {x0, y0, x1, y1};
    int l = 0;
    while (l < LEVELS - 1 && ((x1 >> l) - (x0 >> l) > 3 || (y1 >> l) - (y0 >> l) > 3)) l++;
    for (int y = y0 >> l; y <= y1 >> l; y++)
        for (int x = x0 >> l; x <= x1 >> l; x++)
            if (!nearer(m, l, x, y, r, than)) return 0;
    return 1;
}
static float nearest(const Map *m, int x0, int y0, int x1, int y1) {
    int l = 0;
    u32 n = 65535u;
    while (l < LEVELS - 1 && ((x1 >> l) - (x0 >> l) > 3 || (y1 >> l) - (y0 >> l) > 3)) l++;
    for (int y = y0 >> l; y <= y1 >> l; y++)
        for (int x = x0 >> l; x <= x1 >> l; x++)
            if (m->near_[l][y * m->w[l] + x] < n) n = m->near_[l][y * m->w[l] + x];
    return m->v.near_ * exp2f((float)n * V.per);
}

/* Is all of the box behind something? world: 3 x 4 row by row, NULL = where it is; spare: units it can stand out by. */
int kes_behind_box(const float *w, const float lo[3], const float hi[3], float spare) {
    const Map *m = s_now;
    if (!m) NO(2)
    V4 a[3], t;
    if (w) {
        for (int k = 0; k < 3; k++) a[k] = V.col[0] * w[k] + V.col[1] * w[4 + k] + V.col[2] * w[8 + k];
        t = V.col[0] * w[3] + V.col[1] * w[7] + V.col[2] * w[11] + V.col[3];
    } else a[0] = V.col[0], a[1] = V.col[1], a[2] = V.col[2], t = V.col[3];
    t += a[0] * lo[0] + a[1] * lo[1] + a[2] * lo[2];
    for (int k = 0; k < 3; k++) a[k] *= hi[k] - lo[k];
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, w0 = 1e9f, w1 = -1e9f;
    for (int i = 0; i < 8; i++) {
        V4 p = t;
        if (i & 1) p += a[0];
        if (i & 2) p += a[1];
        if (i & 4) p += a[2];
        if (!(p[3] > 40.f)) NO(3)
        const float q = 1.f / p[3], x = p[0] * q, y = p[1] * q;
        x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
        w0 = p[3] < w0 ? p[3] : w0, w1 = p[3] > w1 ? p[3] : w1;
    }
    w0 -= spare;
    const float than = w0 * 0.996f - 6.f; /* the picture is no more exact than that, and it may itself have moved a little */
    if (than < 40.f) NO(3)
    const float out = spare * V.f / w0;
    const int mw = m->w[0] - 1, mh = m->h[0] - 1;
    float l = (x0 + 1.f) * V.px - out, r = (x1 + 1.f) * V.px + out, u = (1.f - y1) * V.py - out, d = (1.f - y0) * V.py + out;
    if (r < 0.f || d < 0.f || l > (float)mw + 1.f || u > (float)mh + 1.f) NO(4)
    const u32 code = (u32)(log2f(than / m->v.near_) * V.unit);
    for (int turn = 0;; turn++) {
        if ((l < 0.f && V.open & 1) || (r > (float)mw + 1.f && V.open & 2) || (u < 0.f && V.open & 4) || (d > (float)mh + 1.f && V.open & 8)) NO(5)
        const int ix0 = l > 0.f ? (int)l : 0, iy0 = u > 0.f ? (int)u : 0, ix1 = r < (float)mw ? (int)r : mw, iy1 = d < (float)mh ? (int)d : mh;
        if (!covered(m, ix0, iy0, ix1, iy1, code)) NO(turn ? 7 : 6)
        if (turn == 2) return kes_behind_why = 1;
        const float near_ = nearest(m, ix0, iy0, ix1, iy1);
        if (near_ < 50.f + 2.f * V.move) NO(7) /* that can be out of the way by now */
        const float more = V.f * V.move * (1.f / near_ - 1.f / w1) + 0.5f; /* than where it itself was, round the nearest edge */
        static __thread float had;
        const float by = turn ? more - had : more;
        if (by <= 0.f) return kes_behind_why = 1;
        had = more, l -= by, r += by, u -= by, d += by;
    }
}
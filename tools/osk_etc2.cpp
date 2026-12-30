// The game's textures as ETC2 / EAC, which the graphics chips of handhelds can sample, instead of DXT. Part of upstream's converters
// (patch_oskc.py): each texture is changed when it is made, so that it is written to the card once.
//
//   UBC1 -> ETC2 RGB8 with 1-bit alpha   UBC2, UBC3 -> ETC2 RGBA8   UBC4 -> EAC R11   UBC5 -> EAC RG11
//
// Cube maps stay as they are. The header goes on saying UBC: etc2.txt in the data's folder tells the renderer (install.py writes it).
// Encoder: etcpak (BSD-3-Clause), plus the blocks it has none for:
// one-bit alpha leaves no room for ETC's "individual" blocks, and blocks with holes have a coding of their own. That second encoder
// also tries every other block and is kept where it comes closer: etcpak turns a grey of (62, 64, 62) into (59, 68, 59), and the
// game multiplies some of its greys by four, so that everybody's face was green.
//
// The maps with the directions of a face's or a body's skin (*_msn.dds, some forty) are smoothed and stored without compression.
// DXT1 has four colours on a line for 4 x 4 texels, which is too few for a direction that turns slowly: every
// block is a flat patch, and the smaller the copy, the larger the patch. A lamp from the side drew a line down the middle of a
// forehead, a nose and a chin. ETC2 brings half of those steps back. See smooth().
#include "osk_etc2.h"

#include <osk/texture.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Decode.hpp"
#include "ProcessRGB.hpp"
#include "bc_codec.h"
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace {
struct Px { u8 r, g, b, a; };

int dist2(const int *a, const Px &p) { const int r = a[0] - p.r, g = a[1] - p.g, b = a[2] - p.b; return 2 * r * r + 3 * g * g + 2 * b * b; }
int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

const int k_mod[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
const int k_dist[8] = {3, 6, 11, 16, 23, 32, 41, 64};

// Sixteen attempts at a time: a block is tried in some 160 ways, and there are a hundred million blocks.
struct Sixteen {
#ifdef __ARM_NEON
    uint8x16_t v;
    Sixteen operator+(Sixteen o) const { return {vqaddq_u8(v, o.v)}; } // both stay within 0..255
    Sixteen operator-(Sixteen o) const { return {vqsubq_u8(v, o.v)}; }
    static Sixteen all(int x) { return {vdupq_n_u8((u8)x)}; }
#else
    u8 v[16];
    Sixteen operator+(Sixteen o) const { for (int i = 0; i < 16; i++) o.v[i] = (u8)std::min(255, v[i] + o.v[i]); return o; }
    Sixteen operator-(Sixteen o) const { for (int i = 0; i < 16; i++) o.v[i] = (u8)std::max(0, v[i] - o.v[i]); return o; }
    static Sixteen all(int x) { Sixteen s; std::memset(s.v, x, 16); return s; }
#endif
};
struct Paint { Sixteen c[3]; }; // one paint of each attempt, by channel
constexpr int FAR = 65535; // no distance is told apart from a longer one

// sum: how far the colours are from the nearest of the paints (dist2), each as often as it is there.
inline void nearest(const Paint *paint, int paints, const Px *colour, const int *which, const int *count, int n, int *sum) {
#ifdef __ARM_NEON
    uint32x4_t s0 = vdupq_n_u32(0), s1 = s0, s2 = s0, s3 = s0;
    for (int i = 0; i < n; i++) {
        const Px &p = colour[which[i]];
        const uint8x16_t R = vdupq_n_u8(p.r), G = vdupq_n_u8(p.g), B = vdupq_n_u8(p.b);
        uint16x8_t lo = vdupq_n_u16(FAR), hi = lo;
        for (int k = 0; k < paints; k++) {
            const uint8x16_t x = vabdq_u8(paint[k].c[0].v, R), y = vabdq_u8(paint[k].c[1].v, G), z = vabdq_u8(paint[k].c[2].v, B);
            const uint16x8_t yl = vmull_u8(vget_low_u8(y), vget_low_u8(y)), yh = vmull_high_u8(y, y);
            uint16x8_t a = vqaddq_u16(vmull_u8(vget_low_u8(x), vget_low_u8(x)), vmull_u8(vget_low_u8(z), vget_low_u8(z)));
            uint16x8_t b = vqaddq_u16(vmull_high_u8(x, x), vmull_high_u8(z, z));
            a = vqaddq_u16(a, yl), b = vqaddq_u16(b, yh);
            a = vqaddq_u16(a, a), b = vqaddq_u16(b, b);
            lo = vminq_u16(lo, vqaddq_u16(a, yl)), hi = vminq_u16(hi, vqaddq_u16(b, yh));
        }
        const u16 many = (u16)count[which[i]];
        s0 = vmlal_n_u16(s0, vget_low_u16(lo), many), s1 = vmlal_high_n_u16(s1, lo, many);
        s2 = vmlal_n_u16(s2, vget_low_u16(hi), many), s3 = vmlal_high_n_u16(s3, hi, many);
    }
    vst1q_u32((u32 *)sum, s0), vst1q_u32((u32 *)sum + 4, s1), vst1q_u32((u32 *)sum + 8, s2), vst1q_u32((u32 *)sum + 12, s3);
#else
    std::memset(sum, 0, 16 * sizeof *sum);
    for (int i = 0; i < n; i++) {
        const Px &p = colour[which[i]];
        int least[16];
        for (int &v : least) v = FAR;
        for (int k = 0; k < paints; k++)
            for (int j = 0; j < 16; j++) {
                const int x = paint[k].c[0].v[j] - p.r, y = paint[k].c[1].v[j] - p.g, z = paint[k].c[2].v[j] - p.b;
                least[j] = std::min(least[j], 2 * x * x + 3 * y * y + 2 * z * z);
            }
        for (int j = 0; j < 16; j++) sum[j] += least[j] * count[which[i]];
    }
#endif
}

// The attempts at half a block: table t with the mean colour taken for its step k, at t * 4 + k.
struct Attempts {
    Sixteen less[2], more[2], small[2], large[2]; // what is taken from the mean colour or added to it; the table's two steps
    explicit Attempts(bool holes) {
        u8 v[4][32] = {};
        for (int i = 0; i < 32; i++) {
            const int *m = k_mod[i >> 2], k = i & 3;
            v[k >> 1][i] = (u8)(k & 1 ? m[1] : k == 0 && holes ? 0 : m[0]);
            v[2][i] = (u8)(holes ? 0 : m[0]), v[3][i] = (u8)m[1];
        }
        std::memcpy(less, v[0], 32), std::memcpy(more, v[1], 32), std::memcpy(small, v[2], 32), std::memcpy(large, v[3], 32);
    }
};
const Attempts g_attempts[2] = {Attempts(false), Attempts(true)};
const u8 k_apart[16] = {3, 6, 11, 16, 23, 32, 41, 64, 3, 6, 11, 16, 23, 32, 41, 64};

// 0..255 -> the nearest of a format's 32 steps, and what the GPU makes of that step
inline int five(int v) { return (v * 31 + 127) / 255; }
inline int shown(int step) { return step << 3 | step >> 2; }
inline Sixteen halves_of(Sixteen a, Sixteen b) { std::memcpy((u8 *)&a + 8, (const u8 *)&b + 8, 8); return a; }
inline Sixteen five(Sixteen v) {
#ifdef __ARM_NEON
    const uint16x8_t half = vdupq_n_u16(128); // x / 255 is (x + 1 + (x >> 8)) >> 8
    uint16x8_t a = vmlal_u8(half, vget_low_u8(v.v), vdup_n_u8(31)), b = vmlal_high_u8(half, v.v, vdupq_n_u8(31));
    a = vsraq_n_u16(a, vsubq_u16(a, vdupq_n_u16(1)), 8), b = vsraq_n_u16(b, vsubq_u16(b, vdupq_n_u16(1)), 8);
    return {vshrn_high_n_u16(vshrn_n_u16(a, 8), b, 8)};
#else
    for (u8 &x : v.v) x = (u8)five(x);
    return v;
#endif
}
inline Sixteen shown(Sixteen v) {
#ifdef __ARM_NEON
    const uint8x16_t t = vshlq_n_u8(v.v, 3);
    return {vsriq_n_u8(t, t, 5)};
#else
    for (u8 &x : v.v) x = (u8)shown(x);
    return v;
#endif
}

struct Half { int n, mean[3], best, e[32]; Sixteen step[3][2]; };
// The first of the 32 attempts with the smallest error; with `to`, of those whose colour is no more than -4..3 steps from it.
inline int first_best(const Half &h, const int *to) {
#ifdef __ARM_NEON
    static const u32 k_n[4] = {0, 1, 2, 3};
    uint32x4_t at = vld1q_u32(k_n), least = vdupq_n_u32(0xFFFFFFFFu);
    for (int v = 0; v < 2; v++) {
        uint8x16_t ok = vdupq_n_u8(255);
        for (int c = 0; to && c < 3; c++) ok = vandq_u8(ok, vcleq_u8(vsubq_u8(h.step[c][v].v, vdupq_n_u8((u8)(to[c] - 4))), vdupq_n_u8(7)));
        const int16x8_t lo = vmovl_s8(vget_low_s8(vreinterpretq_s8_u8(ok))), hi = vmovl_high_s8(vreinterpretq_s8_u8(ok));
        const int32x4_t in[4] = {vmovl_s16(vget_low_s16(lo)), vmovl_high_s16(lo), vmovl_s16(vget_low_s16(hi)), vmovl_high_s16(hi)};
        for (int i = 0; i < 4; i++) {
            const uint32x4_t e = vsliq_n_u32(at, vld1q_u32((const u32 *)h.e + v * 16 + i * 4), 5);
            least = vminq_u32(least, vornq_u32(e, vreinterpretq_u32_s32(in[i]))), at = vaddq_u32(at, vdupq_n_u32(4));
        }
    }
    const u32 k = vminvq_u32(least);
    return k == 0xFFFFFFFFu ? -1 : (int)(k & 31);
#else
    int best = -1;
    for (int k = 0; k < 32; k++) {
        bool ok = true;
        for (int c = 0; to && c < 3; c++) ok &= (unsigned)(h.step[c][k >> 4].v[k & 15] - to[c] + 4) <= 7;
        if (ok && (best < 0 || h.e[k] < h.e[best])) best = k;
    }
    return best;
#endif
}

// The colours of a DXT block, four at most. at: which of them every texel has, in rows. A hole is colour 3.
struct Colours { Px c[4]; u8 at[16]; bool holes; };

// Bits of the texels for four paints; paint 2 is the hole where there are holes.
u64 planes(const Colours &px, const int paint[2][4][3], const u8 *half) {
    u8 sel[2][4] = {};
    for (int h = 0; h < 2; h++)
        for (int c = 0; c < 4; c++) {
            if (px.holes && c == 3) { sel[h][c] = 2; continue; }
            int best = 1 << 30;
            for (int k = 0; k < 4; k++) {
                if (px.holes && k == 2) continue;
                const int d = dist2(paint[h][k], px.c[c]);
                if (d < best) best = d, sel[h][c] = (u8)k;
            }
        }
    u64 v = 0;
    for (int i = 0; i < 16; i++) {
        const u64 s = sel[half ? half[i] : 0][px.at[i]];
        const int bit = (i & 3) * 4 + (i >> 2); // texel y * 4 + x -> bit x * 4 + y of both planes
        v |= (s & 1) << bit | (s >> 1) << (bit + 16);
    }
    return v;
}

// A block of the format with one-bit alpha, any texels. Gives up when it does not come closer than `error`, returns 0 then.
u64 encode_a1(const Colours &px, int &error) {
    static const u8 k_half[2][16] = {{0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1}, {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1}};
    int count[2][2][4] = {}, first[4] = {16, 16, 16, 16}, order[4], n = 0, texels = 0;
    for (int i = 0; i < 16; i++) {
        const int c = px.at[i];
        count[0][k_half[0][i]][c]++, count[1][k_half[1][i]][c]++;
        if (first[c] == 16) { first[c] = i; if (!(px.holes && c == 3)) order[n++] = c; }
        texels += !(px.holes && c == 3);
    }
    if (!n) { error = 0; return 0xFFFF0000u; } // nothing but holes
    const u64 opaque = px.holes ? 0 : 1ull << 33;
    int best = error;
    struct { int kind, flip, try_[2], order, d; } won = {0, 0, {0, 0}, 0, 0};
    Half halves[2][2];
    auto paints = [&](const Half &h, int k, int *step, int out[4][3]) { // table k >> 2, with the mean colour taken for its step k & 3
        const int m[4] = {px.holes ? 0 : k_mod[k >> 2][0], k_mod[k >> 2][1], -k_mod[k >> 2][0], -k_mod[k >> 2][1]};
        for (int c = 0; c < 3; c++) {
            const int v = h.n ? clamp255(h.mean[c] - m[k & 3]) : 0;
            step[c] = five(v);
            for (int i = 0; i < 4; i++) out[i][c] = clamp255(shown(step[c]) + m[i]);
        }
    };
    // two halves; for each, every table with the mean colour taken for each of its four steps
    for (int flip = 0; flip < 2 && best > 0; flip++) {
        for (int h = 0; h < 2; h++) {
            Half &H = halves[flip][h];
            const int *cnt = count[flip][h];
            int s[3] = {0, 0, 0}, m = 0, used[4];
            H.n = 0, H.best = 0;
            for (int i = 0; i < n; i++) {
                const int c = order[i], k = cnt[c];
                if (!k) continue;
                used[m++] = c, H.n += k, s[0] += px.c[c].r * k, s[1] += px.c[c].g * k, s[2] += px.c[c].b * k;
            }
            if (!H.n) { std::memset(H.e, 0, sizeof H.e); continue; }
            for (int c = 0; c < 3; c++) H.mean[c] = (2 * s[c] + H.n) / (2 * H.n);
            const Attempts &A = g_attempts[px.holes];
            for (int v = 0; v < 2; v++) {
                Paint p[4];
                for (int c = 0; c < 3; c++) {
                    H.step[c][v] = five(Sixteen::all(H.mean[c]) - A.less[v] + A.more[v]);
                    const Sixteen base = shown(H.step[c][v]);
                    p[0].c[c] = base + A.large[v], p[1].c[c] = base - A.large[v], p[2].c[c] = base + A.small[v], p[3].c[c] = base - A.small[v];
                }
                nearest(p, px.holes ? 3 : 4, px.c, used, cnt, m, H.e + v * 16);
            }
            H.best = first_best(H, nullptr);
        }
        const Half &x = halves[flip][0], &y = halves[flip][1];
        const int least = x.e[x.best] + y.e[y.best];
        if (least >= best) continue;
        auto one_with = [&](int i) { // the best second half for the first half's attempt i
            int to[3];
            for (int c = 0; c < 3; c++) std::memcpy(&to[c], (const u8 *)&x.step[c] + i, 1), to[c] &= 255;
            return first_best(y, to);
        };
        if (!x.n || !y.n || one_with(x.best) == y.best) {
            best = least, won = {1, flip, {x.best, y.best}, 0, 0};
            continue;
        }
        for (int i = 0; i < 32; i++) {
            if (x.e[i] + y.e[y.best] >= best) continue;
            const int j = one_with(i);
            if (j >= 0 && x.e[i] + y.e[j] < best) best = x.e[i] + y.e[j], won = {1, flip, {i, j}, 0, 0};
        }
    }
    // two colours with a distance around one (T) or both (H) of them
    int q[2][3];
    if (best > 0 && texels > 1) {
        int all[4];
        for (int c = 0; c < 4; c++) all[c] = count[0][0][c] + count[0][1][c];
        int lo = order[0], hi = order[0], far = 0;
        for (int i = 0; i < n; i++) // the two that are furthest apart
            for (int j = i + 1; j < n; j++) {
                const int c[3] = {px.c[order[i]].r, px.c[order[i]].g, px.c[order[i]].b}, d = dist2(c, px.c[order[j]]);
                if (d > far) far = d, lo = order[i], hi = order[j];
            }
        float m[2][3] = {{(float)px.c[lo].r, (float)px.c[lo].g, (float)px.c[lo].b}, {(float)px.c[hi].r, (float)px.c[hi].g, (float)px.c[hi].b}};
        for (int it = 0, was = -1; it < 4; it++) {
            int s[2][3] = {}, k[2] = {0, 0}, now = 0;
            for (int i = 0; i < n; i++) {
                const Px &p = px.c[order[i]];
                const int many = all[order[i]];
                float d[2];
                for (int h = 0; h < 2; h++) {
                    const float r = m[h][0] - p.r, g = m[h][1] - p.g, b = m[h][2] - p.b;
                    d[h] = 3 * (r * r) + 6 * (g * g) + b * b;
                }
                const int h = d[1] < d[0];
                now |= h << i, k[h] += many, s[h][0] += p.r * many, s[h][1] += p.g * many, s[h][2] += p.b * many;
            }
            if (now == was) break;
            was = now;
            for (int h = 0; h < 2; h++)
                if (k[h] > 0) for (int c = 0; c < 3; c++) m[h][c] = (float)s[h][c] / (float)k[h];
        }
        for (int h = 0; h < 2; h++)
            for (int c = 0; c < 3; c++) q[h][c] = std::min(15, (int)(m[h][c] * 15.f / 255.f + 0.5f));
        for (int o = 0; o < 2; o++) {
            const int *a = q[o], *b = q[!o];
            const int na = a[0] << 8 | a[1] << 4 | a[2], nb = b[0] << 8 | b[1] << 4 | b[2];
            Paint p[4]; // all eight distances, as T and as H
            Sixteen apart;
            std::memcpy(&apart, k_apart, 16);
            for (int c = 0; c < 3; c++) {
                const Sixteen A = Sixteen::all(a[c] * 17), B = Sixteen::all(b[c] * 17);
                p[0].c[c] = B - apart;
                p[1].c[c] = halves_of(A, A + apart), p[2].c[c] = halves_of(B + apart, A - apart), p[3].c[c] = halves_of(B, B + apart); // the last has the hole's place
            }
            int e[2][8];
            nearest(p, px.holes ? 3 : 4, px.c, order, all, n, e[0]);
            for (int d = 0; d < 8; d++) {
                if (e[0][d] < best) best = e[0][d], won = {2, 0, {0, 0}, o, d};
                if ((na >= nb) == (d & 1) && e[1][d] < best) best = e[1][d], won = {3, 0, {0, 0}, o, d}; // the order of the colours is the distance's last bit
            }
        }
    }
    error = best;
    if (!won.kind) return 0;
    int paint[2][4][3];
    if (won.kind == 1) {
        int c[2][3];
        for (int h = 0; h < 2; h++) paints(halves[won.flip][h], won.try_[h], c[h], paint[h]);
        for (int h = 0; h < 2; h++) // all holes: any colour does
            if (!halves[won.flip][h].n) std::memcpy(c[h], c[!h], sizeof c[h]);
        u64 v = opaque | (u64)won.flip << 32 | (u64)(won.try_[0] >> 2) << 37 | (u64)(won.try_[1] >> 2) << 34;
        for (int k = 0; k < 3; k++) v |= (u64)c[0][k] << (59 - 8 * k) | (u64)((c[1][k] - c[0][k]) & 7) << (56 - 8 * k);
        return v | planes(px, paint, k_half[won.flip]);
    }
    const int *a = q[won.order], *b = q[!won.order], d = won.d, D = k_dist[d];
    u64 v = opaque;
    if (won.kind == 2) {
        for (int c = 0; c < 3; c++) {
            const int A = a[c] * 17, B = b[c] * 17;
            paint[0][0][c] = A, paint[0][1][c] = clamp255(B + D), paint[0][2][c] = B, paint[0][3][c] = clamp255(B - D);
        }
        const int hi2 = a[0] >> 2, lo2 = a[0] & 3; // red runs over: that says T
        v |= (u64)(hi2 + lo2 > 3 ? 7 : 0) << 61 | (u64)hi2 << 59 | (u64)(hi2 + lo2 > 3 ? 0 : 1) << 58 | (u64)lo2 << 56;
        v |= (u64)a[1] << 52 | (u64)a[2] << 48 | (u64)b[0] << 44 | (u64)b[1] << 40 | (u64)b[2] << 36 | (u64)(d >> 1) << 34 | (u64)(d & 1) << 32;
    } else {
        for (int c = 0; c < 3; c++) {
            const int A = a[c] * 17, B = b[c] * 17;
            paint[0][0][c] = clamp255(A + D), paint[0][1][c] = clamp255(A - D), paint[0][2][c] = clamp255(B + D), paint[0][3][c] = clamp255(B - D);
        }
        const int g3 = a[1] >> 1, x = (a[1] & 1) << 1 | a[2] >> 3, y = (a[2] & 7) >> 1; // green runs over: H
        v |= (u64)(g3 >= 4) << 63 | (u64)a[0] << 59 | (u64)g3 << 56 | (u64)(x + y > 3 ? 7 : 0) << 53 | (u64)x << 51;
        v |= (u64)(x + y > 3 ? 0 : 1) << 50 | (u64)(a[2] & 7) << 47 | (u64)b[0] << 43 | (u64)b[1] << 39 | (u64)b[2] << 35;
        v |= (u64)(d >> 2) << 34 | (u64)(d >> 1 & 1) << 32;
    }
    return v | planes(px, paint, nullptr);
}

void alpha_ramp(const u8 *b, u8 *out) { // 16 values of a BC3 alpha / BC4 block
    int v[8] = {b[0], b[1]};
    if (v[0] > v[1]) for (int i = 1; i < 7; i++) v[i + 1] = ((7 - i) * v[0] + i * v[1]) / 7;
    else {
        for (int i = 1; i < 5; i++) v[i + 1] = ((5 - i) * v[0] + i * v[1]) / 5;
        v[6] = 0, v[7] = 255;
    }
    u64 bits = 0;
    for (int i = 0; i < 6; i++) bits |= (u64)b[2 + i] << (8 * i);
    for (int i = 0; i < 16; i++) out[i] = (u8)v[bits >> (3 * i) & 7];
}

// Takes the second encoder's block where it is closer to the picture than etcpak's. Only called on blocks that missed the cache.
struct Known { u64 dxt, etc; };
constexpr size_t CACHE_BITS = 14, CACHE_N = 1u << CACHE_BITS; // 16384 entries per table (256 KB/thread)
inline size_t cache_slot(u64 k) { return (size_t)(k * 0x9E3779B97F4A7C15u >> (64 - CACHE_BITS)); }

void closer_batch(u64 *enc, size_t at, const u64 *keys, const u32 *idxs, const std::vector<Px> &px, size_t n, bool a1, std::vector<Known> &known) {
    if (!n) return;
    std::vector<u64> in(n);
    std::vector<u32> back(n * 16);
    for (size_t i = 0; i < n; i++) in[i] = enc[i * at];
    DecodeRGB(in.data(), back.data(), (int)n * 4, 4);
    for (size_t i = 0; i < n; i++) {
        const u64 key = keys[i];
        Known &k = known[cache_slot(key)];
        if (k.dxt == key) { enc[i * at] = k.etc; continue; }
        const Px *p = &px[i * 16];
        bool hole = false;
        int had = 0;
        for (int j = 0; j < 16; j++) {
            const u32 d = back[(size_t)(j >> 2) * n * 4 + i * 4 + (size_t)(j & 3)];
            const int c[3] = {(int)(d & 255), (int)(d >> 8 & 255), (int)(d >> 16 & 255)};
            hole |= !p[j].a, had += dist2(c, p[j]);
        }
        const bool must = hole || (a1 && !(__builtin_bswap64(enc[i * at]) >> 33 & 1));
        if (must || had) {
            const u32 idx = idxs[i];
            Colours c = {{}, {}, hole};
            for (int j = 0; j < 16; j++) c.at[j] = (u8)(idx >> (2 * j) & 3), c.c[c.at[j]] = p[j];
            int e = must ? 1 << 30 : had;
            const u64 v = encode_a1(c, e);
            if (must || e < had) enc[i * at] = __builtin_bswap64(v);
        }
        k = {key, enc[i * at]};
    }
}

void blocks(u8 *data, size_t bytes, int format) {
    static thread_local std::vector<Known> known_rgb[2] = {std::vector<Known>(CACHE_N), std::vector<Known>(CACHE_N)};
    static thread_local std::vector<Known> known_alpha[2] = {std::vector<Known>(CACHE_N), std::vector<Known>(CACHE_N)};
    const size_t eb = format == OSK_TEX_UBC1 || format == OSK_TEX_UBC4 ? 8 : 16, total = bytes / eb;
    constexpr size_t RUN = 256;
    std::vector<u32> img(RUN * 16), img2(RUN * 16), img3(RUN * 16);
    std::vector<u64> enc(RUN * 2), tmp(RUN * 2);
    std::vector<Px> px(RUN * 16), px2(RUN * 16);
    u64 keys[RUN], keys2[RUN], akeys[RUN], akeys3[RUN];
    u32 idxs[RUN], idxs2[RUN];
    size_t map1[RUN], map2[RUN], map3[RUN];

    for (size_t at = 0; at < total; at += RUN) {
        const size_t n = std::min(RUN, total - at);
        u8 *src = data + at * eb;
        if (format == OSK_TEX_UBC4 || format == OSK_TEX_UBC5) {
            const size_t w = n * 4;
            for (size_t i = 0; i < n; i++) {
                const u8 *b = src + i * eb;
                u8 r[16], g[16];
                alpha_ramp(b, r);
                if (format == OSK_TEX_UBC5) alpha_ramp(b + 8, g);
                for (int k = 0; k < 16; k++)
                    img[(size_t)(k >> 2) * w + i * 4 + (size_t)(k & 3)] = (u32)(format == OSK_TEX_UBC5 ? g[k] : 0) << 8 | (u32)r[k] << 16 | 0xFF000000u;
            }
            if (format == OSK_TEX_UBC4) CompressEacR(img.data(), enc.data(), (u32)n, w);
            else CompressEacRg(img.data(), enc.data(), (u32)n, w);
            std::memcpy(src, enc.data(), n * eb);
            continue;
        }
        if (format == OSK_TEX_UBC1) {
            auto &kr = known_rgb[1];
            size_t m = 0;
            u8 cbuf[RUN][16][4];
            for (size_t i = 0; i < n; i++) {
                const u8 *b = src + i * 8;
                u64 key;
                std::memcpy(&key, b, 8);
                const u32 idx = (u32)(key >> 32);
                const bool single = idx == (idx & 3) * 0x55555555u;
                u8 c[16][4];
                if (single) {
                    oska::bc1_decode_block(b, c, false);
                    key = 0xFFFFFFFF00000000u | (u32)c[0][0] | (u32)c[0][1] << 8 | (u32)c[0][2] << 16 | (u32)c[0][3] << 24;
                }
                const Known &k = kr[cache_slot(key)];
                if (k.dxt == key) { enc[i] = k.etc; continue; }
                if (!single) oska::bc1_decode_block(b, c, false);
                std::memcpy(cbuf[m], c, sizeof c);
                map1[m] = i, keys[m] = key, idxs[m] = idx, m++;
            }
            if (m) {
                const size_t w = m * 4;
                for (size_t j = 0; j < m; j++)
                    for (int k = 0; k < 16; k++) {
                        const u8 *p = cbuf[j][k];
                        px[j * 16 + (size_t)k] = {p[0], p[1], p[2], p[3]};
                        img[(size_t)(k >> 2) * w + j * 4 + (size_t)(k & 3)] = (u32)p[2] | (u32)p[1] << 8 | (u32)p[0] << 16 | (u32)p[3] << 24;
                    }
                CompressEtc2Rgb(img.data(), tmp.data(), (u32)m, w, false);
                closer_batch(tmp.data(), 1, keys, idxs, px, m, true, kr);
                for (size_t j = 0; j < m; j++) enc[map1[j]] = tmp[j];
            }
            std::memcpy(src, enc.data(), n * 8);
            continue;
        }
        // UBC2 / UBC3: alpha (8 bytes) and RGB (8 bytes) cached independently; never compress RGB twice.
        auto &kr = known_rgb[0];
        auto &ka = known_alpha[format == OSK_TEX_UBC3];
        size_t mb = 0, mr = 0, ma = 0; // both miss, rgb-only miss, alpha-only miss
        u8 cb[RUN][16][4], cr[RUN][16][4], ca[RUN][16];
        for (size_t i = 0; i < n; i++) {
            const u8 *b = src + i * 16;
            u64 akey, rkey;
            std::memcpy(&akey, b, 8);
            std::memcpy(&rkey, b + 8, 8);
            bool need_a = false, need_r = false;
            u8 a[16];
            if (akey == 0) {
                enc[i * 2] = 0;
            } else {
                Known &k = ka[cache_slot(akey)];
                if (k.dxt == akey) {
                    enc[i * 2] = k.etc;
                } else {
                    if (format == OSK_TEX_UBC3) alpha_ramp(b, a);
                    else for (int q = 0; q < 16; q++) a[q] = (u8)((b[q >> 1] >> ((q & 1) * 4) & 15) * 17);
                    bool same = true;
                    for (int q = 1; q < 16; q++) same &= (a[q] == a[0]);
                    if (same) { enc[i * 2] = (u64)a[0]; k = {akey, (u64)a[0]}; }
                    else need_a = true;
                }
            }
            const u32 ridx = (u32)(rkey >> 32);
            const bool rsingle = ridx == (ridx & 3) * 0x55555555u;
            u8 c[16][4];
            if (rsingle) {
                oska::bc1_decode_block(b + 8, c, true);
                rkey = 0xFFFFFFFF00000000u | (u32)c[0][0] | (u32)c[0][1] << 8 | (u32)c[0][2] << 16 | 0xFF000000u;
            }
            if (const Known &k = kr[cache_slot(rkey)]; k.dxt == rkey) {
                enc[i * 2 + 1] = k.etc;
            } else {
                if (!rsingle) oska::bc1_decode_block(b + 8, c, true);
                need_r = true;
            }
            if (need_a && need_r) {
                for (int q = 0; q < 16; q++) c[q][3] = a[q];
                std::memcpy(cb[mb], c, sizeof c);
                map1[mb] = i, akeys[mb] = akey, keys[mb] = rkey, idxs[mb] = ridx, mb++;
            } else if (need_r) {
                std::memcpy(cr[mr], c, sizeof c);
                map2[mr] = i, keys2[mr] = rkey, idxs2[mr] = ridx, mr++;
            } else if (need_a) {
                std::memcpy(ca[ma], a, 16);
                map3[ma] = i, akeys3[ma] = akey, ma++;
            }
        }
        if (mb) {
            const size_t w = mb * 4;
            for (size_t j = 0; j < mb; j++)
                for (int q = 0; q < 16; q++) {
                    const u8 *p = cb[j][q];
                    px[j * 16 + (size_t)q] = {p[0], p[1], p[2], 255};
                    img[(size_t)(q >> 2) * w + j * 4 + (size_t)(q & 3)] = (u32)p[2] | (u32)p[1] << 8 | (u32)p[0] << 16 | (u32)p[3] << 24;
                }
            CompressEtc2Rgba(img.data(), tmp.data(), (u32)mb, w, false);
            closer_batch(tmp.data() + 1, 2, keys, idxs, px, mb, false, kr);
            for (size_t j = 0; j < mb; j++) {
                enc[map1[j] * 2] = tmp[j * 2];
                enc[map1[j] * 2 + 1] = tmp[j * 2 + 1];
                ka[cache_slot(akeys[j])] = {akeys[j], tmp[j * 2]};
            }
        }
        if (mr) {
            const size_t w = mr * 4;
            for (size_t j = 0; j < mr; j++)
                for (int q = 0; q < 16; q++) {
                    const u8 *p = cr[j][q];
                    px2[j * 16 + (size_t)q] = {p[0], p[1], p[2], 255};
                    img2[(size_t)(q >> 2) * w + j * 4 + (size_t)(q & 3)] = (u32)p[2] | (u32)p[1] << 8 | (u32)p[0] << 16 | 0xFF000000u;
                }
            CompressEtc2Rgb(img2.data(), tmp.data(), (u32)mr, w, false);
            closer_batch(tmp.data(), 1, keys2, idxs2, px2, mr, false, kr);
            for (size_t j = 0; j < mr; j++) enc[map2[j] * 2 + 1] = tmp[j];
        }
        if (ma) {
            const size_t w = ma * 4;
            for (size_t j = 0; j < ma; j++)
                for (int q = 0; q < 16; q++)
                    img3[(size_t)(q >> 2) * w + j * 4 + (size_t)(q & 3)] = (u32)ca[j][q] << 24;
            CompressEtc2Rgba(img3.data(), tmp.data(), (u32)ma, w, false);
            for (size_t j = 0; j < ma; j++) {
                enc[map3[j] * 2] = tmp[j * 2];
                ka[cache_slot(akeys3[j])] = {akeys3[j], tmp[j * 2]};
            }
        }
        std::memcpy(src, enc.data(), n * 16);
    }
}

// Where block or texel (x, y) of w x h of them lies in a swizzled level (upstream's gxm_swizzle_index).
size_t swizzled(u32 x, u32 y, u32 w, u32 h) {
    const u32 m = std::min(w, h);
    size_t at = 0, k = 0;
    for (; (1u << k) < m; k++) at |= (size_t)(x >> k & 1) << (2 * k + 1) | (size_t)(y >> k & 1) << (2 * k);
    return at | (size_t)((w > h ? x : y) >> k) << (2 * k);
}

struct Way { float v[3]; };
Way unit(Way a) {
    const float l = std::sqrt(a.v[0] * a.v[0] + a.v[1] * a.v[1] + a.v[2] * a.v[2]);
    if (l < 1e-3f) return a;
    return {{a.v[0] / l, a.v[1] / l, a.v[2] / l}};
}

// Directions of the skin: the largest copy blurred by a texel, which takes the steps between its blocks away (it comes closer to the
// game's own larger picture that way, too), and every smaller one made from it instead of from the game's, whose steps double each time.
// Returns the texture as RGBA8, header and all.
std::vector<u8> smooth(const OskTextureHeader *t) {
    const u8 *data = (const u8 *)t + t->data_offset;
    u32 w = t->width, h = t->height;
    std::vector<Way> pic((size_t)w * h), side(pic.size());
    for (u32 y = 0; y < h; y += 4)
        for (u32 x = 0; x < w; x += 4) {
            u8 c[16][4];
            oska::bc1_decode_block(data + t->mip_offset[0] + swizzled(x / 4, y / 4, w / 4, h / 4) * 8, c, false);
            for (u32 k = 0; k < 16; k++)
                for (int i = 0; i < 3; i++) pic[(size_t)(y + k / 4) * w + x + k % 4].v[i] = c[k][i] / 127.5f - 1.f;
        }
    for (int axis = 0; axis < 2; axis++) {
        for (u32 y = 0; y < h; y++)
            for (u32 x = 0; x < w; x++) {
                const Way &a = axis ? pic[(size_t)(y ? y - 1 : 0) * w + x] : pic[(size_t)y * w + (x ? x - 1 : 0)];
                const Way &b = pic[(size_t)y * w + x], &c = axis ? pic[(size_t)std::min(y + 1, h - 1) * w + x] : pic[(size_t)y * w + std::min(x + 1, w - 1)];
                for (int i = 0; i < 3; i++) side[(size_t)y * w + x].v[i] = (a.v[i] + 2 * b.v[i] + c.v[i]) / 4;
            }
        pic.swap(side);
    }
    OskTextureHeader n = *t;
    n.format = OSK_TEX_RGBA8, n.data_offset = sizeof n, n.data_size = 0;
    std::vector<u8> out(sizeof n);
    for (u32 l = 0; l < t->mip_count; l++) {
        for (Way &a : pic) a = unit(a);
        n.mip_offset[l] = n.data_size, n.data_size += w * h * 4;
        out.resize(sizeof n + n.data_size);
        u8 *level = &out[sizeof n + n.mip_offset[l]];
        for (u32 y = 0; y < h; y++)
            for (u32 x = 0; x < w; x++) {
                u8 *g = level + swizzled(x, y, w, h) * 4;
                for (int i = 0; i < 3; i++) g[i] = (u8)clamp255((int)std::lround((pic[(size_t)y * w + x].v[i] + 1) * 127.5f));
                g[3] = 255;
            }
        const u32 W = std::max(1u, w / 2), H = std::max(1u, h / 2);
        std::vector<Way> half((size_t)W * H);
        for (u32 y = 0; y < H; y++)
            for (u32 x = 0; x < W; x++)
                for (int i = 0; i < 3; i++)
                    half[(size_t)y * W + x].v[i] = (pic[(size_t)std::min(2 * y, h - 1) * w + std::min(2 * x, w - 1)].v[i] + pic[(size_t)std::min(2 * y, h - 1) * w + std::min(2 * x + 1, w - 1)].v[i] +
                                                    pic[(size_t)std::min(2 * y + 1, h - 1) * w + std::min(2 * x, w - 1)].v[i] + pic[(size_t)std::min(2 * y + 1, h - 1) * w + std::min(2 * x + 1, w - 1)].v[i]) / 4;
        pic.swap(half), w = W, h = H;
    }
    n.face_size = n.data_size;
    std::memcpy(out.data(), &n, sizeof n);
    return out;
}

bool is_bc(u32 f) { return f >= OSK_TEX_UBC1 && f <= OSK_TEX_UBC5; }
} // namespace

void osk_etc2(std::vector<u8> &texture, const std::string &name) {
    if (texture.size() < sizeof(OskTextureHeader)) return;
    const OskTextureHeader t = *(const OskTextureHeader *)texture.data();
    if (t.magic != OSK_TEXTURE_MAGIC || !is_bc(t.format) || t.flags & OSK_TEXF_CUBE || (u64)t.data_offset + t.data_size > texture.size()) return;
    const bool skin = name.size() > 8 && !name.compare(name.size() - 8, 8, "_msn.dds");
    if (skin && t.format == OSK_TEX_UBC1 && t.layout == OSK_TEX_LAYOUT_SWIZZLED && t.width >= 4 && t.height >= 4) texture = smooth((const OskTextureHeader *)texture.data());
    else blocks(texture.data() + t.data_offset, t.data_size, t.format);
}

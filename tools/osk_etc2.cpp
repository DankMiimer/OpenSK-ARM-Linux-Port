// osk-etc2: rewrites the DXT textures inside converted OpenSK paks (*.osk) as ETC2 / EAC, which Mali GPUs can sample. In place:
// every 4 x 4 block keeps its size and its position, so nothing else in the pak changes. Only the skin's directions move (below).
//
//   osk-etc2 [--jobs N] [--verify] DATA_FOLDER
//
//   UBC1 -> ETC2 RGB8 with 1-bit alpha   UBC2, UBC3 -> ETC2 RGBA8   UBC4 -> EAC R11   UBC5 -> EAC RG11
//
// Cube maps stay as they are. A pak that has been rewritten is marked in its header (reserved[4]), so the tool can be run again.
// When all are done, etc2.txt in the folder tells the renderer. Encoder: etcpak (BSD-3-Clause), plus the blocks it has none for:
// one-bit alpha leaves no room for ETC's "individual" blocks, and blocks with holes have a coding of their own. That second encoder
// also tries every other block and is kept where it comes closer: etcpak turns a grey of (62, 64, 62) into (59, 68, 59), and the
// game multiplies some of its greys by four, so that everybody's face was green.
//
// The maps with the directions of a face's or a body's skin (*_msn.dds, some forty) are smoothed and stored without compression, at
// the end of the pak. DXT1 has four colours on a line for 4 x 4 texels, which is too few for a direction that turns slowly: every
// block is a flat patch, and the smaller the copy, the larger the patch. A lamp from the side drew a line down the middle of a
// forehead, a nose and a chin. ETC2 brings half of those steps back. See smooth().
#include <fcntl.h>
#include <osk/pak.h>
#include <osk/textail.h>
#include <osk/texture.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Decode.hpp"
#include "ProcessRGB.hpp"
#include "bc_codec.h"

namespace {
constexpr u32 DONE = 0x32435445u; // "ETC2"
bool g_verify;
std::mutex g_lock;
double g_error[6];
u64 g_texels[6];

struct Px { u8 r, g, b, a; };

int dist2(const int *a, const Px &p) { const int r = a[0] - p.r, g = a[1] - p.g, b = a[2] - p.b; return 2 * r * r + 3 * g * g + 2 * b * b; }
int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

const int k_mod[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
const int k_dist[8] = {3, 6, 11, 16, 23, 32, 41, 64};

// Which of the four paints each texel takes; index 2 is the hole when there is one. Returns the error.
int choose(const int paint[4][3], const Px *px, const u8 *which, int n, bool holes, u8 *sel) {
    int e = 0;
    for (int i = 0; i < n; i++) {
        const Px &p = px[which[i]];
        if (holes && !p.a) { sel[which[i]] = 2; continue; }
        int best = 1 << 30, at = 0;
        for (int k = 0; k < 4; k++) {
            if (holes && k == 2) continue;
            const int d = dist2(paint[k], p);
            if (d < best) best = d, at = k;
        }
        sel[which[i]] = (u8)at, e += best;
    }
    return e;
}

u64 planes(const u8 *sel) { // texel y * 4 + x -> bit x * 4 + y of both planes
    u64 v = 0;
    for (int x = 0; x < 4; x++)
        for (int y = 0; y < 4; y++) {
            const u64 s = sel[y * 4 + x];
            v |= (s & 1u) << (x * 4 + y) | (s >> 1) << (x * 4 + y + 16);
        }
    return v;
}

// A block of the format with one-bit alpha, any texels. px in rows.
u64 encode_a1(const Px *px, int &error) {
    bool holes = false, any = false;
    for (int i = 0; i < 16; i++) px[i].a ? any = true : holes = true;
    const u64 opaque = holes ? 0 : 1ull << 33;
    int best = 1 << 30;
    u64 out = 0;
    u8 sel[16];
    static const u8 all[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    if (!any) {
        std::memset(sel, 2, 16);
        error = 0;
        return planes(sel);
    }
    // two halves; for each, every table with the mean colour taken for each of its four steps
    for (int flip = 0; flip < 2; flip++) {
        struct Try { int c[3], t, e; u8 s[8]; } best_of[2] = {}, list[2][32];
        u8 half[2][8];
        int nh[2] = {0, 0}, seen[2];
        for (int i = 0; i < 16; i++) { const int h = flip ? i >= 8 : (i & 3) >= 2; half[h][nh[h]++] = (u8)i; }
        for (int h = 0; h < 2; h++) {
            int s[3] = {0, 0, 0}, n = 0;
            for (int i = 0; i < 8; i++) { const Px &p = px[half[h][i]]; if (p.a) s[0] += p.r, s[1] += p.g, s[2] += p.b, n++; }
            seen[h] = n, best_of[h].e = 1 << 30;
            for (int t = 0; t < 8; t++) {
                const int m[4] = {holes ? 0 : k_mod[t][0], k_mod[t][1], -k_mod[t][0], -k_mod[t][1]};
                for (int q = 0; q < 4; q++) {
                    Try &y = list[h][t * 4 + q];
                    int paint[4][3];
                    y.t = t;
                    for (int k = 0; k < 3; k++) {
                        const int want = n ? s[k] - m[q] * n : 0;
                        y.c[k] = n ? clamp255((want * 2 + n) / (2 * n)) * 31 + 127 : 0, y.c[k] /= 255;
                        for (int i = 0; i < 4; i++) paint[i][k] = clamp255((y.c[k] << 3 | y.c[k] >> 2) + m[i]);
                    }
                    u8 of[16];
                    y.e = choose(paint, px, half[h], 8, holes, of);
                    for (int i = 0; i < 8; i++) y.s[i] = of[half[h][i]];
                    if (y.e < best_of[h].e) best_of[h] = y;
                }
            }
        }
        auto fits = [](const Try &x, const Try &y) { // -4..3 apart
            for (int k = 0; k < 3; k++) if (y.c[k] - x.c[k] > 3 || y.c[k] - x.c[k] < -4) return false;
            return true;
        };
        for (int h = 0; h < 2; h++) // all holes: any colour does
            if (!seen[h]) std::memcpy(best_of[h].c, best_of[!h].c, sizeof best_of[h].c);
        if (best_of[0].e + best_of[1].e >= best) continue;
        if (!fits(best_of[0], best_of[1])) {
            int e = 1 << 30;
            Try two[2] = {};
            for (const Try &x : list[0]) {
                if (x.e >= e) continue;
                for (const Try &y : list[1])
                    if (x.e + y.e < e && fits(x, y)) e = x.e + y.e, two[0] = x, two[1] = y;
            }
            if (e >= best) continue;
            best_of[0] = two[0], best_of[1] = two[1];
        }
        const Try &x = best_of[0], &y = best_of[1];
        for (int i = 0; i < 8; i++) sel[half[0][i]] = x.s[i], sel[half[1][i]] = y.s[i];
        best = x.e + y.e, out = opaque | (u64)flip << 32 | (u64)x.t << 37 | (u64)y.t << 34 | planes(sel);
        for (int k = 0; k < 3; k++) out |= (u64)x.c[k] << (59 - 8 * k) | (u64)((y.c[k] - x.c[k]) & 7) << (56 - 8 * k);
    }
    if (best == 0) { error = 0; return out; }
    // two colours with a distance around one (T) or both (H) of them
    int lo = -1, hi = -1, far = -1;
    for (int i = 0; i < 16; i++) // the two texels that are furthest apart
        for (int j = i + 1; j < 16; j++) {
            if (!px[i].a || !px[j].a) continue;
            const int c[3] = {px[i].r, px[i].g, px[i].b}, d = dist2(c, px[j]);
            if (d > far) far = d, lo = i, hi = j;
        }
    if (lo < 0) { error = best; return out; }
    float m[2][3] = {{(float)px[lo].r, (float)px[lo].g, (float)px[lo].b}, {(float)px[hi].r, (float)px[hi].g, (float)px[hi].b}};
    for (int it = 0; it < 4; it++) {
        float s[2][3] = {}, n[2] = {0, 0};
        for (int i = 0; i < 16; i++) {
            if (!px[i].a) continue;
            float d[2];
            for (int k = 0; k < 2; k++) d[k] = 3 * std::pow(m[k][0] - px[i].r, 2.f) + 6 * std::pow(m[k][1] - px[i].g, 2.f) + std::pow(m[k][2] - px[i].b, 2.f);
            const int k = d[1] < d[0];
            s[k][0] += px[i].r, s[k][1] += px[i].g, s[k][2] += px[i].b, n[k]++;
        }
        for (int k = 0; k < 2; k++)
            if (n[k] > 0) for (int c = 0; c < 3; c++) m[k][c] = s[k][c] / n[k];
    }
    int q[2][3];
    for (int k = 0; k < 2; k++)
        for (int c = 0; c < 3; c++) q[k][c] = std::min(15, (int)(m[k][c] * 15.f / 255.f + 0.5f));
    for (int order = 0; order < 2; order++) {
        const int *a = q[order], *b = q[!order];
        const int na = a[0] << 8 | a[1] << 4 | a[2], nb = b[0] << 8 | b[1] << 4 | b[2];
        for (int d = 0; d < 8; d++) {
            int paint[4][3];
            for (int c = 0; c < 3; c++) {
                const int A = a[c] * 17, B = b[c] * 17;
                paint[0][c] = A, paint[1][c] = clamp255(B + k_dist[d]), paint[2][c] = B, paint[3][c] = clamp255(B - k_dist[d]);
            }
            int e = choose(paint, px, all, 16, holes, sel);
            if (e < best) {
                const int hi2 = a[0] >> 2, lo2 = a[0] & 3; // red runs over: that says T
                u64 v = opaque | (u64)(hi2 + lo2 > 3 ? 7 : 0) << 61 | (u64)hi2 << 59 | (u64)(hi2 + lo2 > 3 ? 0 : 1) << 58 | (u64)lo2 << 56;
                v |= (u64)a[1] << 52 | (u64)a[2] << 48 | (u64)b[0] << 44 | (u64)b[1] << 40 | (u64)b[2] << 36 | (u64)(d >> 1) << 34 | (u64)(d & 1) << 32;
                best = e, out = v | planes(sel);
            }
            if ((na >= nb) != (d & 1)) continue; // the order of the colours is the distance's last bit
            for (int c = 0; c < 3; c++) {
                const int A = a[c] * 17, B = b[c] * 17;
                paint[0][c] = clamp255(A + k_dist[d]), paint[1][c] = clamp255(A - k_dist[d]), paint[2][c] = clamp255(B + k_dist[d]), paint[3][c] = clamp255(B - k_dist[d]);
            }
            e = choose(paint, px, all, 16, holes, sel);
            if (e < best) {
                const int g3 = a[1] >> 1, x = (a[1] & 1) << 1 | a[2] >> 3, y = (a[2] & 7) >> 1; // green runs over: H
                u64 v = opaque | (u64)(g3 >= 4) << 63 | (u64)a[0] << 59 | (u64)g3 << 56 | (u64)(x + y > 3 ? 7 : 0) << 53 | (u64)x << 51;
                v |= (u64)(x + y > 3 ? 0 : 1) << 50 | (u64)(a[2] & 7) << 47 | (u64)b[0] << 43 | (u64)b[1] << 39 | (u64)b[2] << 35;
                v |= (u64)(d >> 2) << 34 | (u64)(d >> 1 & 1) << 32;
                best = e, out = v | planes(sel);
            }
        }
    }
    error = best;
    return out;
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

// Takes the second encoder's block where it is closer to the picture than etcpak's. at: every so many words. a1: the format with
// one-bit alpha, which cannot hold all that etcpak makes.
void closer(u64 *enc, size_t at, const std::vector<Px> &px, size_t n, bool a1) {
    std::vector<u64> in(n);
    std::vector<u32> back(n * 16);
    for (size_t i = 0; i < n; i++) in[i] = enc[i * at];
    DecodeRGB(in.data(), back.data(), (int)n * 4, 4);
    for (size_t i = 0; i < n; i++) {
        const Px *p = &px[i * 16];
        bool hole = false;
        int had = 0, e = 0;
        for (int k = 0; k < 16; k++) {
            const u32 d = back[(size_t)(k >> 2) * n * 4 + i * 4 + (size_t)(k & 3)];
            const int c[3] = {(int)(d & 255), (int)(d >> 8 & 255), (int)(d >> 16 & 255)};
            hole |= !p[k].a, had += dist2(c, p[k]);
        }
        const bool must = hole || (a1 && !(__builtin_bswap64(enc[i * at]) >> 33 & 1));
        if (!must && had == 0) continue;
        const u64 v = encode_a1(p, e);
        if (must || e < had) enc[i * at] = __builtin_bswap64(v);
    }
}

void blocks(u8 *data, size_t bytes, int format) {
    const size_t eb = format == OSK_TEX_UBC1 || format == OSK_TEX_UBC4 ? 8 : 16, total = bytes / eb;
    constexpr size_t RUN = 256;
    std::vector<u32> img(RUN * 16), back(RUN * 16);
    std::vector<u64> enc(RUN * 2);
    double err = 0;
    for (size_t at = 0; at < total; at += RUN) {
        const size_t n = std::min(RUN, total - at), w = n * 4;
        u8 *src = data + at * eb;
        std::vector<Px> px(n * 16);
        for (size_t i = 0; i < n; i++) {
            const u8 *b = src + i * eb;
            u8 c[16][4], r[16], g[16];
            if (format == OSK_TEX_UBC4 || format == OSK_TEX_UBC5) {
                alpha_ramp(b, r);
                if (format == OSK_TEX_UBC5) alpha_ramp(b + 8, g);
                for (int k = 0; k < 16; k++) c[k][0] = r[k], c[k][1] = format == OSK_TEX_UBC5 ? g[k] : 0, c[k][2] = 0, c[k][3] = 255;
            } else {
                oska::bc1_decode_block(format == OSK_TEX_UBC1 ? b : b + 8, c, format != OSK_TEX_UBC1);
                if (format == OSK_TEX_UBC3) { alpha_ramp(b, r); for (int k = 0; k < 16; k++) c[k][3] = r[k]; }
                if (format == OSK_TEX_UBC2) for (int k = 0; k < 16; k++) c[k][3] = (u8)((b[k >> 1] >> ((k & 1) * 4) & 15) * 17);
            }
            for (int k = 0; k < 16; k++) {
                px[i * 16 + (size_t)k] = {c[k][0], c[k][1], c[k][2], c[k][3]};
                img[(size_t)(k >> 2) * w + i * 4 + (size_t)(k & 3)] = (u32)c[k][2] | (u32)c[k][1] << 8 | (u32)c[k][0] << 16 | (u32)c[k][3] << 24; // BGRA
            }
        }
        if (format == OSK_TEX_UBC1) {
            CompressEtc2Rgb(img.data(), enc.data(), (u32)n, w, false);
            closer(enc.data(), 1, px, n, true);
        } else if (format == OSK_TEX_UBC4) CompressEacR(img.data(), enc.data(), (u32)n, w);
        else if (format == OSK_TEX_UBC5) CompressEacRg(img.data(), enc.data(), (u32)n, w);
        else {
            CompressEtc2Rgba(img.data(), enc.data(), (u32)n, w, false);
            for (Px &p : px) p.a = 255; // the colours have a block of their own, without holes
            closer(enc.data() + 1, 2, px, n, false);
        }
        if (g_verify) {
            if (format == OSK_TEX_UBC1) DecodeRGB(enc.data(), back.data(), (int)w, 4);
            else if (format == OSK_TEX_UBC4) DecodeR(enc.data(), back.data(), (int)w, 4);
            else if (format == OSK_TEX_UBC5) DecodeRG(enc.data(), back.data(), (int)w, 4);
            else DecodeRGBA(enc.data(), back.data(), (int)w, 4);
            for (size_t i = 0; i < n * 16; i++) {
                const Px &p = px[i];
                const size_t block = i / 16, k = i % 16;
                if (format == OSK_TEX_UBC1) { // blocks with holes are not for this decoder
                    bool hole = false;
                    for (int j = 0; j < 16; j++) hole |= !px[block * 16 + (size_t)j].a;
                    if (hole) continue;
                }
                const u32 d = back[(k >> 2) * w + block * 4 + (k & 3)];
                const int r = (int)(d & 255) - p.r, g = (int)(d >> 8 & 255) - p.g, bl = (int)(d >> 16 & 255) - p.b;
                err += format == OSK_TEX_UBC4 ? 3. * r * r : format == OSK_TEX_UBC5 ? 1.5 * (r * r + g * g) : (double)(r * r + g * g + bl * bl);
            }
        }
        std::memcpy(src, enc.data(), n * eb);
    }
    std::lock_guard<std::mutex> l(g_lock);
    g_error[format] += err, g_texels[format] += total * 16;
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

struct Job { u8 *data; size_t bytes; int format; };

bool pak(const std::filesystem::path &path, unsigned jobs) {
    const int fd = open(path.c_str(), O_RDWR);
    struct stat st;
    if (fd < 0 || fstat(fd, &st)) { std::perror(path.c_str()); return false; }
    if ((size_t)st.st_size < sizeof(OskPakHeader)) { close(fd); return true; }
    u8 *p = (u8 *)mmap(nullptr, (size_t)st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) { std::perror(path.c_str()); return false; }
    OskPakHeader *h = (OskPakHeader *)p;
    std::vector<Job> todo;
    size_t bytes = 0, cubes = 0;
    if (h->magic == OSK_PAK_MAGIC && h->version == OSK_PAK_VERSION && h->reserved[4] == DONE) { munmap(p, (size_t)st.st_size); return true; }
    if (h->magic == OSK_PAK_MAGIC && h->version == OSK_PAK_VERSION && h->toc_offset + h->entry_count * sizeof(OskPakEntry) <= (u64)st.st_size) {
        const OskPakEntry *e = (const OskPakEntry *)(p + h->toc_offset);
        std::vector<u32> skins;
        for (u32 i = 0; i < h->entry_count; i++) {
            if (e[i].flags & OSK_PAK_F_LZ4 || e[i].size < 64 || e[i].offset + e[i].size > (u64)st.st_size) continue;
            u8 *d = p + e[i].offset;
            if (e[i].size >= sizeof(OskTextureHeader) && *(u32 *)d == OSK_TEXTURE_MAGIC) {
                const OskTextureHeader *t = (const OskTextureHeader *)d;
                if (!is_bc(t->format)) continue;
                if (t->flags & OSK_TEXF_CUBE) { cubes++; continue; }
                if ((u64)t->data_offset + t->data_size > e[i].size) { std::fprintf(stderr, "%s: texture %u is cut off\n", path.c_str(), i); continue; }
                bool skin = false;
                if (h->names_offset && e[i].name_offset != 0xFFFFFFFFu && h->names_offset + e[i].name_offset < (u64)st.st_size) {
                    const char *name = (const char *)p + h->names_offset + e[i].name_offset;
                    const size_t n = strnlen(name, (size_t)st.st_size - h->names_offset - e[i].name_offset);
                    skin = n > 8 && !std::memcmp(name + n - 8, "_msn.dds", 8) && t->format == OSK_TEX_UBC1 && t->layout == OSK_TEX_LAYOUT_SWIZZLED && t->width >= 4 && t->height >= 4;
                }
                if (skin) skins.push_back(i);
                todo.push_back({d + t->data_offset, t->data_size, t->format});
            } else if (e[i].type == OSK_ASSET_TEXTAIL) {
                const OskTexTailHeader *t = (const OskTexTailHeader *)d;
                const OskTexTailEntry *q = (const OskTexTailEntry *)(d + t->entry_offset);
                for (u32 k = 0; k < t->entry_count; k++)
                    if (is_bc(q[k].format) && !(q[k].flags & OSK_TEXF_CUBE)) todo.push_back({d + t->data_offset + q[k].tail_offset, q[k].tail_size, q[k].format});
            }
        }
        std::sort(todo.begin(), todo.end(), [](const Job &a, const Job &b) { return a.data < b.data; }); // entries may share their data
        todo.erase(std::unique(todo.begin(), todo.end(), [](const Job &a, const Job &b) { return a.data == b.data; }), todo.end());
        for (const Job &j : todo) bytes += j.bytes;
        // the skins' larger copies go behind everything else; their old places stay as they are
        std::vector<OskPakEntry> moved;
        std::vector<u8> more;
        const size_t align = OSK_PAK_DATA_ALIGN, end = ((size_t)st.st_size + align - 1) / align * align;
        for (u32 i : skins) {
            const std::vector<u8> v = smooth((const OskTextureHeader *)(p + e[i].offset));
            more.resize((more.size() + align - 1) / align * align);
            moved.push_back(e[i]);
            moved.back().offset = end + more.size(), moved.back().size = moved.back().raw_size = (u32)v.size();
            more.insert(more.end(), v.begin(), v.end());
        }
        if (!more.empty()) { // written before the table that leads to it
            FILE *f = std::fopen(path.c_str(), "r+b");
            const bool ok = f && !std::fseek(f, (long)end, SEEK_SET) && std::fwrite(more.data(), 1, more.size(), f) == more.size();
            if ((f && std::fclose(f)) || !ok) { std::perror(path.c_str()); munmap(p, (size_t)st.st_size); return false; }
            for (size_t k = 0; k < skins.size(); k++) ((OskPakEntry *)(p + h->toc_offset))[skins[k]] = moved[k];
        }
        std::atomic<size_t> next{0};
        std::vector<std::thread> pool;
        for (unsigned t = 0; t < jobs; t++)
            pool.emplace_back([&] { for (size_t i; (i = next++) < todo.size();) blocks(todo[i].data, todo[i].bytes, todo[i].format); });
        for (auto &t : pool) t.join();
        h->reserved[4] = DONE;
        std::printf("%-28s %6zu textures, %5zu MB%s%s\n", path.filename().c_str(), todo.size(), bytes >> 20, cubes ? (" (" + std::to_string(cubes) + " cube maps left)").c_str() : "",
                    skins.empty() ? "" : (" (" + std::to_string(skins.size()) + " maps of skin smoothed)").c_str());
        std::fflush(stdout);
    }
    munmap(p, (size_t)st.st_size);
    return true;
}

// The converter's list of the files has their sizes, and the game compares.
bool sizes(const std::filesystem::path &dir) {
    const std::filesystem::path path = dir / "opensk_manifest.txt";
    FILE *f = std::fopen(path.c_str(), "r");
    if (!f) return true;
    std::string all, was;
    char line[1024], name[512];
    unsigned long long size;
    while (std::fgets(line, sizeof line, f)) {
        was += line;
        std::error_code e;
        if (std::sscanf(line, "file %511s %llu", name, &size) == 2) {
            const auto now = std::filesystem::file_size(dir / name, e);
            if (!e && now != size) std::snprintf(line, sizeof line, "file %s %llu\n", name, (unsigned long long)now);
        }
        all += line;
    }
    std::fclose(f);
    if (all == was) return true;
    if (!(f = std::fopen(path.c_str(), "w"))) { std::perror(path.c_str()); return false; }
    const bool ok = std::fwrite(all.data(), 1, all.size(), f) == all.size();
    return !std::fclose(f) && ok;
}
} // namespace

int main(int argc, char **argv) {
    unsigned jobs = std::max(1u, std::thread::hardware_concurrency());
    std::string dir;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "--jobs" && i + 1 < argc) jobs = (unsigned)std::max(1, std::atoi(argv[++i]));
        else if (a == "--verify") g_verify = true;
        else dir = a;
    }
    if (dir.empty()) { std::fprintf(stderr, "usage: osk-etc2 [--jobs N] [--verify] DATA_FOLDER\n"); return 2; }
    std::vector<std::filesystem::path> paks;
    for (const auto &e : std::filesystem::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == ".osk") paks.push_back(e.path());
    std::sort(paks.begin(), paks.end());
    bool ok = !paks.empty();
    for (const auto &p : paks) ok &= pak(p, jobs);
    ok = ok && sizes(dir);
    if (g_verify)
        for (int f = 1; f < 6; f++)
            if (g_texels[f]) std::printf("UBC%d: %.1f dB\n", f, 10 * std::log10(255. * 255. * 3. * (double)g_texels[f] / std::max(1., g_error[f])));
    if (!ok) return 1;
    FILE *f = std::fopen((std::filesystem::path(dir) / "etc2.txt").c_str(), "w");
    if (!f) return 1;
    std::fputs("The textures of the paks in this folder are ETC2 (osk-etc2).\n", f);
    return std::fclose(f) ? 1 : 0;
}

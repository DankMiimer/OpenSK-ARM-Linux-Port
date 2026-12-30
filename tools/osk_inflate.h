/* osk_inflate.h - unpacks what lies whole in memory (a file of an archive, a record of a plugin) in less than half of zlib's time on a
 * Cortex-A53: 64 bits at a time, several letters to a look. Whatever is not as it should be goes to zlib, which has the last word.
 * MIT, as the rest of this port. */
#pragma once
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

enum { KES_LT = 11, KES_DT = 8, KES_LIT = 1u << 31, KES_ODD = 1u << 15, KES_END = 1u << 14 };
/* an entry: bits 0-7 what it takes in all, 8-11 of that the code alone; from 16 up the letter, the length or the distance to add to.
 * KES_ODD: the end, nothing (0), or where a further table begins, with its bits in 8-11 */

/* one table from the lengths of its codes; 0: not a proper code */
static int kes_table(uint32_t *t, unsigned bits, unsigned room, const uint8_t *len, unsigned n, const uint32_t *what) {
    unsigned count[16] = {0}, at[16], code = 0, used = 1u << bits, most = 0;
    uint16_t sorted[320];
    for (unsigned i = 0; i < n; i++) count[len[i]]++;
    count[0] = at[1] = 0;
    int left = 1;
    for (unsigned l = 1; l < 16; l++) {
        left = left * 2 - (int)count[l];
        if (left < 0) return 0;
        if (l < 15) at[l + 1] = at[l] + count[l];
        if (count[l]) most = l;
    }
    for (unsigned i = 0; i < n; i++)
        if (len[i]) sorted[at[len[i]]++] = (uint16_t)i;
    for (unsigned i = 0; i < used; i++) t[i] = KES_ODD;
    unsigned prefix = ~0u, sub = 0, sbits = 0, k = 0;
    for (unsigned l = 1; l <= most; l++)
        for (unsigned c = count[l]; c; c--) {
            const uint32_t w = what[sorted[k++]];
            if (l <= bits) {
                const uint32_t e = w + (l << 8) + l;
                for (unsigned i = code; i < 1u << bits; i += 1u << l) t[i] = e;
            } else {
                if ((code & ((1u << bits) - 1)) != prefix) {
                    prefix = code & ((1u << bits) - 1), sub = used, sbits = l - bits;
                    int more = (1 << sbits) - (int)c;
                    while (sbits + bits < most && more > 0) sbits++, more = more * 2 - (int)count[sbits + bits];
                    if ((used += 1u << sbits) > room) return 0;
                    for (unsigned i = sub; i < used; i++) t[i] = KES_ODD;
                    t[prefix] = sub << 16 | KES_ODD | sbits << 8 | bits;
                }
                const uint32_t e = w + ((l - bits) << 8) + (l - bits);
                for (unsigned i = code >> bits; i < 1u << sbits; i += 1u << (l - bits)) t[sub + i] = e;
            }
            unsigned b = 1u << (l - 1); /* the next code, its bits in reverse */
            while (code & b) b >>= 1;
            code = b ? (code & (b - 1)) + b : 0;
        }
    return 1;
}

static uint32_t kes_adler(const uint8_t *p, size_t n) {
    uint32_t a = 1, b = 0;
    while (n) {
        size_t k = n < 5536 ? n : 5536;
        n -= k;
#ifdef __aarch64__
        static const uint8_t by[16] = {16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
        const uint8x16_t what = vld1q_u8(by);
        uint32x4_t s = vdupq_n_u32(0), before = s, w = s; /* sums of the bytes, of those sums, of the bytes by their place */
        const uint32_t rows = (uint32_t)(k / 16);
        for (; k >= 16; k -= 16, p += 16) {
            const uint8x16_t v = vld1q_u8(p);
            before = vaddq_u32(before, s);
            s = vpadalq_u16(s, vpaddlq_u8(v));
            w = vpadalq_u16(w, vmlal_high_u8(vmull_u8(vget_low_u8(v), vget_low_u8(what)), v, what));
        }
        b += rows * 16 * a + 16 * vaddvq_u32(before) + vaddvq_u32(w), a += vaddvq_u32(s);
#else
        for (; k >= 32; k -= 32, p += 32) {
            uint32_t s = 0, w = 0;
            for (int i = 0; i < 32; i++) s += p[i], w += (uint32_t)(32 - i) * p[i];
            b += 32 * a + w, a += s;
        }
#endif
        for (; k; k--) b += a += *p++;
        a %= 65521, b %= 65521;
    }
    return b << 16 | a;
}

struct KesTables {
    uint32_t l[2400], d[1024], c[128], what_l[288], what_d[32], what_c[19]; /* (the most there can be: 2342 and 402) */
    int fixed; /* are those of the fixed code in l and d? */
};

static inline uint64_t kes_eight(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static int kes_inflate(struct KesTables *T, uint8_t *const dst, size_t dn, const uint8_t *in, size_t sn) {
    const uint8_t *const end = in + sn;
    uint8_t *out = dst, *const oend = dst + dn;
    uint64_t buf = 0;
    unsigned n = 0;
    if (sn < 6 || (in[0] & 15) != 8 || (in[0] << 8 | in[1]) % 31 || in[1] & 32) return 0;
    in += 2;
#define KES_SLOW() while (n <= 56 && in < end) buf |= (uint64_t)*in++ << n, n += 8
#define KES_FAST() (buf |= kes_eight(in) << n, in += (63 - n) >> 3, n |= 56)
#define KES_TAKE(e) (buf >>= (uint8_t)(e), n -= (uint8_t)(e))
#define KES_VALUE(e, was) (((e) >> 16) + (unsigned)(((was) & ((1ull << (uint8_t)(e)) - 1)) >> ((e) >> 8 & 15)))
    for (int last = 0; !last;) {
        KES_SLOW();
        if (n < 3) return 0;
        last = buf & 1;
        const unsigned kind = buf >> 1 & 3;
        buf >>= 3, n -= 3;
        if (kind == 3) return 0;
        if (kind == 0) {
            buf >>= n & 7, n &= ~7u;
            in -= n >> 3, buf = 0, n = 0; /* (whole bytes that were not used yet) */
            if (end - in < 4) return 0;
            const size_t k = in[0] | in[1] << 8;
            if ((k ^ (in[2] | in[3] << 8)) != 0xFFFF || (size_t)(end - in) < k + 4 || (size_t)(oend - out) < k) return 0;
            memcpy(out, in + 4, k), out += k, in += k + 4;
            continue;
        }
        if (kind == 1) {
            if (!T->fixed) {
                uint8_t len[288], dl[32];
                memset(len, 8, 144), memset(len + 144, 9, 112), memset(len + 256, 7, 24), memset(len + 280, 8, 8), memset(dl, 5, 32);
                if (!kes_table(T->l, KES_LT, 2400, len, 288, T->what_l) || !kes_table(T->d, KES_DT, 1024, dl, 32, T->what_d)) return 0;
                T->fixed = 1;
            }
        } else {
            static const uint8_t turn[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            uint8_t cl[19] = {0}, len[320];
            if (n < 14) return 0;
            const unsigned nl = (buf & 31) + 257, nd = (buf >> 5 & 31) + 1, nc = (buf >> 10 & 15) + 4;
            buf >>= 14, n -= 14;
            if (nl > 286 || nd > 30) return 0;
            for (unsigned i = 0; i < nc; i++) {
                if (n < 3) KES_SLOW();
                if (n < 3) return 0;
                cl[turn[i]] = buf & 7, buf >>= 3, n -= 3;
            }
            if (!kes_table(T->c, 7, 128, cl, 19, T->what_c)) return 0;
            for (unsigned i = 0; i < nl + nd;) {
                KES_SLOW();
                const uint32_t e = T->c[buf & 127];
                if (e & KES_ODD || n < (uint8_t)e + 7u) { if (e & KES_ODD || n < (uint8_t)e) return 0; }
                KES_TAKE(e);
                const unsigned s = e >> 16;
                if (s < 16) { len[i++] = (uint8_t)s; continue; }
                unsigned k = s == 16 ? 3 + (buf & 3) : s == 17 ? 3 + (buf & 7) : 11 + (buf & 127), b = s == 16 ? 2 : s == 17 ? 3 : 7;
                if (n < b || i + k > nl + nd || (s == 16 && !i)) return 0;
                const uint8_t v = s == 16 ? len[i - 1] : 0;
                buf >>= b, n -= b;
                while (k--) len[i++] = v;
            }
            T->fixed = 0;
            if (!len[256] || !kes_table(T->l, KES_LT, 2400, len, nl, T->what_l) || !kes_table(T->d, KES_DT, 1024, len + nl, nd, T->what_d)) return 0;
        }
        const uint32_t *const lt = T->l, *const dt = T->d;
        int over = 0;
        while (end - in >= 32 && oend - out >= 288) {
            KES_FAST();
            uint32_t e = lt[buf & ((1u << KES_LT) - 1)];
            if (e & KES_LIT) {
                KES_TAKE(e), *out++ = (uint8_t)(e >> 16), e = lt[buf & ((1u << KES_LT) - 1)];
                if (e & KES_LIT) {
                    KES_TAKE(e), *out++ = (uint8_t)(e >> 16), e = lt[buf & ((1u << KES_LT) - 1)];
                    if (e & KES_LIT) {
                        KES_TAKE(e), *out++ = (uint8_t)(e >> 16);
                        continue;
                    }
                }
                KES_FAST();
            }
            if (e & KES_ODD) {
                if (e >> 16 == 0) { /* the end, or no code */
                    if (!(e & KES_END)) return 0;
                    KES_TAKE(e), over = 1;
                    break;
                }
                KES_TAKE(e);
                e = lt[(e >> 16) + (buf & ((1u << (e >> 8 & 15)) - 1))];
                if (e & KES_LIT) {
                    KES_TAKE(e), *out++ = (uint8_t)(e >> 16);
                    continue;
                }
                if (e & KES_ODD) {
                    if (!(e & KES_END)) return 0;
                    KES_TAKE(e), over = 1;
                    break;
                }
            }
            uint64_t was = buf;
            KES_TAKE(e);
            const unsigned len = KES_VALUE(e, was);
            e = dt[buf & ((1u << KES_DT) - 1)];
            if (e & KES_ODD) {
                if (e >> 16 == 0) return 0;
                KES_TAKE(e);
                e = dt[(e >> 16) + (buf & ((1u << (e >> 8 & 15)) - 1))];
                if (e & KES_ODD) return 0;
            }
            was = buf;
            KES_TAKE(e);
            const size_t far = KES_VALUE(e, was);
            if (far > (size_t)(out - dst)) return 0;
            const uint8_t *from = out - far;
            uint8_t *const to = out + len;
            if (far >= 16) {
                do memcpy(out, from, 16), out += 16, from += 16; while (out < to);
            } else if (far >= 8) {
                do memcpy(out, from, 8), out += 8, from += 8; while (out < to);
            } else if (far == 1) {
                memset(out, *from, len);
            } else {
                do *out++ = *from++; while (out < to);
            }
            out = to;
        }
        while (!over) { /* near the ends: one at a time */
            KES_SLOW();
            uint32_t e = lt[buf & ((1u << KES_LT) - 1)];
            if (e & KES_ODD && e >> 16) {
                if (n < (uint8_t)e) return 0;
                KES_TAKE(e);
                e = lt[(e >> 16) + (buf & ((1u << (e >> 8 & 15)) - 1))];
            }
            if (n < (uint8_t)e) return 0;
            if (e & KES_LIT) {
                if (out == oend) return 0;
                KES_TAKE(e), *out++ = (uint8_t)(e >> 16);
                continue;
            }
            if (e & KES_ODD) {
                if (!(e & KES_END)) return 0;
                KES_TAKE(e);
                break;
            }
            uint64_t was = buf;
            KES_TAKE(e);
            unsigned len = KES_VALUE(e, was);
            KES_SLOW();
            e = dt[buf & ((1u << KES_DT) - 1)];
            if (e & KES_ODD) {
                if (e >> 16 == 0 || n < (uint8_t)e) return 0;
                KES_TAKE(e);
                e = dt[(e >> 16) + (buf & ((1u << (e >> 8 & 15)) - 1))];
            }
            if (e & KES_ODD || n < (uint8_t)e) return 0;
            was = buf;
            KES_TAKE(e);
            const size_t far = KES_VALUE(e, was);
            if (far > (size_t)(out - dst) || len > (size_t)(oend - out)) return 0;
            for (const uint8_t *from = out - far; len; len--) *out++ = *from++;
        }
    }
    in -= n >> 3;
    if (out != oend || end - in < 4) return 0;
    return kes_adler(dst, dn) == ((uint32_t)in[0] << 24 | in[1] << 16 | in[2] << 8 | in[3]);
#undef KES_SLOW
#undef KES_FAST
#undef KES_TAKE
#undef KES_VALUE
}

/* as zlib's uncompress(), for a size that is known */
static int kes_uncompress(Bytef *dst, uLongf *dn, const Bytef *src, uLong sn) {
    static __thread struct KesTables *T;
    if (!T) {
        static const uint16_t lb[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const uint8_t lx[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        T = (struct KesTables *)calloc(1, sizeof *T); /* (one for each thread, for as long as it lives) */
        if (!T) return uncompress(dst, dn, src, sn);
        for (unsigned i = 0; i < 288; i++) T->what_l[i] = i < 256 ? KES_LIT | i << 16 : i == 256 ? KES_ODD | KES_END : i < 286 ? (uint32_t)lb[i - 257] << 16 | lx[i - 257] : KES_ODD;
        for (unsigned i = 0, b = 1; i < 32; i++) {
            const unsigned x = i < 4 ? 0 : i / 2 - 1;
            T->what_d[i] = i < 30 ? b << 16 | x : KES_ODD;
            b += 1u << x;
        }
        for (unsigned i = 0; i < 19; i++) T->what_c[i] = i << 16;
    }
    if (kes_inflate(T, dst, *dn, src, sn)) return Z_OK;
    return uncompress(dst, dn, src, sn);
}

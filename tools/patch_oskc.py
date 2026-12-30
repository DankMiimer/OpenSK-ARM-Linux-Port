#!/usr/bin/env python3
"""What this port changes in upstream's converters, in a copy of the OpenSK-Vita checkout: patch_oskc.py COPY (tools/build_converters.sh)

  hud.osk, racemenu.osk   also with the pictures of an Xbox controller's buttons, and in twice as fine pixels: the port draws them twice
                          as large as a Vita, and they were made for a Vita's screen
  the menus' .oswf/.oswz  for the same reason: drawings and letters in 1.5 times as fine pixels (a pixel on a screen 720 wide)
  physics.osk             loose things as big as they are drawn: Havok keeps a hull smaller than its body by the thickness of its skin,
                          which upstream leaves off, so what was touched sank into tables by up to 3.5 units; and buckets, kettles and
                          baskets hollow (upstream stops at eight pieces)
  actors_npc.osk          with eyelids: the game shuts eyes by moving the points of the face (its morphs BlinkLeft, BlinkRight), which
                          upstream leaves out; here each eye's are a bone at the head, as upstream has the jaw
  doors.osk               with the scaffold of the rock traps that breaks (upstream has it stand for ever, and the rocks with it)
  sounds, music, voices   music and voices are not converted at all: the game plays Skyrim's own files
"""
import pathlib
import shutil
import sys

root = pathlib.Path(sys.argv[1])
oskc = root / "tools/oskc"


def change(name, changes):
    path = oskc / name
    t = path.read_text(encoding="utf-8")
    for a, b in changes:
        if t.count(a) != 1:
            sys.exit("another version of OpenSK-Vita? %s: %s" % (name, a))
        t = t.replace(a, b)
    path.write_text(t, encoding="utf-8", newline="\n")


# menus.osk stays as upstream makes it: its tool goes along unchanged
shutil.copy(oskc / "main_hud.cpp", oskc / "main_hudplain.cpp")
shutil.copy(oskc / "swf_pak.inc", oskc / "swf_pak_plain.inc")
change("main_hudplain.cpp", (('#include "swf_pak.inc"', '#include "swf_pak_plain.inc"'),))
change("../../scripts/convert_all.py", (('self.t("osk-hud"), "bake-menus"', 'self.t("osk-hudplain"), "bake-menus"'),))

change("main_hud.cpp", ((' if (n.rfind("PS3_", 0) != 0) continue;', ' if (n.rfind("PS3_", 0) != 0 && n.rfind("360_", 0) != 0) continue;'),
             ('"PS3_LB", "PS3_RB"}) rm_button', '"PS3_LB", "PS3_RB", "360_X", "360_B", "360_A", "360_LT", "360_RT"}) rm_button'),
    # every picture once more, twice as fine and of exactly the same piece (Img::hi); the file has the old sizes everywhere, and four times the pixels
    ("    bool a8 = false;\n};\n", "    bool a8 = false;\n    std::vector<u8> hi;\n};\n"),
    ("    out.w = x1 - x0 + 1;\n    out.h = y1 - y0 + 1;\n", '''    out.w = x1 - x0 + 1;
    out.h = y1 - y0 + 1;
    {
        SwfCanvas fine;
        fine.init(W * 2, H * 2);
        SwfMatrix two;
        two.a = two.d = 2.f;
        swf_draw(fine, mv, id, two.mul(sm.mul(world)), cx, ui, o2);
        out.hi.assign((size_t)out.w * out.h * 16, 0);
        for (int y = 0; y < out.h * 2; y++)
            for (int x = 0; x < out.w * 2; x++) {
                const float *p = &fine.px[((size_t)(y + y0 * 2) * W * 2 + (x + x0 * 2)) * 4];
                u8 *o = &out.hi[((size_t)y * out.w * 2 + x) * 4];
                for (int c = 0; c < 3; c++) o[c] = (u8)std::min(255.f, p[3] > 0 ? p[c] / p[3] * 255.f + 0.5f : 0.f);
                o[3] = (u8)std::min(255.f, p[3] * 255.f + 0.5f);
            }
    }
'''),
    ("    for (size_t i = 0; i < cov.size(); i++) bm.px[i] = (u8)std::lround(std::min(1.f, cov[i]) * 255.f);\n", '''    for (size_t i = 0; i < cov.size(); i++) bm.px[i] = (u8)std::lround(std::min(1.f, cov[i]) * 255.f);
    m.a = m.d = 2.f * k, m.tx *= 2.f, m.ty *= 2.f;
    swf_raster_glyph(g, m, bm.w * 2, bm.h * 2, cov, 8);
    bm.hi.resize(cov.size());
    for (size_t i = 0; i < cov.size(); i++) bm.hi[i] = (u8)std::lround(std::min(1.f, cov[i]) * 255.f);
'''),
    ("        sp.push_back(std::move(p));\n    }\n    // Fonts used by the HUD texts", '''        p.img.hi.assign((size_t)w * h * 16, 0); // (a button's picture)
        for (int y = 0; y < h * 2; y++)
            for (int x = 0; x < w * 2; x++) {
                const float u = std::max(0.f, std::min(bm->w - 1.f, (x + 0.5f) * bm->w / (w * 2) - 0.5f)), v = std::max(0.f, std::min(bm->h - 1.f, (y + 0.5f) * bm->h / (h * 2) - 0.5f));
                const u32 a = (u32)u, b = (u32)v;
                float acc[4] = {0, 0, 0, 0};
                for (u32 k = 0; k < 4; k++) {
                    const float part = (k & 1 ? u - a : 1.f - (u - a)) * (k & 2 ? v - b : 1.f - (v - b));
                    const u8 *s = &bm->rgba[((size_t)std::min(b + (k >> 1), (u32)bm->h - 1) * bm->w + std::min(a + (k & 1), (u32)bm->w - 1)) * 4];
                    for (int c = 0; c < 3; c++) acc[c] += part * s[3] * s[c];
                    acc[3] += part * s[3];
                }
                u8 *o = &p.img.hi[((size_t)y * w * 2 + x) * 4];
                for (int c = 0; c < 3; c++) o[c] = (u8)(acc[3] > 0 ? acc[c] / acc[3] : 0);
                o[3] = (u8)std::lround(acc[3]);
            }
        sp.push_back(std::move(p));
    }
    // Fonts used by the HUD texts'''),
    ("// Packs sprites (image 0, RGBA art atlas) and fonts (image 1, A8 glyph atlas) into one OSKU file.\n", '''// `im` twice as fine into the atlas `to` (2 W wide), its corner at (x, y) of the coarse one; what has no finer picture is stretched
static void put_fine(std::vector<u8> &to, int W, int x, int y, const Img &im, int bpp) {
    for (int j = 0; j < im.h * 2; j++)
        for (int i = 0; i < im.w * 2; i++) {
            u8 *d = &to[((size_t)(y * 2 + j) * W * 2 + x * 2 + i) * bpp];
            if (im.hi.size() == (size_t)im.w * im.h * 4 * bpp) {
                memcpy(d, &im.hi[((size_t)j * im.w * 2 + i) * bpp], bpp);
                continue;
            }
            const float u = std::max(0.f, std::min(im.w - 1.f, i * 0.5f - 0.25f)), v = std::max(0.f, std::min(im.h - 1.f, j * 0.5f - 0.25f));
            const int a = (int)u, b = (int)v, a1 = std::min(a + 1, im.w - 1), b1 = std::min(b + 1, im.h - 1);
            const float fu = u - a, fv = v - b;
            for (int c = 0; c < bpp; c++) {
                auto t = [&](int s, int r) { return (float)im.px[((size_t)r * im.w + s) * bpp + c]; };
                d[c] = (u8)std::lround((t(a, b) * (1 - fu) + t(a1, b) * fu) * (1 - fv) + (t(a, b1) * (1 - fu) + t(a1, b1) * fu) * fv);
            }
        }
}

// Packs sprites (image 0, RGBA art atlas) and fonts (image 1, A8 glyph atlas) into one OSKU file.
'''),
    ("    const int GW = 512;\n", '''    art.assign((size_t)AW * AH * 16, 0);
    for (size_t i = 0; i < sp.size(); i++)
        if (sp[i].img.w) put_fine(art, AW, at[i].first, at[i].second, sp[i].img, 4);
    const int GW = 512;
'''),
    ("    std::vector<u8> gat((size_t)GW * GH, 0);\n", "    std::vector<u8> gat((size_t)GW * GH * 4, 0);\n"),
    ("            for (int y = 0; y < b.h; y++) memcpy(&gat[(size_t)(og.v + y) * GW + og.u], &b.px[(size_t)y * b.w], b.w);\n",
     "            if (b.w) put_fine(gat, GW, og.u, og.v, b, 1);\n"),
))
change("swf_pak.inc", (
    ("    std::vector<std::set<int>> font_sizes;\n", "    std::vector<std::set<int>> font_sizes;\n    float dense = 1.f; // pixels made for each of a Vita's\n"),
    ("float sx = std::min(2.f, c.sx > 0 ? c.sx : 0.75f), sy = std::min(2.f, c.sy > 0 ? c.sy : 0.75f);",
     "float sx = dense * std::min(2.f, c.sx > 0 ? c.sx : 0.75f), sy = dense * std::min(2.f, c.sy > 0 ? c.sy : 0.75f);"),
    ("            font_sizes[fi].insert((int)std::lround(t.height / 20.f * (c.sy > 0 ? c.sy : 0.75f)));\n",
     "            font_sizes[fi].insert((int)std::lround(t.height / 20.f * (c.sy > 0 ? c.sy : 0.75f) * dense));\n"),
    ("        font_sizes[f].insert((int)std::lround(t.height / 20.f * (c.sy > 0 ? c.sy : 0.75f)));\n        Words w;\n",
     "        font_sizes[f].insert((int)std::lround(t.height / 20.f * (c.sy > 0 ? c.sy : 0.75f) * dense));\n        Words w;\n"),
    ("sz.push_back(std::min(s, 64));\n            if (sz.empty()) sz.push_back(18);\n",
     "sz.push_back(std::min(s, dense > 1.f ? 96 : 64));\n            if (sz.empty()) sz.push_back((int)(18 * dense));\n"),
    ("    SwfPak p(ui);\n", "    SwfPak p(ui);\n    if (!strstr(movie, \"book\") && !strstr(movie, \"titles\")) p.dense = 1.5f; // (those are shown as large as they were)\n"),
))

change("collision.cpp", (("            skin_ = std::max(skin_, r.f32_() * kHavokScale);\n            r.skip(8);\n            Vec3 h = rv3(r);\n",
              "            const f32 skin = r.f32_();\n            skin_ = std::max(skin_, skin * kHavokScale);\n            r.skip(8);\n            Vec3 h = rv3(r);\n"
              "            if (opt_.only_dynamic) h.x += skin, h.y += skin, h.z += skin;\n"),
             ("            skin_ = std::max(skin_, r.f32_() * kHavokScale);\n            r.skip(24);\n",
              "            const f32 skin = r.f32_();\n            skin_ = std::max(skin_, skin * kHavokScale);\n            r.skip(24);\n"),
             ("            convex(vs, pl, m, mat);\n", "            const std::vector<Vec3> as_is = vs;\n            const size_t had = out_.part.size();\n            if (opt_.only_dynamic) grow(vs, pl, skin);\n"
              "            convex(vs, pl, m, mat);\n            if (opt_.only_dynamic && out_.part.size() == had) convex(as_is, pl, m, mat);\n"),
             ("    void shape_(s32 b, const M34 &m, int depth) {\n", """    // The faces in the file are the body's, its corners lie inside them by the skin r: out to the faces that meet there (least squares).
    // Where faces meet back to back (a plate, a blade) one corner becomes two.
    static void grow(std::vector<Vec3> &vs, const std::vector<std::array<f32, 4>> &pl, f32 r) {
        if (!(r > 0.f)) return;
        std::vector<Vec3> out;
        auto dot = [](const std::array<f32, 4> &a, const std::array<f32, 4> &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
        for (const Vec3 &v : vs) {
            std::vector<std::array<f32, 4>> at;
            for (const auto &p : pl) {
                const f32 in = -(p[0] * v.x + p[1] * v.y + p[2] * v.z + p[3]);
                if (in >= 0.f && in <= r * 1.1f) at.push_back({p[0], p[1], p[2], in});
            }
            size_t s0 = 0, s1 = 0;
            for (size_t i = 0; i < at.size(); i++)
                for (size_t j = i + 1; j < at.size(); j++)
                    if (dot(at[i], at[j]) < -0.7f && (s1 == s0 || dot(at[i], at[j]) < dot(at[s0], at[s1]))) s0 = i, s1 = j;
            for (int side = 0; side < (s1 != s0 ? 2 : 1); side++) {
                double A[3][4] = {{1e-3, 0, 0, 0}, {0, 1e-3, 0, 0}, {0, 0, 1e-3, 0}}, d[3];
                for (const auto &p : at) {
                    if (s1 != s0 && dot(p, at[side ? s1 : s0]) < -0.5f) continue;
                    for (int i = 0; i < 3; i++) {
                        for (int j = 0; j < 3; j++) A[i][j] += (double)p[i] * p[j];
                        A[i][3] += (double)p[i] * p[3];
                    }
                }
                for (int c = 0; c < 3; c++) // (symmetric and positive: no pivoting needed)
                    for (int i = c + 1; i < 3; i++) {
                        const double f = A[i][c] / A[c][c];
                        for (int j = c; j < 4; j++) A[i][j] -= f * A[c][j];
                    }
                for (int i = 2; i >= 0; i--) {
                    d[i] = A[i][3];
                    for (int j = i + 1; j < 3; j++) d[i] -= A[i][j] * d[j];
                    d[i] /= A[i][i];
                }
                const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), k = l > 2.0 * r ? 2.0 * r / l : 1.0;
                out.push_back(v3(v.x + (f32)(d[0] * k), v.y + (f32)(d[1] * k), v.z + (f32)(d[2] * k)));
            }
        }
        vs = out;
    }

    void shape_(s32 b, const M34 &m, int depth) {
""")))
change("main_physics.cpp", (("pp.size() < 2 || pp.size() > 8)", "pp.size() < 2 || pp.size() > 24)"),))

change("skin.cpp", (("// Influences of one vertex -> 4 (mesh bone, u8 weight) pairs summing to 255.\n", """/* An eyelid, from the head part's morph of that name: the points that move most fitted with one affine map of where they are
 * (d = m p), each taking the share of it that comes nearest to its own way. */
struct LidFit {
    bool ok = false;
    f32 m[12];
};
LidFit fit_lid(const std::vector<f32> &pos, const TriFile *t, const char *name, std::vector<f32> &share) {
    LidFit f;
    const size_t nv = pos.size() / 3;
    const TriMorph *mo = nullptr;
    if (t && t->vertex_count == nv)
        for (const TriMorph &m : t->morphs)
            if (m.name == name && m.delta.size() == nv * 3) mo = &m;
    if (!mo) return f;
    double off[3] = {0, 0, 0}, e = 0, c[3] = {0, 0, 0}, mx = 0; // (the same points in the same order? as for the jaw)
    for (size_t i = 0; i < nv * 3; i++) off[i % 3] += (pos[i] - t->pos[i]) / (double)nv;
    for (size_t i = 0; i < nv * 3; i++) e += std::fabs(pos[i] - t->pos[i] - off[i % 3]) / (3.0 * nv);
    if (e > 1.5) return f;
    const std::vector<f32> d = jaw_deltas(*mo, nv);
    std::vector<double> l(nv), h(nv, 0.0);
    for (size_t i = 0; i < nv; i++) l[i] = std::sqrt((double)dot3(&d[i * 3], &d[i * 3])), mx = std::max(mx, l[i]);
    if (mx < 0.25) return f; // (brows)
    size_t n = 0;
    for (size_t i = 0; i < nv; i++) {
        if (!(l[i] > 0.3 * mx)) continue;
        h[i] = l[i] / mx, n++;
        for (int k = 0; k < 3; k++) c[k] += pos[i * 3 + k];
    }
    if (n < 4) return f;
    for (double &k : c) k /= (double)n;
    double x[4][3];
    for (int turn = 0; turn < 12; turn++) {
        double A[4][7] = {{0}}, sum = 0;
        for (size_t i = 0; i < nv; i++) {
            if (!(l[i] > 0.3 * mx)) continue;
            const double q[4] = {pos[i * 3] - c[0], pos[i * 3 + 1] - c[1], pos[i * 3 + 2] - c[2], 1.0}, w = h[i] * h[i];
            sum += w;
            for (int r = 0; r < 4; r++) {
                for (int k = 0; k < 4; k++) A[r][k] += w * q[r] * q[k];
                for (int k = 0; k < 3; k++) A[r][4 + k] += w * q[r] * d[i * 3 + k] / std::max(h[i], 0.05);
            }
        }
        for (int r = 0; r < 3; r++) A[r][r] += 0.004 * sum;
        A[3][3] += 1e-9;
        for (int p = 0; p < 4; p++) // (symmetric and positive: no pivoting needed)
            for (int r = p + 1; r < 4; r++) {
                const double g = A[r][p] / A[p][p];
                for (int k = p; k < 7; k++) A[r][k] -= g * A[p][k];
            }
        for (int k = 0; k < 3; k++)
            for (int r = 3; r >= 0; r--) {
                x[r][k] = A[r][4 + k];
                for (int j = r + 1; j < 4; j++) x[r][k] -= A[r][j] * x[j][k];
                x[r][k] /= A[r][r];
            }
        for (size_t i = 0; i < nv; i++) {
            double dd = 0, DD = 0;
            for (int k = 0; k < 3; k++) {
                const double D = (pos[i * 3] - c[0]) * x[0][k] + (pos[i * 3 + 1] - c[1]) * x[1][k] + (pos[i * 3 + 2] - c[2]) * x[2][k] + x[3][k];
                dd += D * d[i * 3 + k], DD += D * D;
            }
            h[i] = l[i] > 0.02 ? std::max(0.0, std::min(1.0, dd / std::max(DD, 1e-6))) : 0.0;
        }
    }
    for (int k = 0; k < 3; k++) {
        f.m[k * 4 + 3] = (f32)(x[3][k] - x[0][k] * c[0] - x[1][k] * c[1] - x[2][k] * c[2]);
        for (int j = 0; j < 3; j++) f.m[k * 4 + j] = (f32)x[j][k];
    }
    for (int k = 0; k < 12; k++) if (!std::isfinite(f.m[k])) return f;
    share.assign(h.begin(), h.end());
    f.ok = true;
    return f;
}

// Influences of one vertex -> 4 (mesh bone, u8 weight) pairs summing to 255.
"""),
             ("        // bind-pose check: sum_i w_i * BoneWorld_i * InvBind_i * p == p (NiSkinData weights when present)\n", """        // the eyelids, a bone each
        for (const char *eye : {"BlinkLeft", "BlinkRight"}) {
            M lib;
            std::vector<f32> part;
            const LidFit lid = opt.expression_tri ? fit_lid(g.pos, opt.expression_tri(g.name), eye, part) : LidFit();
            if (!lid.ok || !head_ib(g, lib)) continue;
            MeshBone b{kHead, lib, std::string("OSKLID", 6)};
            b.tail.append((const char *)lid.m, sizeof lid.m);
            const u16 lb = (u16)bones.size();
            bones.push_back(b);
            for (Unit &u : units)
                for (size_t i = 0; i < u.gvert.size(); i++) {
                    const f32 j = part[u.gvert[i]];
                    if (j <= 0.02f) continue;
                    f32 sum = 0;
                    for (auto &bw : u.inf[i]) sum += bw.second, bw.second *= 1.f - j;
                    u.inf[i].push_back({lb, j * (sum > 0 ? sum : 1.f)});
                }
        }
        // bind-pose check: sum_i w_i * BoneWorld_i * InvBind_i * p == p (NiSkinData weights when present)
""")))

change("prop_parts.cpp", (('    {"astrolabe/lens/", "Open", "seq0", FORTH},',
                           '    {"riggedrockfall/", "Break", "break", FORTH},\n    {"astrolabe/lens/", "Open", "seq0", FORTH},'),))

# Voices and music stay as they are, the game decodes them while they play (gles/kes_wma.c): music.osk gets the game's own .xwm, voices.osk
# only a list of where in its archives each voice is. Sounds are converted once, not once more to see how well it went.
change("main_audio.cpp", (("    bool slice = false, dry_run = false, slice_lip = false;\n", "    bool slice = false, dry_run = false, slice_lip = false, as_is = false;\n"),
("""    Pcm pcm;
    if (size >= 12 && !std::memcmp(data + 8, "XWMA", 4)) {
""", """    Pcm pcm;
    XwmInfo x;
    if (o.as_is && kind == Kind::Music && parse_xwm(data, size, x, nullptr) && x.payload_size) {
        r.rate = x.rate;
        r.channels = x.channels;
        r.seconds = (double)x.frames / x.rate;
        r.sound = std::move(bytes);
        return r;
    }
    if (size >= 12 && !std::memcmp(data + 8, "XWMA", 4)) {
"""), ("""    Pcm back;
    if (!decode_sound(""", """    if (o.as_is) {
        r.seconds = (double)pcm.frames() / pcm.rate;
        r.rate = pcm.rate;
        r.channels = pcm.channels;
        r.looped = pcm.looped;
        return r;
    }
    Pcm back;
    if (!decode_sound("""), ("""void report(FILE *f, const char *name, const Stats &s) {
""", """// voices.osk: for each archive its name, its size and where in it each voice is (gles/kes_voices.inc.h)
bool list_voices(const oska::BsaSet &bsa, const std::string &pak_path) {
    struct Head { char name[112]; u64 bytes; u32 count, zero; };
    struct Entry { u64 key; u32 at, size; };
    osk::PakWriter pak;
    if (!pak.open(pak_path)) return false;
    u32 n = 0;
    for (const auto &a : bsa.archives()) {
        std::vector<Entry> list;
        FILE *f = std::fopen(a->path().c_str(), "rb");
        if (!f) return false;
        for (const auto &v : a->files()) {
            if (!ends_with(v.path, ".fuz") || v.compressed || v.offset + v.size > 0xffffffffull) continue;
            u32 skip = 0;
            if (a->flags() & oska::BSA_F_EMBED_NAMES) {
                std::fseek(f, (long)v.offset, SEEK_SET);
                skip = (u32)std::fgetc(f) + 1;
            }
            if (skip < v.size) list.push_back({osk_path_key(v.path.c_str()), (u32)v.offset + skip, v.size - skip});
        }
        Head h = {};
        std::fseek(f, 0, SEEK_END);
        h.bytes = (u64)std::ftell(f);
        std::fclose(f);
        if (list.empty()) continue;
        const std::string name = a->path().substr(a->path().find_last_of('/') + 1);
        if (name.size() >= sizeof h.name) return false;
        std::memcpy(h.name, name.data(), name.size());
        h.count = (u32)list.size();
        std::sort(list.begin(), list.end(), [](const Entry &x, const Entry &y) { return x.key < y.key; });
        std::vector<u8> all(sizeof h + list.size() * sizeof(Entry));
        std::memcpy(all.data(), &h, sizeof h);
        std::memcpy(all.data() + sizeof h, list.data(), list.size() * sizeof(Entry));
        const std::string key = "kes/voices/" + std::to_string(n++);
        pak.add(osk_path_key(key.c_str()), OSK_ASSET_RAW, all.data(), all.size(), key);
        std::printf("voices.osk: %u voices in %s\\n", h.count, name.c_str());
    }
    return n && pak.finish();
}

void report(FILE *f, const char *name, const Stats &s) {
"""), ("""        else if (a == "--lip") o.slice_lip = true;
""", """        else if (a == "--lip") o.slice_lip = true;
        else if (a == "--as-it-is") o.as_is = true;
"""), ("            if (!o.voices || !wanted(p)) continue;\n", "            if (!o.voices || o.as_is || !wanted(p)) continue;\n"),
("              run(o.voices, voices, Kind::Voice, \"voices.osk\", nullptr);\n",
 "              (o.as_is ? !o.voices || list_voices(bsa, o.out + \"/voices.osk\") : run(o.voices, voices, Kind::Voice, \"voices.osk\", nullptr));\n")))
# the same weights for every sample that lies the same way between two old ones, worked out once
change("audio_encode.cpp", (("#include <cstring>\n", "#include <cstring>\n#include <map>\n#include <mutex>\n#include <numeric>\n"),
("""    std::vector<s16> out((size_t)out_n * ch);
""", """    std::vector<s16> out((size_t)out_n * ch);
    const u32 g = std::gcd(p.rate, rate), up = rate / g, down = p.rate / g;
    u32 from = 0, to = 0;
    if (up <= 640) {
        static std::mutex lock;
        static std::map<std::pair<u32, u32>, std::vector<float>> known;
        lock.lock();
        std::vector<float> &w = known[{p.rate, rate}];
        const int taps = (half * 2 + 7) & ~7;
        if (w.empty()) {
            w.resize((size_t)up * taps);
            for (u32 k = 0; k < up; k++) {
                const double at = (double)((u64)k * down % up) / up;
                double norm = 0;
                std::vector<double> x((size_t)taps, 0.0);
                for (int j = 0; j < half * 2; j++) {
                    const double d = std::fabs(at - (j - half + 1)) * kPhases;
                    const size_t q = (size_t)d;
                    if (q < (size_t)half * kPhases) x[j] = table[q] + (table[q + 1] - table[q]) * (float)(d - q);
                    norm += x[j];
                }
                for (int j = 0; j < taps; j++) w[(size_t)k * taps + j] = (float)(x[j] / norm);
            }
        }
        lock.unlock();
        from = std::min<u32>(out_n, (u32)std::ceil(half * ratio) + 1);
        while (from < out_n && (s64)((u64)from * down / up) - half + 1 < 0) from++;
        to = out_n;
        while (to > from && (s64)((u64)(to - 1) * down / up) - half + 1 + taps > std::min(in_n, p.looped ? le : in_n)) to--;
        std::vector<float> in((size_t)in_n);
        for (u32 c = 0; c < ch; c++) {
            for (s64 i = 0; i < in_n; i++) in[i] = p.samples[(size_t)i * ch + c];
            for (u32 i = from; i < to; i++) {
                const float *s = &in[(size_t)((u64)i * down / up) - half + 1], *v = &w[(size_t)(i % up) * taps];
                float acc[8] = {0};
                for (int j = 0; j < taps; j += 8)
                    for (int l = 0; l < 8; l++) acc[l] += v[j + l] * s[j + l];
                const float y = (acc[0] + acc[4]) + (acc[1] + acc[5]) + (acc[2] + acc[6]) + (acc[3] + acc[7]);
                out[(size_t)i * ch + c] = (s16)std::max(-32768.f, std::min(32767.f, std::round(y)));
            }
        }
    }
"""), ("""    for (u32 i = 0; i < out_n; i++) {
        double t = i / ratio;
""", """    for (u32 i = 0; i < out_n; i++) {
        if (i == from && to > from) i = to;
        if (i >= out_n) break;
        double t = i / ratio;
"""),
("""    struct Node { OskImaState s; double err; };
""", """    if (beam == 1) {
        OskImaState s{x[0], start_index};
        block[0] = (u8)(x[0] & 0xff), block[1] = (u8)((x[0] >> 8) & 0xff), block[2] = (u8)start_index, block[3] = 0;
        for (u32 i = 0; i < OSK_SOUND_BLOCK_FRAMES; i += 2) {
            const u32 a = nearest_code(s, x[i]);
            osk_ima_step(&s, a);
            const u32 b = nearest_code(s, x[i + 1]);
            osk_ima_step(&s, b);
            block[4 + i / 2] = (u8)(a | b << 4);
        }
        *index = s.index;
        return;
    }

    struct Node { OskImaState s; double err; };
""")))
# Clips are built side by side and put into the pak in the same order as before. What a clip looks like at each moment is worked out once,
# not again for every key rate that is tried, and a rate is given up at the first moment that is too far off.
change("anim_build.cpp", (("static std::vector<u8> build_at(const HkxSkeleton &sk,", """struct Moments {
    std::vector<double> v, at; // [moment][track] t3 q4 s1; the bones' places
    std::vector<char> whole;   // nothing absurd in it: the places are right whatever we kept
};
static std::vector<u8> build_at(const HkxSkeleton &sk,"""),
("""                                std::string *err) {
    auto fail = [&]""", """                                std::string *err, Moments *known = nullptr, double rot_most = 1e30, double pos_most = 1e30) {
    auto fail = [&]"""),
("""        const u32 nsrc = a.num_frames;
""", """        const u32 nsrc = a.num_frames;
        const size_t moments = (size_t)(nsrc - 1) * sub + 1;
        const bool first = known && known->v.empty();
        if (first) known->v.resize(moments * T * 8), known->at.resize(moments * nb * 3), known->whole.assign(moments, 1);
"""),
("""                if (!anim_ref_sample(B.b.data()""", """                const size_t m = (size_t)f * sub + s;
                if (!anim_ref_sample(B.b.data()"""),
("""                    a.eval(t, time, tt, q, sc);
                    int b = tb[t];
""", """                    double *kv = known ? &known->v[(m * T + t) * 8] : nullptr;
                    if (!kv || first) a.eval(t, time, tt, q, sc);
                    if (first) {
                        for (int c = 0; c < 3; c++) kv[c] = tt[c];
                        for (int c = 0; c < 4; c++) kv[3 + c] = q[c];
                        kv[7] = sc[0];
                    } else if (kv) {
                        for (int c = 0; c < 3; c++) tt[c] = kv[c];
                        for (int c = 0; c < 4; c++) q[c] = kv[3 + c];
                        sc[0] = kv[7];
                    }
                    int b = tb[t];
"""),
("""compare against what we kept, not against the source artefact
""", """compare against what we kept, not against the source artefact
                        if (known) known->whole[m] = 0;
"""),
("""                anim_ref_model_positions(sk, ref, pb);
""", """                if (!known || first || !known->whole[m]) anim_ref_model_positions(sk, ref, pb);
                else pb.assign(known->at.begin() + (ptrdiff_t)(m * nb * 3), known->at.begin() + (ptrdiff_t)((m + 1) * nb * 3));
                if (first) std::copy(pb.begin(), pb.begin() + (ptrdiff_t)nb * 3, known->at.begin() + (ptrdiff_t)(m * nb * 3));
"""),
("""                    if (body[i]) st->body_model_err = std::max(st->body_model_err, me);
                }
""", """                    if (body[i]) st->body_model_err = std::max(st->body_model_err, me);
                }
                if (st->body_rot_err_deg > rot_most || st->body_model_err > pos_most) return fail("too far off");
"""),
("""    std::vector<u8> best = build_at(sk, skeleton_key, a, bind, opt, 0, extra, &base, err);
""", """    Moments known;
    std::vector<u8> best = build_at(sk, skeleton_key, a, bind, opt, 0, extra, &base, err, &known);
"""), ("build_at(sk, skeleton_key, a, bind, opt, r, extra, &s2, &e2);", "build_at(sk, skeleton_key, a, bind, opt, r, extra, &s2, &e2, &known, rot_tol, pos_tol);"),
("""    rep << "# osk-anim conversion report""", """    struct Clip { std::vector<u8> pl; AnimStats st; std::string err; };
    struct Waiting { std::future<Clip> clip; std::function<void(Clip &)> put; };
    std::deque<Waiting> waiting;
    std::set<u64> queued;
    const size_t side = std::max(1u, std::thread::hardware_concurrency());
    auto settle = [&](size_t left) {
        while (waiting.size() > left) {
            Clip c = waiting.front().clip.get();
            waiting.front().put(c);
            waiting.pop_front();
        }
    };
    rep << "# osk-anim conversion report"""),
("""        if (kind == "extend") {""", """        if (kind != "anim" && kind != "paired" && kind != "mirrored") settle(0);
        if (kind == "extend") {"""),
("if (pak.contains(osk_path_key(to.c_str())) || skip.count(", "if (pak.contains(osk_path_key(to.c_str())) || queued.count(osk_path_key(to.c_str())) || skip.count("),
("""            AnimStats st;
            AnimExtras extras;
            const AnimBehaviorData *bdat""", """            AnimExtras extras;
            const AnimBehaviorData *bdat"""),
("""            std::vector<u8> pl = anim_build_oska(si->second.sk, si->second.key, an, bd, opt, &st, &err, &extras);
            opt.mirrored = false;
""", """            queued.insert(osk_path_key(to.c_str()));
            settle(side - 1);
            auto own = std::make_shared<std::tuple<HkxSplineAnim, HkxBinding, AnimBuildOptions, AnimExtras>>(std::move(an), std::move(bd), opt, extras);
            opt.mirrored = false;
            Waiting w;
            w.clip = std::async(std::launch::async, [own, e = &si->second] {
                Clip c;
                c.pl = anim_build_oska(e->sk, e->key, std::get<0>(*own), std::get<1>(*own), std::get<2>(*own), &c.st, &c.err, &std::get<3>(*own));
                return c;
            });
            w.put = [&, own, si, bdat, path, to, pat, src, paired, mirrored, ps = &ps](Clip &made) {
            const HkxSplineAnim &an = std::get<0>(*own);
            const AnimBuildOptions &opt = std::get<2>(*own);
            const AnimExtras &extras = std::get<3>(*own);
            const std::vector<u8> &pl = made.pl;
            const AnimStats &st = made.st;
            const std::string &err = made.err;
"""),
("""            if (pl.empty()) { fails << path << ": " << err << "\\n"; n_fail++; ps[6]++; continue; }
            if (paired) {""", """            if (pl.empty()) { fails << path << ": " << err << "\\n"; n_fail++; (*ps)[6]++; return; }
            if (paired) {"""),
("""            ps[0]++; ps[1] += st.duration; ps[2] += src; ps[3] += pl.size();
            ps[4] = std::max(ps[4], st.max_rot_err_deg); ps[5] = std::max(ps[5], st.max_model_err);
            ps[7] = std::max(ps[7], st.max_trans_err);
            ps[8] = std::max(ps[8], st.body_rot_err_deg); ps[9] = std::max(ps[9], st.body_model_err);
""", """            std::vector<double> &v = *ps;
            v[0]++; v[1] += st.duration; v[2] += src; v[3] += pl.size();
            v[4] = std::max(v[4], st.max_rot_err_deg); v[5] = std::max(v[5], st.max_model_err);
            v[7] = std::max(v[7], st.max_trans_err);
            v[8] = std::max(v[8], st.body_rot_err_deg); v[9] = std::max(v[9], st.body_model_err);
"""),
("""            rows[pat] += buf;
        }
    }
""", """            rows[pat] += buf;
            };
            waiting.push_back(std::move(w));
        }
    }
    settle(0);
"""), ('#include "anim_build.h"\n', '#include "anim_build.h"\n\n#include <deque>\n#include <functional>\n#include <future>\n#include <memory>\n#include <thread>\n#include <tuple>\n')))
# What belongs together lies together on the card: upstream finds the order (osk-pakorder: what is first wanted when one walks through the
# world, cell by cell) when all is made, and writes the big files once more. Here they are written in that order at once. osk-world finds
# it with osk-pakorder's own functions (walk.inc), in the first of its two passes, which is only there for its lists (--keys: no contents,
# --walk: the order); osk-mesh and osk-collision go by these.
order = (oskc / "main_pakorder.cpp").read_text(encoding="utf-8")
a, b, c, d = (order.index(x) for x in ("std::vector<u64> g_order;", "bool read_any(", "/* mesh, its collision, its textures */", "int cmd_order("))
(oskc / "walk.inc").write_text("// from main_pakorder.cpp (patch_oskc.py)\n" + order[a:b] + order[c:d], encoding="utf-8", newline="\n")
change("main_world.cpp", (("using namespace osk;\n", """#include <osk/cell_ext.h>
#include <osk/collision.h>
#include <osk/hash.h>
#include <osk/world.h>

#include <unordered_set>

using namespace osk;

namespace walk {
struct Part { u16 type; const std::vector<u8> *bytes; };
std::unordered_map<u64, Part> g_part;
bool read_any(u64 key, int type, std::vector<u8> &out) {
    const auto i = g_part.find(key);
    if (i == g_part.end() || (type >= 0 && i->second.type != type)) return false;
    out = *i->second.bytes;
    return true;
}
struct Pak { struct { bool read(u64 key, std::vector<u8> &out) const { return read_any(key, -1, out); } } r; };
#include "walk.inc"

// what one world, or all the houses, are made of, as it is wanted
void sort(std::vector<world::Payload> &all) {
    std::vector<std::pair<u32, u64>> houses;
    const size_t from = g_order.size();
    bool outside = false;
    g_part.clear();
    for (const auto &p : all) g_part.emplace(p.key, Part{p.type, &p.bytes});
    for (const auto &p : all) {
        const u32 magic = p.bytes.size() < 4 ? 0 : *(const u32 *)p.bytes.data();
        if (p.type == OSK_ASSET_WORLD && magic == OSK_WORLD_MAGIC) emit_world(Pak(), p.key), outside = true;
        if (p.type == OSK_ASSET_CELL && magic == OSK_CELL_MAGIC) houses.push_back({((const OskCellHeader *)p.bytes.data())->form_id, p.key});
    }
    std::sort(houses.begin(), houses.end());
    if (!outside) for (const auto &h : houses) emit_cell(h.second);
    std::unordered_map<u64, size_t> at;
    std::vector<char> used(all.size(), 0);
    std::vector<world::Payload> now;
    now.reserve(all.size());
    for (size_t i = 0; i < all.size(); i++) at.emplace(all[i].key, i);
    for (size_t i = from; i < g_order.size(); i++)
        if (const auto k = at.find(g_order[i]); k != at.end() && !used[k->second]) used[k->second] = 1, now.push_back(std::move(all[k->second]));
    for (size_t i = 0; i < all.size(); i++)
        if (!used[i]) now.push_back(std::move(all[i]));
    all.swap(now);
}
bool write(const std::string &path) {
    FILE *f = path.empty() ? nullptr : std::fopen(path.c_str(), "w");
    for (size_t i = 0; f && i < g_order.size(); i++) std::fprintf(f, "%016llx\\n", (unsigned long long)g_order[i]);
    return path.empty() || (f && !std::fclose(f));
}
} // namespace walk
"""),
("""        std::vector<u8> m;
        OskMeshHeader mh;
        if (!meshes.read(key, m) || m.size() < sizeof mh) continue;
        std::memcpy(&mh, m.data(), sizeof mh);""", """        static std::unordered_map<u64, std::pair<bool, OskMeshHeader>> mcache;
        auto it = mcache.find(key);
        if (it == mcache.end()) {
            std::vector<u8> m;
            OskMeshHeader tmp{};
            const bool ok = meshes.read(key, m) && m.size() >= sizeof tmp;
            if (ok) std::memcpy(&tmp, m.data(), sizeof tmp);
            it = mcache.emplace(key, std::make_pair(ok, tmp)).first;
        }
        if (!it->second.first) continue;
        const OskMeshHeader &mh = it->second.second;"""),
("""        std::vector<u8> b;
        for (const OskPakEntry &e : r.entries()) {
            if (e.type != OSK_ASSET_CELL || !r.read(e.key, b) || b.size() < sizeof(OskCellHeader)) continue;""", """        std::vector<u8> b;
        std::vector<const OskPakEntry *> cells;
        for (const OskPakEntry &e : r.entries())
            if (e.type == OSK_ASSET_CELL) cells.push_back(&e);
        std::sort(cells.begin(), cells.end(), [](const OskPakEntry *a, const OskPakEntry *b) { return a->offset < b->offset; });
        for (const OskPakEntry *ep : cells) {
            const OskPakEntry &e = *ep;
            if (!r.read(e.key, b) || b.size() < sizeof(OskCellHeader)) continue;"""),
("    bool list_worlds = false, whole = false", "    std::string walk_out;\n    bool list_worlds = false, whole = false"),
("""        else if (a == "--whole") whole = true;
""", """        else if (a == "--whole") whole = true;
        else if (a == "--keys") opt.keys = true;
        else if (a == "--walk") walk_out = next();
"""), ("""        for (const auto &pl : ir.payloads) {
            if (!w.add(pl.key, pl.type, pl.bytes.data(), pl.bytes.size(), pl.name))""", """        walk::sort(ir.payloads);
        if (!walk::write(walk_out)) return 1;
        for (const auto &pl : ir.payloads) {
            if (!w.add(pl.key, pl.type, pl.bytes.data(), opt.keys ? 0 : pl.bytes.size(), pl.name))"""),
("        texture_closure(data_dir, ir.meshes, tex, ir.report);", "        if (opt.keys) texture_closure(data_dir, ir.meshes, tex, ir.report); // (the same again in the second pass, and not asked for)"),
("        for (const auto &pl : res.payloads) {\n", "        walk::sort(res.payloads);\n        for (const auto &pl : res.payloads) {\n"),
("            if (!w.add(pl.key, pl.type, pl.bytes.data(), pl.bytes.size(), pl.name)) {\n", "            if (!w.add(pl.key, pl.type, pl.bytes.data(), opt.keys ? 0 : pl.bytes.size(), pl.name)) {\n"),
("""    if (!w.finish()) { std::fprintf(stderr, "error: pak write failed\\n"); return 1; }

    std::string ml, tl;
""", """    if (!w.finish() || !walk::write(walk_out)) { std::fprintf(stderr, "error: pak write failed\\n"); return 1; }

    std::string ml, tl;
""")))
change("world_convert.h", (("    std::string mesh_pak; ", "    bool keys = false; // only which payloads there are\n    std::string mesh_pak; "),))
change("world_convert.cpp", (("bool MeshPakBounds::open(const std::string &path, std::string *err) {\n", """bool MeshPakBounds::open(const std::string &path, std::string *err) {
    static std::unordered_map<std::string, MeshPakBounds> cache;
    if (const auto it = cache.find(path); it != cache.end()) { *this = it->second; return true; }
"""),
("    for (const auto &e : toc) {\n        if (e.type != OSK_ASSET_MESH", """    std::sort(toc.begin(), toc.end(), [](const OskPakEntry &a, const OskPakEntry &b) { return a.offset < b.offset; });
    std::string sp_dir = ".";
    if (size_t sl = path.find_last_of('/'); sl != std::string::npos) sp_dir = path.substr(0, sl);
    bool from_sidecar = false;
    if (FILE *sf = std::fopen((sp_dir + "/.work/meshes_spheres.bin").c_str(), "rb")) {
        u64 want = 0, cnt = 0;
        std::fseek(f, 0, SEEK_END);
        const u64 fsz = (u64)std::ftell(f);
        if (std::fread(&want, 8, 1, sf) == 1 && std::fread(&cnt, 8, 1, sf) == 1 && want == fsz) {
            struct Rec { u64 key; f32 s[4]; };
            std::vector<Rec> recs((size_t)cnt);
            if (!cnt || std::fread(recs.data(), sizeof(Rec), recs.size(), sf) == recs.size()) {
                for (const auto &r : recs) spheres_[r.key] = {r.s[0], r.s[1], r.s[2], r.s[3]};
                from_sidecar = true;
            }
        }
        std::fclose(sf);
    }
    if (!from_sidecar)
    for (const auto &e : toc) {
        if (e.type != OSK_ASSET_MESH"""),
("    return true;\n}\n\nbool MeshPakBounds::sphere(", "    cache[path] = *this;\n    return true;\n}\n\nbool MeshPakBounds::sphere("),
("                    heights[{gx, gy}] = std::move(hv);\n", """                    heights[{gx, gy}] = std::move(hv);
                    if (opt.keys) { // 300 MB of ground in all
                        std::vector<u8> &b = out.payloads.back().bytes;
                        b = std::vector<u8>(b.begin(), b.begin() + (long)std::min(b.size(), sizeof(OskTerrainHeader)));
                    }
""")))
change("cell_build.h", (("    bool want_csv = true;", "    bool want_csv = false; // 230 MB on the card that nobody reads"),))
(oskc / "walk.h").write_text("""// Files in the order in which the game wants them (osk-world --walk). Part of this port (patch_oskc.py).
#pragma once
#include <osk/types.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

struct Walk {
    std::vector<u64> keys;
    bool read(const std::string &path) {
        FILE *f = std::fopen(path.c_str(), "r");
        for (char line[64]; f && std::fgets(line, sizeof line, f);) keys.push_back(std::strtoull(line, nullptr, 16));
        return f && !std::fclose(f);
    }
    // these first, as they are wanted, then the others as they are
    template <class KeyOf> void sort(std::vector<std::string> &paths, KeyOf key_of) const {
        if (keys.empty()) return;
        std::unordered_map<u64, size_t> at;
        std::vector<std::string> now;
        now.reserve(paths.size());
        for (size_t i = 0; i < paths.size(); i++) at.emplace(key_of(paths[i]), i);
        for (u64 k : keys)
            if (const auto i = at.find(k); i != at.end()) now.push_back(std::move(paths[i->second])), paths[i->second].clear(), at.erase(i);
        for (auto &p : paths) if (!p.empty()) now.push_back(std::move(p));
        paths.swap(now);
    }
};
""", encoding="utf-8", newline="\n")
change("main_collision.cpp", (("#include <osk/pak.h>\n", '#include <osk/pak.h>\n\n#include "walk.h"\n'),
('        else if (a == "--threads")', '        else if (a == "--walk") { if (!walk.read(next())) return 1; }\n        else if (a == "--threads")'),
("int main(int argc, char **argv) {\n", "int main(int argc, char **argv) {\n    Walk walk;\n"),
('    if (paths.empty()) { std::fprintf(stderr, "nothing to convert\\n"); return usage(); }\n', """    if (paths.empty()) { std::fprintf(stderr, "nothing to convert\\n"); return usage(); }
    walk.sort(paths, [](const std::string &p) { return collision_key(osk_path_key(p.c_str())); });
""")))
change("main_mesh.cpp", (('#include "util.h"\n', '#include "util.h"\n#include "walk.h"\n'),
("    std::string data = default_skyrim_data_dir(), outdir", "    Walk walk, worn; // and the textures as the models wear them\n    std::unordered_map<u64, std::vector<u64>> wears;\n    struct SphereRec { u64 key; f32 s[4]; };\n    std::vector<SphereRec> sphere_recs;\n    std::string data = default_skyrim_data_dir(), outdir"),
('        else if (a == "--all") all = true;\n', '        else if (a == "--all") all = true;\n        else if (a == "--walk") { if (!walk.read(next())) return 1; }\n'),
('(use --list/--prefix/--all)\\n"); return usage(); }\n', """(use --list/--prefix/--all)\\n"); return usage(); }
    walk.sort(paths, [](const std::string &p) { return osk_path_key(p.c_str()); });
"""),
("            ok++;\n            cell_meshes +=", """            {
                const OskMeshHeader *mh = (const OskMeshHeader *)it.res.payload.data();
                const u64 mkey = osk_path_key(it.path.c_str()) ^ (opt.quivers ? OSK_QUIVER_KEY : 0);
                sphere_recs.push_back({mkey, {mh->sphere[0], mh->sphere[1], mh->sphere[2], mh->sphere[3]}});
                if (!walk.keys.empty()) {
                    const OskMaterial *mat = (const OskMaterial *)(it.res.payload.data() + mh->material_offset);
                    std::vector<u64> &t = wears[osk_path_key(it.path.c_str())];
                    for (u32 k = 0; k < mh->material_count; k++)
                        for (u64 key : {mat[k].diffuse_key, mat[k].normal_key, mat[k].glow_key, mat[k].env_key, mat[k].env_mask_key}) t.push_back(key);
                }
            }
            ok++;
            cell_meshes +="""),
('    write_text(outdir + "/meshes_nonrender.txt", nonrender_txt);\n', """    write_text(outdir + "/meshes_nonrender.txt", nonrender_txt);
    if (!walk.keys.empty() && !sphere_recs.empty()) {
        if (FILE *pf = std::fopen(out.c_str(), "rb")) {
            std::fseek(pf, 0, SEEK_END);
            const u64 fsz = (u64)std::ftell(pf), cnt = (u64)sphere_recs.size();
            std::fclose(pf);
            if (FILE *sf = std::fopen((outdir + "/.work/meshes_spheres.bin").c_str(), "wb")) {
                std::fwrite(&fsz, 8, 1, sf);
                std::fwrite(&cnt, 8, 1, sf);
                std::fwrite(sphere_recs.data(), sizeof(SphereRec), sphere_recs.size(), sf);
                std::fclose(sf);
            }
        }
    }
"""),
("        TexOptions topt;\n", """        TexOptions topt;
        for (u64 k : walk.keys) {
            const auto w = wears.find(k);
            if (w == wears.end()) worn.keys.push_back(k);
            else worn.keys.insert(worn.keys.end(), w->second.begin(), w->second.end());
        }
"""),
('outdir + "/textures_report", topt, threads);', 'outdir + "/textures_report", topt, threads, &worn);')))
change("texture_driver.h", (("const TexOptions &opt, unsigned threads", "const TexOptions &opt, unsigned threads, const Walk *walk = nullptr"),
("#include \"texture.h\"\n", "#include \"texture.h\"\n#include \"walk.h\"\n")))
change("texture_driver.cpp", (("const std::string &report_prefix, const TexOptions &opt, unsigned threads) {\n", """const std::string &report_prefix, const TexOptions &opt, unsigned threads, const Walk *walk) {
    auto key_of = [](const std::string &path) {
        Layered l;
        return layered_parse(path, l) && !l.normal.empty() ? osk_layers_key(osk_path_key(l.outer.c_str()), osk_path_key(l.normal.c_str())) : osk_path_key(path.c_str());
    };
"""),
("    sum.requested = paths.size();\n", "    sum.requested = paths.size();\n    if (walk) walk->sort(paths, key_of);\n"),
("""            Layered l;
            const u64 key = layered_parse(it.path, l) && !l.normal.empty()
                                ? osk_layers_key(osk_path_key(l.outer.c_str()), osk_path_key(l.normal.c_str())) : osk_path_key(it.path.c_str());
            pak.add(key,""", "            pak.add(key_of(it.path),")))
# The textures leave the converters as ETC2 (osk_etc2.cpp).
change("texture.cpp", (("    std::memcpy(out.payload.data(), &h, sizeof h);\n    return true;\n", """    std::memcpy(out.payload.data(), &h, sizeof h);
    osk_etc2(out.payload, path);
    std::memcpy(&h, out.payload.data(), sizeof h);
    return true;
"""), ('#include "texture.h"\n', '#include "texture.h"\n#include "osk_etc2.h"\n')))
change("main_worldmap.cpp", (("    std::memcpy(out.data(), &t, sizeof t);\n    return out;\n", "    std::memcpy(out.data(), &t, sizeof t);\n    osk_etc2(out, std::string());\n    return out;\n"),
('#include "texture.h"\n', '#include "texture.h"\n#include "osk_etc2.h"\n')))
# Unpacking takes half as long (osk_inflate.h).
for name, call, include in (("bsa.cpp", "::uncompress(", '#include "bsa.h"\n'), ("esm_reader.cpp", "uncompress(", '#include "esm_reader.h"\n'),
                            ("hkx_bsa.cpp", "uncompress(", '#include "hkx_bsa.h"\n'), ("swf.cpp", "uncompress(", '#include "swf.h"\n')):
    change(name, ((call, "kes_uncompress("), (include, include + '#include "osk_inflate.h"\n')))

# The models are 1 GB of the card and most of the time goes into unpacking them: who looks for something few of them have reads
# their first page only, and who needs no normals leaves them alone.
change("nif.h", (("    bool particles = false;   // T-PARTICLES", "    bool no_dirs = false;     // normals and tangents as they are in the file (nobody looks at them)\n    bool particles = false;   // T-PARTICLES"),))
change("nif.cpp", (("            for (size_t i = 0; i < nv; i++) w.dir(&src[i * 3], &dst[i * 3]);\n",
                    "            if (opt_.no_dirs) dst = src;\n            else for (size_t i = 0; i < nv; i++) w.dir(&src[i * 3], &dst[i * 3]);\n"),))
change("bsa.h", (("    bool extract(const BsaFile &f, std::vector<u8> &out, std::string *err = nullptr) const;\n",
                  "    bool extract(const BsaFile &f, std::vector<u8> &out, std::string *err = nullptr) const;\n"
                  "    // Whether a model has a block of one of these types, by the list at its head (true as well when that cannot be told).\n"
                  "    bool has_block(const BsaFile &f, std::initializer_list<const char *> types) const;\n"),
                 ("    bool extract(const std::string &path, std::vector<u8> &out, std::string *err = nullptr) const;\n",
                  "    bool extract(const std::string &path, std::vector<u8> &out, std::string *err = nullptr) const;\n"
                  "    bool has_block(const std::string &path, std::initializer_list<const char *> types) const;\n"),
                 ("#include <memory>\n", "#include <initializer_list>\n#include <memory>\n")))
change("bsa.cpp", (("bool BsaSet::add(const std::string &path, std::string *err) {\n", """bool BsaArchive::has_block(const BsaFile &f, std::initializer_list<const char *> types) const {
    u8 raw[4096], d[8192];
    size_t n = std::min<size_t>(f.size, sizeof raw), p = 0, have = 0;
    if (!read_at(f.offset, raw, n)) return true;
    if (version_ == 104 && (flags_ & BSA_F_EMBED_NAMES)) p = 1 + (n ? raw[0] : 0u);
    if (!f.compressed) {
        if (p >= n) return true;
        std::memcpy(d, raw + p, have = n - p);
    } else {
        struct Z { z_stream s{}; bool ok = false; Z() { ok = inflateInit(&s) == Z_OK; } ~Z() { if (ok) inflateEnd(&s); } };
        static thread_local Z z;
        if (p + 4 >= n || !z.ok || inflateReset(&z.s) != Z_OK) return true;
        z.s.next_in = raw + p + 4, z.s.avail_in = (uInt)(n - p - 4), z.s.next_out = d, z.s.avail_out = sizeof d;
        const int r = inflate(&z.s, Z_SYNC_FLUSH);
        have = sizeof d - z.s.avail_out;
        if (r != Z_OK && r != Z_STREAM_END && r != Z_BUF_ERROR) return true;
    }
    // "Gamebryo File Format, Version 20.2.0.7\\n", version, endianness, user version, blocks, Bethesda's version, three short strings
    const u8 *line = (const u8 *)std::memchr(d, '\\n', std::min<size_t>(have, 64));
    if (!line || std::memcmp(d, "Gamebryo", 8)) return true;
    size_t at = (size_t)(line - d) + 1;
    if (at + 17 > have || d[at] != 7 || d[at + 1] || d[at + 2] != 2 || d[at + 3] != 20 || d[at + 4] != 1) return true;
    u32 uver = 0;
    std::memcpy(&uver, d + at + 5, 4);
    if (uver < 10) return true;
    at += 17;
    for (int i = 0; i < 3; i++) at += at < have ? 1u + d[at] : 0u;
    if (at + 2 > have) return true;
    u32 count = d[at] | (u32)d[at + 1] << 8;
    for (at += 2; count; count--) {
        u32 len;
        if (at + 4 > have) return true;
        std::memcpy(&len, d + at, 4);
        if (len > have || at + 4 + len > have) return true;
        for (const char *t : types)
            if (std::strlen(t) == len && !std::memcmp(t, d + at + 4, len)) return true;
        at += 4 + len;
    }
    return false;
}

bool BsaSet::has_block(const std::string &path, std::initializer_list<const char *> types) const {
    const BsaArchive *a = nullptr;
    const BsaFile *f = find(path, &a);
    return f && a && a->has_block(*f, types);
}

bool BsaSet::add(const std::string &path, std::string *err) {
"""),))
# (what turns up nothing in a model without these blocks)
change("main_particles.cpp", (("        std::vector<u8> bytes;\n        if (!extract_model(bsa, model, bytes, &p.err)) return p;\n",
                               '        std::vector<u8> bytes;\n        if (bsa.find(model) && !bsa.has_block(model, {"NiParticleSystem", "BSStripParticleSystem", "BSValueNode"})) return p.ok = true, p;\n'
                               "        if (!extract_model(bsa, model, bytes, &p.err)) return p;\n"),
                              ("        po.particles = true;\n        p.ok = nif_parse", "        po.particles = po.no_dirs = true;\n        p.ok = nif_parse")))
change("main_doors.cpp", (("                if (!bsa.find(model) || !bsa.extract(model, nd, &err)) continue;\n                if (!oska::read_prop_model(nd, it->second, err)) {",
                           "                if (!bsa.find(model)) continue;\n"
                           '                const bool moves = bsa.has_block(model, {"NiControllerSequence", "BSBehaviorGraphExtraData"});\n'
                           "                if (moves && !bsa.extract(model, nd, &err)) continue;\n"
                           "                if (moves && !oska::read_prop_model(nd, it->second, err)) {"),))
change("prop_clips.cpp", (("    po.skinned = po.collision = po.node_worlds = true;\n", "    po.skinned = po.collision = po.node_worlds = po.no_dirs = true;\n"),
                          ("        mo.skinned = mo.collision = true;\n        mo.moving = &names;\n", "        mo.skinned = mo.collision = mo.no_dirs = true;\n        mo.moving = &names;\n")))
change("main_effpal.cpp", (("        opt.skinned = true;\n", "        opt.skinned = opt.no_dirs = true;\n"),
                           ("        NifFile nif;\n        if (!bsa.extract(f, bytes, &err) || !nif_parse(bytes.data(), bytes.size(), NifParseOptions(), nif, err)) continue;\n",
                            "        NifFile nif;\n        NifParseOptions opt;\n        opt.no_dirs = true;\n"
                            "        if (!bsa.extract(f, bytes, &err) || !nif_parse(bytes.data(), bytes.size(), opt, nif, err)) continue;\n")))
t = (oskc / "collision.cpp").read_text(encoding="utf-8")
if t.count("    po.collision = true;\n") != 2:
    sys.exit("another version of OpenSK-Vita? collision.cpp")
(oskc / "collision.cpp").write_text(t.replace("    po.collision = true;\n", "    po.collision = po.no_dirs = true;\n"), encoding="utf-8", newline="\n")
# osk-collision has every model of the world in hand and says which have nothing loose: osk-physics leaves those out (most of them)
change("main_collision.cpp", (('        else if (a == "--report") report = next();\n', '        else if (a == "--report") report = next();\n        else if (a == "--still") still_out = next();\n'),
                              ("    std::string out, report;\n", "    std::string out, report, still_out, still;\n"),
                              ("            for (auto &kv : s.motion_types) motion[", "            if (it.ok && std::none_of(s.motion_types.begin(), s.motion_types.end(), [](const auto &kv) { return kv.first == 1 || kv.first == 2 || kv.first == 3 || kv.first == 6; })) still += it.path + \"\\n\";\n"
                               "            for (auto &kv : s.motion_types) motion["),
                              ("    pak.finish();\n", "    if (!still_out.empty()) write_text(still_out, still);\n    pak.finish();\n")))
change("main_physics.cpp", (("#include <osk/pak.h>\n", "#include <osk/pak.h>\n\n#include <unordered_set>\n"),
                            ("    std::vector<std::string> lists, prefixes;\n", "    std::vector<std::string> lists, prefixes;\n    std::unordered_set<std::string> still;\n"),
                            ('        else if (a == "--list") lists.push_back(next());\n', '        else if (a == "--list") lists.push_back(next());\n        else if (a == "--still") for (auto &s : read_lines(next())) still.insert(s);\n'),
                            ("        if (!set.find(model)) { it.missing = true; return; }\n", "        if (!set.find(model)) { it.missing = true; return; }\n        if (still.count(it.path)) { it.skip = \"-\"; return; }\n"),
                            ("        po.collision = true;\n", "        po.collision = po.no_dirs = true;\n")))

# The menus' pictures are drawn on canvases of the whole screen, one more for every mask: mostly empty ones, which only took time to
# clear and to go through. Now they are memory the system hands out where something is drawn, and know where that is.
change("swf.h", (("struct SwfCanvas {\n", """struct SwfPixels { // zeros
    float *p = nullptr;
    size_t n = 0;
    SwfPixels() = default;
    SwfPixels(SwfPixels &&o) noexcept : p(o.p), n(o.n) { o.p = nullptr, o.n = 0; }
    SwfPixels &operator=(SwfPixels &&o) noexcept { std::swap(p, o.p), std::swap(n, o.n); return *this; }
    ~SwfPixels() { clear(); }
    void clear() {
        if (p) munmap(p, n * sizeof *p);
        p = nullptr, n = 0;
    }
    void zeros(size_t count) {
        clear();
        if (!count) return;
        void *m = mmap(nullptr, count * sizeof *p, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED) throw std::bad_alloc();
        p = (float *)m, n = count;
    }
    float &operator[](size_t i) { return p[i]; }
    const float &operator[](size_t i) const { return p[i]; }
};
struct SwfCanvas {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; // where something may have been drawn
    void touch(int ax, int ay, int bx, int by) {
        if (x0 >= x1) x0 = ax, y0 = ay, x1 = bx, y1 = by;
        x0 = std::min(x0, ax), y0 = std::min(y0, ay), x1 = std::max(x1, bx), y1 = std::max(y1, by);
    }
"""),
                 ("    std::vector<float> px;  // w*h*4 premultiplied rgba 0..1\n", "    SwfPixels px;  // w*h*4 premultiplied rgba 0..1\n"),
                 ("        px.assign((size_t)w * h * 4, 0.f);\n", "        px.zeros((size_t)w * h * 4);\n        x0 = y0 = x1 = y1 = 0;\n"),
                 ("#include <map>\n", "#include <sys/mman.h>\n\n#include <algorithm>\n#include <map>\n#include <new>\n")))
change("swf.cpp", (("        if (mask) c *= (*mask)[(size_t)y * cv.w + x];\n", "        if (mask) c *= mask->px[((size_t)y * cv.w + x) * 4 + 3];\n"),
                   ("    const std::vector<float> *mask;  // optional clip coverage (w*h)\n", "    const SwfCanvas *mask;  // optional clip coverage: its alpha\n"),
                   ("    if (x0 >= x1 || y0 >= y1) return;\n", "    if (x0 >= x1 || y0 >= y1) return;\n    cv.touch(x0, y0, x1, y1);\n"),
                   ("        coverage(segs, cv.w, cv.h, S, cov, x0, y0, x1, y1);\n        for (int yy = y0; yy < y1; yy++)",
                    "        coverage(segs, cv.w, cv.h, S, cov, x0, y0, x1, y1);\n        if (x0 < x1 && y0 < y1) cv.touch(x0, y0, x1, y1);\n        for (int yy = y0; yy < y1; yy++)"),
                   ("                    coverage(segs, cv.w, cv.h, S, cov, x0, y0, x1, y1);\n                    for (int yy = y0; yy < y1; yy++)",
                    "                    coverage(segs, cv.w, cv.h, S, cov, x0, y0, x1, y1);\n                    if (x0 < x1 && y0 < y1) cv.touch(x0, y0, x1, y1);\n                    for (int yy = y0; yy < y1; yy++)"),
                   ("        u16 lo, hi;\n        std::vector<float> cov;\n", "        u16 lo, hi;\n        SwfCanvas cov;\n"),
                   ("""            SwfCanvas mc;
            mc.init(cv.w, cv.h);
            SwfCxform white;
            draw_char(mc, mv, p.id, cm, white, 0, p.name, ctx, nullptr);
            Clip c{p.depth, p.clip_depth, std::vector<float>((size_t)cv.w * cv.h)};
            for (size_t i = 0; i < c.cov.size(); i++) c.cov[i] = mc.px[i * 4 + 3];
            if (mask)
                for (size_t i = 0; i < c.cov.size(); i++) c.cov[i] *= (*mask)[i];
""", """            Clip c{p.depth, p.clip_depth, SwfCanvas()};
            c.cov.init(cv.w, cv.h);
            SwfCxform white;
            draw_char(c.cov, mv, p.id, cm, white, 0, p.name, ctx, nullptr);
            for (int y = c.cov.y0; mask && y < c.cov.y1; y++)
                for (int x = c.cov.x0; x < c.cov.x1; x++) c.cov.px[((size_t)y * cv.w + x) * 4 + 3] *= mask->px[((size_t)y * cv.w + x) * 4 + 3];
"""),
                   ("        const std::vector<float> *mk = mask;\n", "        const SwfCanvas *mk = mask;\n"),
                   ("               const std::string &inst, DrawCtx &ctx, const std::vector<float> *mask);\n", "               const std::string &inst, DrawCtx &ctx, const SwfCanvas *mask);\n"),
                   ("                 u32 frame, DrawCtx &ctx, const std::vector<float> *mask) {\n", "                 u32 frame, DrawCtx &ctx, const SwfCanvas *mask) {\n"),
                   ("               const std::string &inst, DrawCtx &ctx, const std::vector<float> *mask) {\n", "               const std::string &inst, DrawCtx &ctx, const SwfCanvas *mask) {\n")))
for name in "main_hud.cpp", "main_hudplain.cpp":
    change(name, (("    for (int y = 0; y < H; y++)\n        for (int x = 0; x < W; x++)\n            if (cv.px[", "    for (int y = cv.y0; y < cv.y1; y++)\n        for (int x = cv.x0; x < cv.x1; x++)\n            if (cv.px["),))

# Marks in the snow: whether a point lies under something is asked thousands of times of the same triangles, along one and the same direction.
change("mark_shapes.cpp", (("struct Corner { f32 at[3], n[3]; };", """// The same with what does not depend on the ray's origin worked out once.
struct Flat {
    f32 at[3], e1[3], e2[3], p[3], det;
    Flat(const Tri &t, const f32 *d) {
        for (int k = 0; k < 3; k++) at[k] = t.p[0].v[k], e1[k] = t.p[1].v[k] - at[k], e2[k] = t.p[2].v[k] - at[k];
        p[0] = d[1] * e2[2] - d[2] * e2[1], p[1] = d[2] * e2[0] - d[0] * e2[2], p[2] = d[0] * e2[1] - d[1] * e2[0], det = dot(e1, p);
    }
};
f32 meets(const Flat &t, const f32 *o, const f32 *d) {
    const f32 s[3] = {o[0] - t.at[0], o[1] - t.at[1], o[2] - t.at[2]}, un = dot(s, t.p);
    if (t.det > 0.f ? un < 0.f || un > t.det * 1.0001f : un > 0.f || un < t.det * 1.0001f) return -1e9f; // (mostly, and with no division)
    if (std::fabs(t.det) < 1e-6f) return -1e9f;
    const f32 u = un / t.det;
    if (u < 0.f || u > 1.f) return -1e9f;
    const f32 q[3] = {s[1] * t.e1[2] - s[2] * t.e1[1], s[2] * t.e1[0] - s[0] * t.e1[2], s[0] * t.e1[1] - s[1] * t.e1[0]}, v = dot(d, q) / t.det;
    return v < 0.f || u + v > 1.f ? -1e9f : dot(t.e2, q) / t.det;
}

struct Corner { f32 at[3], n[3]; };"""),
                           ("        const auto covered = [&](const f32 *at) {\n", "        std::vector<Flat> over;\n        for (const Tri &x : box) if (const Flat f(x, n); std::fabs(f.det) >= 1e-6f) over.push_back(f);\n        const auto covered = [&](const f32 *at) {\n"),
                           ("            for (const Tri &x : box) if (meets(x, o, n) > kCovered) return true;\n", "            for (const Flat &x : over) if (meets(x, o, n) > kCovered) return true;\n")))

# Animations: a curve's span is looked up, not walked to, and what is divided by is the same at every moment.
change("hkx.h", (("    int dims = 3;\n};\n", "    int dims = 3;\n    std::vector<double> inv; // for each order r and first knot i: 1 / (knot i + degree - r + 1  -  knot i)\n};\n"),))
change("hkx.cpp", (("    for (u32 i = 0; i < nk; i++) cv.knots[i] = c.base[c.p + i];\n", """    for (u32 i = 0; i < nk; i++) cv.knots[i] = c.base[c.p + i];
    cv.inv.assign((size_t)cv.degree * nk, 0.0);
    for (int r = 1; r <= cv.degree; r++)
        for (u32 i = 0; i + (u32)(cv.degree - r + 1) < nk; i++)
            if (const double den = cv.knots[i + (u32)(cv.degree - r + 1)] - cv.knots[i]; den != 0) cv.inv[(size_t)(r - 1) * nk + i] = 1.0 / den;
"""),
                   ("""        span = p;
        while (span < n && U[span + 1] <= u) span++;
""", """        span = (int)(std::upper_bound(U.begin() + p + 1, U.begin() + n + 1, u) - U.begin()) - 1;
"""),
                   ("""            int i = j + span - p;
            double den = U[i + p - r + 1] - U[i];
            double a = den != 0 ? (u - U[i]) / den : 0.0;
""", """            int i = j + span - p;
            double a = (u - U[i]) * cv.inv[(size_t)(r - 1) * U.size() + i];
""")))
# install.py runs steps that need nothing from each other side by side: here the long stages are cut into such parts. What a part leaves
# for another one is in a folder of its own.
def part(name, what="        D = self.data\n"):
    return "\n    def part_%s(self):\n%s" % (name, what)


A = '        A = self.data + "/Skyrim - Animations.bsa"\n'
same = lambda s: (s, s)
change("../../scripts/convert_all.py", (
    ('        self.run(self.t("osk-anim"), "convert", A, self.o("anims_turn.osk.tmp")', part("anims_turn", A) + '        self.run(self.t("osk-anim"), "convert", A, self.o("anims_turn.osk.tmp")'),
    ('        self.run(self.t("osk-ragdoll"), "--data"', part("anims_more", A) + '        self.run(self.t("osk-ragdoll"), "--data"'),
    ("        # every skinned mesh the actor records use", part("actors_npc") + "        # every skinned mesh the actor records use"),
    ("        # weapons and shields people carry\n", part("actors_static") + "        # weapons and shields people carry\n"),
    ('        for d in ("actors", "actors_npc", "actors_static"):\n            self.rmtree(self.w + "/" + d)\n', ""),
    ('"--out", S, "--lang", self.lang, "--ffmpeg",\n                 self.ffmpeg)\n        for name', '"--out", S, "--lang", self.lang, "--as-it-is", "--beam", "1")\n        for name'),
    ('S, D = self.scratch("effects"), self.data', "D = self.data"),
    ('        self.run(self.t("osk-snow"), "--data"', part("effects_snow", '        S, D = self.scratch("effects_snow"), self.data\n') + '        self.run(self.t("osk-snow"), "--data"'),
    ("""        self.run(self.t("osk-effpal"), "--data", D, "--out", self.o("effpal.osk.tmp"), "--layers", S + "/layers.txt")
        self.publish("effpal.osk")
""", ""),
    ('        with open(S + "/layers.txt"', '        with open(self.w + "/effects_pal/layers.txt"'),
    ("""        self.publish("snow_tex.osk")
""", """        self.publish("snow_tex.osk")
        self.rmtree(S)
""" + part("effects_pal", '        S, D = self.scratch("effects_pal"), self.data\n') + """        self.run(self.t("osk-effpal"), "--data", D, "--out", self.o("effpal.osk.tmp"), "--layers", S + "/layers.txt")
        self.publish("effpal.osk")
""" + part("effects_parts", '        S, D = self.scratch("effects_parts"), self.data\n')),
    ("        # the mesh parts of those models (glow cones", part("effects_magic", '        S, D, fx = self.w + "/effects_parts", self.data, self.read_lines(self.w + "/effects_parts/fx.txt")\n') + "        # the mesh parts of those models (glow cones"),
    ("""        self.publish("particles.osk")
""", """        self.publish("particles.osk")
        self.write_lines(S + "/fx.txt", fx)
"""),
    ("        # the movies are interface/NAME.swf", part("ui_movies", '        S, D = self.scratch("ui_movies"), self.data\n') + "        # the movies are interface/NAME.swf"),
    ("        # what the menus read from the plugins, and", "        self.rmtree(S)\n" + part("ui_items", '        S, D = self.scratch("ui_items"), self.data\n') + "        # what the menus read from the plugins, and"),
    # these two install.py has in its own way: here is only seen whether they are still what it goes by
    same("""        self.run(W, "--lang", L, "--data", D, "--mesh-variants", self.o("mesh_variants.txt"))
        self.run(W, "--lang", L, "--data", D, "--world", "Tamriel", "--whole", "--out", self.o("world_tamriel.osk.tmp"))
        self.publish("world_tamriel.osk")
        self.run_tee(self.o("logs/worlds_list.txt"), W, "--lang", L, "--data", D, "--all-worlds", "--exclude-worlds",
                     "CWTestHold,CWSiegeTestWorld,FXLightWorldSpace,Tamriel", "--exclude-pak",
                     self.o("world_tamriel.osk"), "--out", self.o("worlds.osk.tmp"))
        self.publish("worlds.osk")
        # exit 3 = a requested cell not found (never with --all-interiors)
        self.run(W, "--lang", L, "--data", D, "--all-interiors", "--out", self.o("interiors.osk.tmp"))
        self.publish("interiors.osk")
        self.run(W, "--lang", L, "--data", D, "--land-hide", self.o("landhide.osk.tmp"))
        self.publish("landhide.osk")
        self.run(W, "--lang", L, "--data", D, "--lights", self.o("lights.osk.tmp"))
        self.publish("lights.osk")
"""),
    ('"--outdir", self.out, "--data", self.data, "--variants",\n                 self.o("mesh_variants.txt"), *self.mesh_lists(dmdl=True)',
     '"--outdir", self.out, "--data", self.data, *self.walks(), "--variants",\n                 self.o("mesh_variants.txt"), *self.mesh_lists(dmdl=True)'),
    ("""        self.run(self.view, "--data", self.out, "--mesh-overlay", self.o("meshes_lodblk.osk"), *L, "--atsolid-scan",
                 self.o("atsolid.osk.tmp"))
""", """        self.run(self.t("osk-atsolid"), self.o("atsolid.osk.tmp"), *[self.o(n + ".osk") for n in ("meshes", "meshes_lodblk", "textures")], *L[1::2])
"""),
    ('self.run(self.t("osk-collision"), "--outdir", self.out, "--data", self.data, *self.mesh_lists', 'self.run(self.t("osk-collision"), "--outdir", self.out, "--data", self.data, *self.walks(), "--still", self.w + "/still.txt", *self.mesh_lists'),
    ('self.run(self.t("osk-physics"), "--data", self.data, *self.mesh_lists()', 'self.run(self.t("osk-physics"), "--data", self.data, "--still", self.w + "/still.txt", *self.mesh_lists()'),
    same("""        self.run(self.t("osk-pakorder"), "order", "--data", self.out + "/", "--out", S + "/pak_order.txt")
        for p in ("world_tamriel.osk", "interiors.osk", "meshes.osk", "textures.osk", "collision.osk"):
            self.run(self.t("osk-pakorder"), "apply", self.o(p), S + "/pak_order.txt", S + "/" + p)
            self.run(self.t("osk-pakorder"), "verify", self.o(p), S + "/" + p)
            replace(S + "/" + p, self.o(p))
        self.stage_textail()
"""),
    same('STAGES = ("records scripts questai env world anims horses werewolf killmoves tails actors player doors meshes world2 waters lodblk collision navmesh chargen wardrobe audio "\n'
         '          "voices effects ui worldmap lodsnow occmesh actorlod textail relayout atsolid pvs physics").split()\n')))
# osk-textail: read only the 128-byte header and the tiny mip tail in file-offset order (3 MB instead of 1.1 GB random seeks).
change("textail_build.cpp", (
    ('#include <cstring>\n', '#include <cstdio>\n#include <cstring>\n'),
    ("""        PakReader pr;
        if (!pr.open(path, err)) return false;
        for (const OskPakEntry &e : pr.entries()) {
            if (e.type != OSK_ASSET_TEXTURE) continue;
            if (!seen.insert(e.key).second) { r.duplicates++; continue; }
            r.textures++;
            if (!pr.read(e.key, payload, err)) return false;
            if (payload.size() < sizeof(OskTextureHeader)) { r.skipped_bad++; continue; }
            OskTextureHeader h;
            std::memcpy(&h, payload.data(), sizeof h);
            if (h.magic != OSK_TEXTURE_MAGIC || h.version != OSK_TEXTURE_VERSION || !h.mip_count ||
                h.mip_count > OSK_TEXTURE_MAX_MIPS || (u64)h.data_offset + h.data_size > payload.size()) {
                r.skipped_bad++;
                continue;
            }
            if (h.flags & OSK_TEXF_CUBE) { r.skipped_cube++; continue; }
            // LOD class = distant terrain tiles and LOD/tree-billboard ATLASES: a 16x16 mip of an atlas is a wrong
            // colour per object and loses the billboard alpha cutouts (solid light quads on the horizon, EMULATOR
            // capture 2026-12-08). They load whole through the normal gated path instead.
            if (h.tex_class == OSK_TEXCLASS_LOD) { r.skipped_lod++; continue; }
            u32 k = 0;
            while (k < h.mip_count && (((u32)h.width >> k) > max_dim || ((u32)h.height >> k) > max_dim)) k++;
            if (k >= h.mip_count) { r.skipped_big++; continue; }
            u32 off = k ? h.mip_offset[k] : 0;
            if (off >= h.data_size) { r.skipped_bad++; continue; }
            OskTexTailEntry t{};
            t.key = e.key;
            t.src_offset = e.offset;
            t.src_size = e.size;
            t.tail_offset = (u32)data.size();
            t.tail_size = h.data_size - off;
            t.full_data_size = h.data_size;
            t.width = h.width;
            t.height = h.height;
            t.flags = h.flags;
            t.mip_count = h.mip_count;
            t.format = h.format;
            t.layout = h.layout;
            t.tex_class = h.tex_class;
            t.first_mip = (u8)k;
            t.src_data_offset = h.data_offset;
            if (chain_ok(h)) { t.tail_flags |= OSK_TEXTAIL_F_CHAIN_OK; r.chain_ok++; }
            const u8 *src = payload.data() + h.data_offset + off;
            data.insert(data.end(), src, src + t.tail_size);""", """        PakReader pr;
        if (!pr.open(path, err)) return false;
        FILE *fp = std::fopen(path.c_str(), "rb");
        if (!fp) { if (err) *err = "cannot open " + path; return false; }
        std::vector<const OskPakEntry *> list;
        for (const OskPakEntry &e : pr.entries())
            if (e.type == OSK_ASSET_TEXTURE) list.push_back(&e);
        std::sort(list.begin(), list.end(), [](const OskPakEntry *a, const OskPakEntry *b) { return a->offset < b->offset; });
        for (const OskPakEntry *ep : list) {
            const OskPakEntry &e = *ep;
            if (!seen.insert(e.key).second) { r.duplicates++; continue; }
            r.textures++;
            if (e.size < sizeof(OskTextureHeader)) { r.skipped_bad++; continue; }
            OskTextureHeader h;
            if (std::fseek(fp, (long)e.offset, SEEK_SET) != 0 || std::fread(&h, sizeof h, 1, fp) != 1) { std::fclose(fp); if (err) *err = "short read"; return false; }
            if (h.magic != OSK_TEXTURE_MAGIC || h.version != OSK_TEXTURE_VERSION || !h.mip_count ||
                h.mip_count > OSK_TEXTURE_MAX_MIPS || (u64)h.data_offset + h.data_size > e.size) {
                r.skipped_bad++;
                continue;
            }
            if (h.flags & OSK_TEXF_CUBE) { r.skipped_cube++; continue; }
            if (h.tex_class == OSK_TEXCLASS_LOD) { r.skipped_lod++; continue; }
            u32 k = 0;
            while (k < h.mip_count && (((u32)h.width >> k) > max_dim || ((u32)h.height >> k) > max_dim)) k++;
            if (k >= h.mip_count) { r.skipped_big++; continue; }
            u32 off = k ? h.mip_offset[k] : 0;
            if (off >= h.data_size) { r.skipped_bad++; continue; }
            OskTexTailEntry t{};
            t.key = e.key;
            t.src_offset = e.offset;
            t.src_size = e.size;
            t.tail_offset = (u32)data.size();
            t.tail_size = h.data_size - off;
            t.full_data_size = h.data_size;
            t.width = h.width;
            t.height = h.height;
            t.flags = h.flags;
            t.mip_count = h.mip_count;
            t.format = h.format;
            t.layout = h.layout;
            t.tex_class = h.tex_class;
            t.first_mip = (u8)k;
            t.src_data_offset = h.data_offset;
            if (chain_ok(h)) { t.tail_flags |= OSK_TEXTAIL_F_CHAIN_OK; r.chain_ok++; }
            const size_t base = data.size();
            data.resize(base + t.tail_size);
            if (std::fseek(fp, (long)(e.offset + h.data_offset + off), SEEK_SET) != 0 || std::fread(data.data() + base, 1, t.tail_size, fp) != t.tail_size) {
                std::fclose(fp);
                if (err) *err = "short tail read";
                return false;
            }"""),
    ("        }\n    }\n    std::sort(ents.begin()", "        }\n        std::fclose(fp);\n    }\n    std::sort(ents.begin()")))
# Actor LOD: mmap paks with PakView and process in sequential disk offset order (no 350 MB single-threaded pre-read),
# plus NEON 4-wide quadric loops in meshoptimizer and skipping report-only ACMR cache analysis in mesh.cpp.
change("main_actorlod.cpp", (('#include "pak_read.h"\n', '#include "pak_read.h"\n#include "oskview/pak_view.h"\n'),
("""    std::map<u64, size_t> win;  // mesh key -> pak (last one wins)
    std::vector<std::unique_ptr<PakReader>> rd;
    for (const std::string &p : paks) {
        rd.emplace_back(new PakReader);
        std::string err;
        if (!rd.back()->open(p, &err)) { std::fprintf(stderr, "error: %s: %s\\n", p.c_str(), err.c_str()); return 1; }
        for (const OskPakEntry &e : rd.back()->entries())
            if (e.type == OSK_ASSET_MESH && (!only || e.key == only)) win[e.key] = rd.size() - 1;
    }
    std::vector<std::pair<u64, size_t>> work(win.begin(), win.end());
    std::vector<Result> res(work.size());
    std::vector<std::vector<u8>> src(work.size());
    std::atomic<size_t> next{0};
    for (size_t i = 0; i < work.size(); i++) rd[work[i].second]->read(work[i].first, src[i]);
    std::vector<std::thread> pool;
    for (u32 t = 0; t < threads; t++)
        pool.emplace_back([&] {
            for (size_t i; (i = next++) < work.size();) {
                res[i] = build(work[i].first, src[i], opt);
                std::vector<u8>().swap(src[i]);
            }
        });""", """    std::map<u64, std::pair<size_t, const OskPakEntry *>> win;  // mesh key -> (pak, entry)
    std::vector<std::unique_ptr<osk::PakView>> rd;
    for (const std::string &p : paks) {
        rd.emplace_back(new osk::PakView);
        if (!rd.back()->open(p.c_str())) { std::fprintf(stderr, "error: cannot open %s\\n", p.c_str()); return 1; }
        for (u32 ei = 0; ei < rd.back()->count(); ei++) {
            const OskPakEntry *e = rd.back()->entry(ei);
            if (e->type == OSK_ASSET_MESH && (!only || e->key == only)) win[e->key] = {rd.size() - 1, e};
        }
    }
    std::vector<std::pair<u64, size_t>> work;
    std::vector<const OskPakEntry *> ents;
    work.reserve(win.size()), ents.reserve(win.size());
    for (const auto &kv : win) work.push_back({kv.first, kv.second.first}), ents.push_back(kv.second.second);
    std::vector<size_t> ord(work.size());
    for (size_t i = 0; i < ord.size(); i++) ord[i] = i;
    std::sort(ord.begin(), ord.end(), [&](size_t a, size_t b) {
        return work[a].second != work[b].second ? work[a].second < work[b].second : ents[a]->offset < ents[b]->offset;
    });
    std::vector<Result> res(work.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (u32 t = 0; t < threads; t++)
        pool.emplace_back([&] {
            std::vector<u8> buf;
            for (size_t k; (k = next++) < ord.size();) {
                const size_t i = ord[k];
                const OskPakEntry *e = ents[i];
                const u8 *d = rd[work[i].second]->data(e);
                buf.assign(d, d + e->size);
                res[i] = build(work[i].first, buf, opt);
            }
        });""")))
change("mesh.cpp", (
    ("""        meshopt_VertexCacheStatistics before = meshopt_analyzeVertexCache(s.idx.data(), s.idx.size(), s.verts.size(), 32, 0, 0);
        st.acmr_before_sum += before.acmr * (s.idx.size() / 3);
        if (!opt.optimize) {
            st.acmr_after_sum += before.acmr * (s.idx.size() / 3);
            continue;
        }""", "        if (!opt.optimize) continue;"),
    ("""        meshopt_VertexCacheStatistics after = meshopt_analyzeVertexCache(s.idx.data(), s.idx.size(), s.verts.size(), 32, 0, 0);
        st.acmr_after_sum += after.acmr * (s.idx.size() / 3);
        st.acmr16_after_sum += meshopt_analyzeVertexCache(s.idx.data(), s.idx.size(), s.verts.size(), 16, 0, 0).acmr *
                               (s.idx.size() / 3);""", ""),
    ("""                if (!l) {
                    st.acmr_after_sum -= meshopt_analyzeVertexCache(idx.data(), idx.size(), subs[si].verts.size(), 32, 0, 0).acmr * (idx.size() / 3);
                    if (opt.optimize) st.acmr16_after_sum -= meshopt_analyzeVertexCache(idx.data(), idx.size(), subs[si].verts.size(), 16, 0, 0).acmr * (idx.size() / 3);
                }""", ""),
    ("""                if (!l) {
                    st.acmr_after_sum += meshopt_analyzeVertexCache(idx.data(), idx.size(), subs[si].verts.size(), 32, 0, 0).acmr * (idx.size() / 3);
                    if (opt.optimize) st.acmr16_after_sum += meshopt_analyzeVertexCache(idx.data(), idx.size(), subs[si].verts.size(), 16, 0, 0).acmr * (idx.size() / 3);
                }""", "")))
change("../../third_party/meshoptimizer/src/simplifier.cpp", (
    ("#include <string.h>\n", "#include <string.h>\n#ifdef __aarch64__\n#include <arm_neon.h>\n#endif\n"),
    ("""\tfor (size_t k = 0; k < attribute_count; ++k)
\t{
\t\tfloat a = va[k];
\t\tfloat g = v.x * G[k].gx + v.y * G[k].gy + v.z * G[k].gz + G[k].gw;

\t\tr += a * (a * Q.w - 2 * g);
\t}""", """\tsize_t k = 0;
#ifdef __aarch64__
\tfloat32x4_t acc = vdupq_n_f32(0.f);
\tconst float32x4_t vx = vdupq_n_f32(v.x), vy = vdupq_n_f32(v.y), vz = vdupq_n_f32(v.z), qw = vdupq_n_f32(Q.w);
\tfor (; k + 4 <= attribute_count; k += 4)
\t{
\t\tfloat32x4x4_t g4 = vld4q_f32(&G[k].gx);
\t\tfloat32x4_t a = vld1q_f32(va + k);
\t\tfloat32x4_t g = vaddq_f32(vaddq_f32(vmulq_f32(vx, g4.val[0]), vmulq_f32(vy, g4.val[1])), vaddq_f32(vmulq_f32(vz, g4.val[2]), g4.val[3]));
\t\tacc = vaddq_f32(acc, vmulq_f32(a, vsubq_f32(vmulq_f32(a, qw), vaddq_f32(g, g))));
\t}
\tr += vaddvq_f32(acc);
#endif
\tfor (; k < attribute_count; ++k)
\t{
\t\tfloat a = va[k];
\t\tfloat g = v.x * G[k].gx + v.y * G[k].gy + v.z * G[k].gz + G[k].gw;

\t\tr += a * (a * Q.w - 2 * g);
\t}"""),
    ("""\tfor (size_t k = 0; k < attribute_count; ++k)
\t{
\t\tfloat a0 = va0[k], a1 = va1[k], a2 = va2[k];

\t\t// compute gradient of eval(pos) for x/y/z/w
\t\t// the formulas below are obtained by directly computing derivative of eval(pos) = a0 * u + a1 * v + a2 * w
\t\tfloat gx = gx1 * (a1 - a0) + gx2 * (a2 - a0);
\t\tfloat gy = gy1 * (a1 - a0) + gy2 * (a2 - a0);
\t\tfloat gz = gz1 * (a1 - a0) + gz2 * (a2 - a0);
\t\tfloat gw = a0 - p0.x * gx - p0.y * gy - p0.z * gz;

\t\t// quadric encodes (eval(pos)-attr)^2; this means that the resulting expansion needs to compute, for example, pos.x * pos.y * K
\t\t// since quadrics already encode factors for pos.x * pos.y, we can accumulate almost everything in basic quadric fields
\t\t// note: for simplicity we scale all factors by weight here instead of outside the loop
\t\tQ.a00 += w * (gx * gx);
\t\tQ.a11 += w * (gy * gy);
\t\tQ.a22 += w * (gz * gz);

\t\tQ.a10 += w * (gy * gx);
\t\tQ.a20 += w * (gz * gx);
\t\tQ.a21 += w * (gz * gy);

\t\tQ.b0 += w * (gx * gw);
\t\tQ.b1 += w * (gy * gw);
\t\tQ.b2 += w * (gz * gw);

\t\tQ.c += w * (gw * gw);

\t\t// the only remaining sum components are ones that depend on attr; these will be addded during error evaluation, see quadricError
\t\tG[k].gx = w * gx;
\t\tG[k].gy = w * gy;
\t\tG[k].gz = w * gz;
\t\tG[k].gw = w * gw;
\t}""", """\tsize_t k = 0;
#ifdef __aarch64__
\tfloat32x4_t sa00 = vdupq_n_f32(0.f), sa11 = sa00, sa22 = sa00, sa10 = sa00, sa20 = sa00, sa21 = sa00, sb0 = sa00, sb1 = sa00, sb2 = sa00, sc = sa00;
\tconst float32x4_t vgx1 = vdupq_n_f32(gx1), vgx2 = vdupq_n_f32(gx2), vgy1 = vdupq_n_f32(gy1), vgy2 = vdupq_n_f32(gy2), vgz1 = vdupq_n_f32(gz1), vgz2 = vdupq_n_f32(gz2);
\tconst float32x4_t vp0x = vdupq_n_f32(p0.x), vp0y = vdupq_n_f32(p0.y), vp0z = vdupq_n_f32(p0.z), vw = vdupq_n_f32(w);
\tfor (; k + 4 <= attribute_count; k += 4)
\t{
\t\tfloat32x4_t a0 = vld1q_f32(va0 + k), d1 = vsubq_f32(vld1q_f32(va1 + k), a0), d2 = vsubq_f32(vld1q_f32(va2 + k), a0);
\t\tfloat32x4_t gx = vaddq_f32(vmulq_f32(vgx1, d1), vmulq_f32(vgx2, d2));
\t\tfloat32x4_t gy = vaddq_f32(vmulq_f32(vgy1, d1), vmulq_f32(vgy2, d2));
\t\tfloat32x4_t gz = vaddq_f32(vmulq_f32(vgz1, d1), vmulq_f32(vgz2, d2));
\t\tfloat32x4_t gw = vsubq_f32(vsubq_f32(vsubq_f32(a0, vmulq_f32(vp0x, gx)), vmulq_f32(vp0y, gy)), vmulq_f32(vp0z, gz));
\t\tsa00 = vaddq_f32(sa00, vmulq_f32(gx, gx)), sa11 = vaddq_f32(sa11, vmulq_f32(gy, gy)), sa22 = vaddq_f32(sa22, vmulq_f32(gz, gz));
\t\tsa10 = vaddq_f32(sa10, vmulq_f32(gy, gx)), sa20 = vaddq_f32(sa20, vmulq_f32(gz, gx)), sa21 = vaddq_f32(sa21, vmulq_f32(gz, gy));
\t\tsb0 = vaddq_f32(sb0, vmulq_f32(gx, gw)), sb1 = vaddq_f32(sb1, vmulq_f32(gy, gw)), sb2 = vaddq_f32(sb2, vmulq_f32(gz, gw));
\t\tsc = vaddq_f32(sc, vmulq_f32(gw, gw));
\t\tfloat32x4x4_t g4;
\t\tg4.val[0] = vmulq_f32(vw, gx), g4.val[1] = vmulq_f32(vw, gy), g4.val[2] = vmulq_f32(vw, gz), g4.val[3] = vmulq_f32(vw, gw);
\t\tvst4q_f32(&G[k].gx, g4);
\t}
\tQ.a00 += w * vaddvq_f32(sa00), Q.a11 += w * vaddvq_f32(sa11), Q.a22 += w * vaddvq_f32(sa22);
\tQ.a10 += w * vaddvq_f32(sa10), Q.a20 += w * vaddvq_f32(sa20), Q.a21 += w * vaddvq_f32(sa21);
\tQ.b0 += w * vaddvq_f32(sb0), Q.b1 += w * vaddvq_f32(sb1), Q.b2 += w * vaddvq_f32(sb2), Q.c += w * vaddvq_f32(sc);
#endif
\tfor (; k < attribute_count; ++k)
\t{
\t\tfloat a0 = va0[k], a1 = va1[k], a2 = va2[k];
\t\tfloat gx = gx1 * (a1 - a0) + gx2 * (a2 - a0);
\t\tfloat gy = gy1 * (a1 - a0) + gy2 * (a2 - a0);
\t\tfloat gz = gz1 * (a1 - a0) + gz2 * (a2 - a0);
\t\tfloat gw = a0 - p0.x * gx - p0.y * gy - p0.z * gz;
\t\tQ.a00 += w * (gx * gx), Q.a11 += w * (gy * gy), Q.a22 += w * (gz * gz);
\t\tQ.a10 += w * (gy * gx), Q.a20 += w * (gz * gx), Q.a21 += w * (gz * gy);
\t\tQ.b0 += w * (gx * gw), Q.b1 += w * (gy * gw), Q.b2 += w * (gz * gw), Q.c += w * (gw * gw);
\t\tG[k].gx = w * gx, G[k].gy = w * gy, G[k].gz = w * gz, G[k].gw = w * gw;
\t}""")))
change("CMakeLists.txt", (("add_library(oskc_lib", """set(e ${ETCPAK}) # github.com/wolfpld/etcpak
  add_library(etcpak STATIC ${e}/ProcessRGB.cpp ${e}/Tables.cpp ${e}/Decode.cpp ${e}/Dither.cpp ${e}/bcdec.c)
  set_target_properties(etcpak PROPERTIES CXX_STANDARD 20)
  target_include_directories(etcpak PUBLIC ${e})
  target_compile_options(etcpak PRIVATE -O3 ${ETCPAK_FLAGS})
  set_source_files_properties(audio_encode.cpp PROPERTIES COMPILE_OPTIONS -O3)
  set_source_files_properties(osk_etc2.cpp PROPERTIES COMPILE_OPTIONS "-O3;-std=c++20;${ETCPAK_FLAGS}")
  add_library(oskc_lib"""), ("target_compile_options(oskc_lib PRIVATE -O2)", "target_compile_options(oskc_lib PRIVATE -O3)"), ("target_link_libraries(oskc_lib PUBLIC ZLIB::ZLIB)", "target_link_libraries(oskc_lib PUBLIC ZLIB::ZLIB etcpak)")))
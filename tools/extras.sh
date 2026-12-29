#!/bin/bash
# What this port wants besides upstream's converted data, from the same copy of the game. After upstream's converter, before osk-etc2.
#   hud.osk, racemenu.osk    again, with the pictures of an Xbox controller's buttons, too, and in twice as fine pixels: the port draws
#                            them twice as large as a Vita, and they were made for a Vita's screen
#   the menus' .oswf/.oswz   again, for the same reason: drawings and letters in 1.5 times as fine pixels (a pixel on a screen 720 wide)
#   physics.osk              again, with loose things as big as they are drawn: Havok keeps a hull smaller than its body by the
#                            thickness of its skin, which upstream leaves off, so what was touched sank into tables by up to 3.5 units;
#                            and buckets, kettles and baskets hollow (upstream stops at eight pieces)
#   killmoves.osk            and one more animation for two, getting up on Odahviing; and the beat of a dragon's wing to its left and right
#   actors_npc.osk           again, with eyelids: the game shuts eyes by moving the points of the face (its morphs BlinkLeft, BlinkRight), which
#                            upstream leaves out; here each eye's are a bone at the head, as upstream has the jaw
#   doors.osk                again, with the scaffold of the rock traps that breaks (upstream has it stand for ever, and the rocks with it);
#                            and the signs of shops and inns in parts, with their weights and hinges, so that they swing (osk_hangs.cpp)
#   pvs.osk                  what can be seen from where in the walled cities (upstream's own, which takes 1-2 hours there: here on the
#                            processor's cores, 40-90 minutes). NO_PVS=1 leaves it out; the port runs without it, slower in cities.
# UPSTREAM: the OpenSK-Vita checkout; HOST: the folder where its tools were built (it has tools/oskc/osk-hud)
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "Usage: bash extras.sh UPSTREAM HOST SKYRIM_DATA CONVERTED_DATA" >&2
    exit 2
fi
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
osk=$(realpath "$1") host=$(realpath "$2") game=$(realpath "$3") data=$(realpath "$4") t=$(realpath "$2")/tools/oskc
[[ -f "$game/Skyrim.esm" && -f "$data/opensk_manifest.txt" ]] || { echo "No Skyrim.esm in $game or no opensk_manifest.txt in $data" >&2; exit 1; }
w=$(mktemp -d) n=$(nproc)
trap 'rm -rf "$w"' EXIT
put() { # into the data, with its size in the list the engine checks
    local size
    size=$(stat -c %s "$w/$1")
    mv "$w/$1" "$data/$1.tmp" && mv "$data/$1.tmp" "$data/$1"
    sed -i "s/^file $1 [0-9]*/file $1 $size/" "$data/opensk_manifest.txt"
    echo "$1: $size bytes"
}

python3 - "$osk/tools/oskc/main_hud.cpp" "$w/main_hud.cpp" "$osk/tools/oskc/swf_pak.inc" "$w/swf_pak.inc" <<'E'
import sys
def change(old, new, changes):
    t = open(old, encoding="utf-8").read()
    for a, b in changes:
        assert t.count(a) == 1, "another version of OpenSK-Vita? " + a
        t = t.replace(a, b)
    open(new, "w", encoding="utf-8").write(t)
change(sys.argv[1], sys.argv[2], ((' if (n.rfind("PS3_", 0) != 0) continue;', ' if (n.rfind("PS3_", 0) != 0 && n.rfind("360_", 0) != 0) continue;'),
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
change(sys.argv[3], sys.argv[4], (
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
E
g++ -O2 -std=gnu++17 -DOSK_HOST=1 -D_GNU_SOURCE=1 -I"$host/generated" -I"$osk/tools/oskc" -I"$osk/tools" -I"$osk/shared/include" -I"$osk/engine" "$w/main_hud.cpp" \
    "$t/liboskc_lib.a" -lz "$host"/engine/libosk_{game,world,asset,platform,anim,combat,core}.a -lpthread -lm -o "$w/osk-hud"
"$w/osk-hud" bake "$game" "$w/hud.osk" > /dev/null
"$w/osk-hud" bake-racemenu "$game" "$w/racemenu.osk" > /dev/null
put hud.osk
put racemenu.osk
python3 - "$osk/scripts" "$t" "$game" > "$w/movies.txt" <<'E'
import subprocess, sys
sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
from convert_all import UI_MOVIES
have = {l.split()[-1].lower() for l in subprocess.run([sys.argv[2] + "/osk-bsa", "list", "--prefix", "interface/", sys.argv[3] + "/Skyrim - Interface.bsa",
        sys.argv[3] + "/Update.bsa"], check=True, capture_output=True, text=True).stdout.splitlines() if l.split()}
for m in UI_MOVIES:
    if "book" not in m and m != "titles":
        print(m, next(c for c in (m + ".swf", "exported/" + m + ".gfx", m + ".gfx", "exported/" + m + ".swf") if "interface/" + c in have))
E
mkdir "$w/menus"
while read -r m file; do "$w/osk-hud" swf "$game" "$file" "$w/menus/$m.oswf" --lang English < /dev/null > "$w/$m.log"; done < "$w/movies.txt"
"$t/osk-oswz" "$w/menus" "$w"/menus/*.oswf > /dev/null
mv "$w"/menus/* "$w/"
while read -r m file; do put "$m.oswf"; put "$m.oswz"; done < "$w/movies.txt"

python3 - "$osk/tools/oskc/collision.cpp" "$w/collision.cpp" "$osk/tools/oskc/main_physics.cpp" "$w/main_physics.cpp" <<'E'
import sys
t = open(sys.argv[1], encoding="utf-8").read()
for a, b in (("            skin_ = std::max(skin_, r.f32_() * kHavokScale);\n            r.skip(8);\n            Vec3 h = rv3(r);\n",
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
""")):
    assert t.count(a) == 1, "another version of OpenSK-Vita?"
    t = t.replace(a, b)
open(sys.argv[2], "w", encoding="utf-8").write(t)
t = open(sys.argv[3], encoding="utf-8").read()
a = "pp.size() < 2 || pp.size() > 8)"
assert t.count(a) == 1, "another version of OpenSK-Vita?"
open(sys.argv[4], "w", encoding="utf-8").write(t.replace(a, a.replace("8", "24")))
E
g++ -O2 -std=gnu++17 -DOSK_HOST=1 -D_GNU_SOURCE=1 -I"$host/generated" -I"$osk/tools/oskc" -I"$osk/tools" -I"$osk/shared/include" -I"$osk/engine" \
    "$w/main_physics.cpp" "$w/collision.cpp" "$t/liboskc_lib.a" -lz "$host"/engine/libosk_{game,world,asset,platform,anim,combat,core}.a -lpthread -lm -o "$w/osk-physics"
"$t/osk-uirec" --lang English --data "$game" --out "$w/ui.osk" --models "$w/items.txt" > /dev/null # (what can be carried; the texts are not used)
lists=(--list "$w/items.txt")
for l in meshes_needed worlds_meshes_needed interiors_meshes_needed; do [[ -f "$data/$l.txt" ]] && lists+=(--list "$data/$l.txt"); done
"$w/osk-physics" --data "$game" "${lists[@]}" --out "$w/physics.osk" --threads "$n" > /dev/null
put physics.osk

python3 - > "$w/pairs.txt" <<'E'
a, man = "meshes/actors/", "meshes/actors/character/character assets/skeleton.hkx"
pairs = (("dragon", "character assets", "DragonProject", "human&dragon", "dragonmount"),)
print(f"skeleton {man}\nproject {man} DefaultMale.txt {a}character")
for who, assets, project, _, _ in pairs:
    print(f"skeleton {a}{who}/{assets}/skeleton.hkx\nproject {a}{who}/{assets}/skeleton.hkx {project}.txt {a}{who}")
for side in "left", "right":
    print(f"anim {a}dragon/character assets/skeleton.hkx {a}dragon/animations/ground_wingswipe{side}.hkx")
for who, assets, _, folder, clip in pairs:
    src = f"{a}sharedkillmoves/{folder}/paired_{clip}.hkx"
    print(f"paired |{man}|{src}|{a}character/animations/killmoves/{clip}.hkx")
    print(f"paired 2_|{a}{who}/{assets}/skeleton.hkx|{src}|{a}{who}/animations/killmoves/2_{clip}.hkx")
E
"$t/osk-anim" convert "$game/Skyrim - Animations.bsa" "$w/pairs.osk" "$w/pairs.md" "$w/pairs.txt" > /dev/null
python3 "$osk/scripts/pak_merge.py" "$w/killmoves.osk" "$data/killmoves.osk" "$w/pairs.osk" > /dev/null
put killmoves.osk

python3 - "$osk/tools/oskc/skin.cpp" "$w/skin.cpp" <<'E'
import sys
t = open(sys.argv[1], encoding="utf-8").read()
for a, b in (("// Influences of one vertex -> 4 (mesh bone, u8 weight) pairs summing to 255.\n", """/* An eyelid, from the head part's morph of that name: the points that move most fitted with one affine map of where they are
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
""")):
    assert t.count(a) == 1, "another version of OpenSK-Vita? " + a
    t = t.replace(a, b)
open(sys.argv[2], "w", encoding="utf-8").write(t)
E
g++ -O2 -std=gnu++17 -DOSK_HOST=1 -D_GNU_SOURCE=1 -I"$host/generated" -I"$osk/tools/oskc" -I"$osk/tools" -I"$osk/shared/include" -I"$osk/engine" \
    -I"$osk/third_party/meshoptimizer/src" "$osk/tools/oskc/main_skin.cpp" "$w/skin.cpp" "$t/liboskc_lib.a" -lz "$host"/engine/libosk_{game,world,asset,platform,anim,combat,core}.a -lpthread -lm -o "$w/osk-skin"
mkdir "$w/npc" # (it ends with 1 for the few models in the list that have no bones)
"$w/osk-skin" --outdir "$w/npc" --data "$game" --list "$data/actors_meshes_needed.txt" --variants "$data/actors_variants.txt" --anims "$data/anims.osk" \
    --out "$w/actors_npc.osk" --report "$w/actors_npc_report" --lip --threads "$n" > "$w/npc.log" || [[ -s "$w/actors_npc.osk" ]] || { tail -5 "$w/npc.log"; exit 1; }
put actors_npc.osk

python3 - "$osk/tools/oskc/prop_parts.cpp" "$w/prop_parts.cpp" <<'E'
import sys
t = open(sys.argv[1], encoding="utf-8").read()
a = '    {"astrolabe/lens/", "Open", "seq0", FORTH},'
assert t.count(a) == 1, "another version of OpenSK-Vita? " + a
open(sys.argv[2], "w", encoding="utf-8").write(t.replace(a, '    {"riggedrockfall/", "Break", "break", FORTH},\n' + a))
E
g++ -O2 -std=gnu++17 -DOSK_HOST=1 -D_GNU_SOURCE=1 -I"$host/generated" -I"$osk/tools/oskc" -I"$osk/tools" -I"$osk/shared/include" -I"$osk/engine" \
    -I"$osk/third_party/meshoptimizer/src" "$osk/tools/oskc/main_doors.cpp" "$w/prop_parts.cpp" "$t/liboskc_lib.a" -lz "$host"/engine/libosk_{game,world,asset,platform,anim,combat,core}.a \
    -lpthread -lm -o "$w/osk-doors"
"$w/osk-doors" --data "$game" --variants "$data/mesh_variants.txt" --out "$w/rest.osk" --textures-needed "$w/doors_textures.txt" > "$w/doors.log" 2>&1 || { tail -5 "$w/doors.log"; exit 1; }
g++ -O2 -std=gnu++17 -DOSK_HOST=1 -D_GNU_SOURCE=1 -I"$host/generated" -I"$osk/tools/oskc" -I"$osk/tools" -I"$osk/shared/include" -I"$osk/engine" "$here/osk_hangs.cpp" \
    "$t/liboskc_lib.a" -lz "$host"/engine/libosk_{game,world,asset,platform,anim,combat,core}.a -lpthread -lm -o "$w/osk-hangs"
lists=()
for l in meshes_needed worlds_meshes_needed interiors_meshes_needed; do [[ -f "$data/$l.txt" ]] && lists+=("$data/$l.txt"); done
"$w/osk-hangs" "$game" "$w/hangs.osk" "${lists[@]}" > "$w/hangs.log" || { tail -5 "$w/hangs.log"; exit 1; }
python3 "$osk/scripts/pak_merge.py" "$w/doors.osk" "$w/rest.osk" "$w/hangs.osk" > /dev/null
put doors.osk

rm -f "$data/worn.osk" "$data/worn_tex.osk" # what this script made before upstream 1.2.0 had its wardrobe.osk

if [[ -z "${NO_PVS:-}" && ! -s "$data/pvs.osk" ]]; then
    merge=()
    for c in 0x1A26F 0x1691D 0x16BB4 0x16D71 0x37EDF; do # Whiterun, Windhelm, Riften, Markarth, Solitude
        echo "$(date +%T) what can be seen in city $c"
        nice "$t/osk-pvs" --data "$data/" --world $c --out "$w/$c.osk" --threads "$n" --cpu > /dev/null
        merge+=(--merge "$w/$c.osk")
    done
    "$t/osk-pvs" "${merge[@]}" --out "$w/pvs.osk"
    put pvs.osk
fi
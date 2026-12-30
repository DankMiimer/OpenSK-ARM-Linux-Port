// What hangs on hinges: the signs of shops and inns. In the game the board swings when somebody jumps into it;
// upstream has the whole model stand still, and only its bracket is solid. For every such model (something fixed, and bodies that hang
// on it by hinges, one on the other): a mesh of each part that moves and one of what stands still, and a table with the weights, hinges
// and shapes that gles/kes_hang.inc.h swings them by. All of it is read from the user's own copy of the game.
//   osk-hangs SKYRIM_DATA OUT.osk LIST.txt...     (lists of models, as upstream's meshes_needed.txt; built by tools/build_converters.sh, run by tools/install.py)
#include "../gles/kes_hang.h"
#include "bsa.h"
#include "collision.h"
#include "mesh.h"
#include "nif.h"
#include "util.h"
#include "common/pak_writer.h"

#include <osk/hash.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

using namespace oska;
namespace {
const f32 kUnits = 69.99124f; // of the game to one of Havok's
f32 rf(const u8 *p) { f32 v; std::memcpy(&v, p, 4); return v; }
s32 ri(const u8 *p) { s32 v; std::memcpy(&v, p, 4); return v; }

struct Mesh { u64 key; std::vector<u8> payload; std::string name; };
struct Joint { s32 child, parent; f32 pivot[3], axis[3], lo, hi; };
void turn(const f32 m[12], const f32 v[3], f32 o[3]) { // a direction, of unit length again
    for (int i = 0; i < 3; i++) o[i] = m[i * 4] * v[0] + m[i * 4 + 1] * v[1] + m[i * 4 + 2] * v[2];
    const f32 l = std::sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
    for (int i = 0; i < 3; i++) o[i] /= l > 0 ? l : 1.f;
}
void place(const f32 m[12], const f32 v[3], f32 o[3]) {
    for (int i = 0; i < 3; i++) o[i] = m[i * 4] * v[0] + m[i * 4 + 1] * v[1] + m[i * 4 + 2] * v[2] + m[i * 4 + 3];
}

/* Where a rigid body lies in the model: a bhkRigidBodyT has a place of its own on its node. */
void stands(const f32 node[12], const u8 *body, bool own, f32 o[12]) {
    std::memcpy(o, node, 48);
    if (!own) return;
    const f32 x = rf(body + 68), y = rf(body + 72), z = rf(body + 76), w = rf(body + 80), t[3] = {rf(body + 52) * kUnits, rf(body + 56) * kUnits, rf(body + 60) * kUnits};
    const f32 q[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                      2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) o[r * 4 + c] = node[r * 4] * q[c] + node[r * 4 + 1] * q[3 + c] + node[r * 4 + 2] * q[6 + c];
        o[r * 4 + 3] = node[r * 4] * t[0] + node[r * 4 + 1] * t[1] + node[r * 4 + 2] * t[2] + node[r * 4 + 3];
    }
}

/* The mesh of what moves with node `n` ("" = with none); false = there is nothing to draw of it. */
bool draw(const NifFile &nif, const std::string &n, const std::string &model, const std::string &name, std::vector<Mesh> &out, u32 key[2], f32 sphere[4], std::string &err) {
    NifFile part = nif;
    part.geoms.clear();
    for (const NifGeom &g : nif.geoms)
        if (g.moving == n && classify_shape(g) == ShapeClass::Render) part.geoms.push_back(g);
    key[0] = key[1] = 0;
    if (part.geoms.empty()) return false;
    MeshResult res;
    if (!build_mesh(part, model, MeshOptions(), res, err)) return false;
    err = validate_oskm(res.payload.data(), res.payload.size());
    if (!err.empty()) return false;
    const u64 k = osk_path_key(name.c_str());
    key[0] = (u32)k, key[1] = (u32)(k >> 32);
    std::memcpy(sphere, ((const OskMeshHeader *)(const void *)res.payload.data())->sphere, 16);
    out.push_back({k, res.payload, name});
    return true;
}

/* "" = it hangs and is in the table; else why not ("-": nothing on hinges). */
std::string hang(const std::string &path, const std::vector<u8> &d, std::vector<Mesh> &meshes, std::vector<KesHang> &all, std::vector<KesHangPart> &parts) {
    std::string err;
    NifFile nif;
    NifParseOptions po;
    po.collision = true;
    if (!nif_parse(d.data(), d.size(), po, nif, err)) return "-";
    const NifBlockTable &bt = nif.blocks;
    std::vector<s32> hinges;
    for (size_t i = 0; i < bt.type_of.size(); i++) {
        const std::string &t = bt.type((s32)i);
        if (t == "bhkLimitedHingeConstraint" || (t == "bhkMalleableConstraint" && ri(d.data() + bt.offs[i] + 16) == 2)) hinges.push_back((s32)i);
    }
    if (hinges.empty()) return "-";
    for (size_t i = 0; i < bt.type_of.size(); i++) if (bt.type((s32)i) == "NiControllerManager") return "it moves by clips of its own";
    std::map<s32, const NifCollisionRef *> of; // a rigid body's node
    for (const NifCollisionRef &c : nif.collisions) {
        const s32 b = ri(d.data() + bt.offs[(size_t)c.block] + 6);
        if (bt.valid(b) && !bt.type(b).compare(0, 12, "bhkRigidBody")) of[b] = &c;
    }
    std::vector<Joint> js;
    for (s32 h : hinges) {
        const u8 *q = d.data() + bt.offs[(size_t)h], *x = q + 16;
        if (bt.type(h) == "bhkMalleableConstraint") x += 20;
        if (x + 32 * 4 + 12 > q + bt.sizes[(size_t)h]) return "a hinge of another size";
        Joint j{ri(q + 4), ri(q + 8), {0, 0, 0}, {0, 0, 0}, rf(x + 128), rf(x + 132)};
        if (!of.count(j.child) || !of.count(j.parent)) return "a hinge to nothing";
        f32 mc[12], mp[12];
        stands(of[j.child]->world, d.data() + bt.offs[(size_t)j.child], bt.type(j.child) == "bhkRigidBodyT", mc);
        stands(of[j.parent]->world, d.data() + bt.offs[(size_t)j.parent], bt.type(j.parent) == "bhkRigidBodyT", mp);
        f32 p[3], pb[3], other[3], a[3] = {rf(x), rf(x + 4), rf(x + 8)}, b[3] = {rf(x + 64), rf(x + 68), rf(x + 72)}, ab[3];
        for (int k = 0; k < 3; k++) p[k] = rf(x + 48 + k * 4) * kUnits, pb[k] = rf(x + 112 + k * 4) * kUnits;
        place(mc, p, j.pivot), place(mp, pb, other);
        turn(mc, a, j.axis), turn(mp, b, ab);
        const f32 off = std::hypot(j.pivot[0] - other[0], std::hypot(j.pivot[1] - other[1], j.pivot[2] - other[2]));
        if (off > 4.f) return "a hinge that is torn";
        if (j.axis[0] * ab[0] + j.axis[1] * ab[1] + j.axis[2] * ab[2] < 0.9f) return "a hinge that is bent";
        if (!(j.hi > j.lo) || j.lo > 0.05f || j.hi < -0.05f) return "a hinge with no way to go";
        js.push_back(j);
    }
    // what hangs on what, from the fixed end
    ColOptions dyn;
    dyn.only_dynamic = true;
    dyn.phantoms = false;
    auto body = [&](s32 b, ColSoup &soup) {
        NifFile one = nif;
        one.collisions.erase(std::remove_if(one.collisions.begin(), one.collisions.end(), [&](const NifCollisionRef &c) { return c.block != of[b]->block; }), one.collisions.end());
        ColStats st;
        std::string e;
        return extract_collision(one, d.data(), d.size(), dyn, soup, st, e) && soup.bodies.size() == 1;
    };
    std::set<s32> moves, root;
    std::map<s32, ColSoup> soups;
    for (auto &k : of) {
        ColSoup s;
        if (body(k.first, s)) moves.insert(k.first), soups[k.first] = std::move(s);
        else root.insert(k.first);
    }
    std::vector<const Joint *> order;
    std::map<s32, int> at;
    for (bool more = true; more;) {
        more = false;
        for (const Joint &j : js) {
            if (at.count(j.child) || !moves.count(j.child) || !(root.count(j.parent) || at.count(j.parent))) continue;
            at[j.child] = (int)order.size(), order.push_back(&j), more = true;
        }
    }
    if (order.empty()) return "nothing fixed";
    if (order.size() != moves.size() || js.size() != order.size()) return "bodies that hang on nothing";
    if (order.size() > KES_HANG_PARTS) return "too many parts";

    std::set<std::string> names;
    for (const Joint *j : order) names.insert(of[j->child]->owner_name);
    if (names.size() != order.size()) return "two parts of one name";
    po.moving = &names, po.moving_nearest = true;
    NifFile cut;
    if (!nif_parse(d.data(), d.size(), po, cut, err)) return err;
    std::vector<Mesh> made;
    KesHang H;
    std::memset(&H, 0, sizeof H);
    std::vector<KesHangPart> mine;
    bool any = false;
    for (size_t i = 0; i < order.size(); i++) {
        const Joint &j = *order[i];
        const ColSoup &s = soups[j.child];
        const ColSoup::Body &b = s.bodies[0];
        KesHangPart p;
        std::memset(&p, 0, sizeof p);
        any |= draw(cut, of[j.child]->owner_name, path, path + "#hang" + std::to_string(i), made, p.mesh, p.sphere, err);
        p.parent = at.count(j.parent) ? at[j.parent] : -1;
        std::memcpy(p.pivot, j.pivot, 12), std::memcpy(p.axis, j.axis, 12);
        p.lo = std::min(j.lo, 0.f), p.hi = std::max(j.hi, 0.f);
        p.mass = b.mass, p.lin_damp = b.lin_damp, p.ang_damp = b.ang_damp;
        p.material = b.material, p.layer = b.layer;
        std::memcpy(p.com, b.com, 12);
        for (int r = 0; r < 3; r++) // R diag(I) R^T
            for (int c = 0; c < 3; c++)
                for (int k = 0; k < 3; k++) p.inertia[r * 3 + c] += b.rot[r * 3 + k] * b.inertia[k] * b.rot[c * 3 + k];
        // its box, along the axes of its node
        const f32 *m = of[j.child]->world;
        f32 lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (int k = 0; k < 3; k++) {
            const f32 l = std::sqrt(m[k] * m[k] + m[4 + k] * m[4 + k] + m[8 + k] * m[8 + k]);
            for (int r = 0; r < 3; r++) p.box_axis[k][r] = m[r * 4 + k] / l;
            for (size_t v = 0; v + 2 < s.verts.size(); v += 3) {
                const f32 t = s.verts[v] * p.box_axis[k][0] + s.verts[v + 1] * p.box_axis[k][1] + s.verts[v + 2] * p.box_axis[k][2];
                lo[k] = std::min(lo[k], t), hi[k] = std::max(hi[k], t);
            }
        }
        for (int k = 0; k < 3; k++) {
            p.box_half[k] = std::max(0.5f, (hi[k] - lo[k]) * 0.5f);
            for (int r = 0; r < 3; r++) p.box_mid[r] += p.box_axis[k][r] * (hi[k] + lo[k]) * 0.5f;
        }
        if (!(p.mass > 0.f) || !(p.inertia[0] + p.inertia[4] + p.inertia[8] > 0.f)) return "a part without weight";
        mine.push_back(p);
    }
    if (!any) return "its skin bends with it"; // (the birds and rabbits of a larder)
    draw(cut, "", path, path + "#hangs", made, H.still, H.still_sphere, err);
    const u64 key = osk_path_key(path.c_str());
    H.mesh[0] = (u32)key, H.mesh[1] = (u32)(key >> 32);
    H.first = (u32)parts.size(), H.count = (u32)mine.size();
    all.push_back(H);
    parts.insert(parts.end(), mine.begin(), mine.end());
    meshes.insert(meshes.end(), made.begin(), made.end());
    return "";
}
} // namespace

int main(int argc, char **argv) {
    if (argc < 4) { std::fprintf(stderr, "usage: osk-hangs SKYRIM_DATA OUT.osk LIST.txt...\n"); return 2; }
    BsaSet set;
    std::string err;
    if (!set.open_data_dir(argv[1], {"Meshes"}, &err)) { std::fprintf(stderr, "error: %s\n", err.c_str()); return 1; }
    std::set<std::string> paths;
    for (int i = 3; i < argc; i++)
        for (auto &s : read_lines(argv[i])) paths.insert(norm_path(s));
    std::vector<Mesh> meshes;
    std::vector<KesHang> all;
    std::vector<KesHangPart> parts;
    for (const std::string &p : paths) {
        std::vector<u8> d;
        if (!ends_with(p, ".nif") || p.find("/actors/") != std::string::npos || !set.has_block(p, {"bhkLimitedHingeConstraint", "bhkMalleableConstraint"}) || !set.extract(p, d, &err)) continue;
        const std::string why = hang(p, d, meshes, all, parts);
        if (why.empty()) std::printf("%s: %u\n", p.c_str(), all.back().count);
        else if (why != "-") std::printf("not %s: %s\n", p.c_str(), why.c_str());
    }
    if (all.size() > KES_HANG_MODELS) { std::fprintf(stderr, "error: too many models\n"); return 1; }
    if (all.empty()) { std::fprintf(stderr, "error: nothing hangs in this list\n"); return 1; }
    std::sort(all.begin(), all.end(), [](const KesHang &a, const KesHang &b) { return ((u64)a.mesh[1] << 32 | a.mesh[0]) < ((u64)b.mesh[1] << 32 | b.mesh[0]); });
    KesHangHead h = {KES_HANG_MAGIC, KES_HANG_VERSION, (u32)all.size(), (u32)parts.size()};
    std::vector<u8> t((const u8 *)&h, (const u8 *)(&h + 1));
    t.insert(t.end(), (const u8 *)all.data(), (const u8 *)(all.data() + all.size()));
    t.insert(t.end(), (const u8 *)parts.data(), (const u8 *)(parts.data() + parts.size()));
    osk::PakWriter w;
    bool ok = w.open(argv[2]) && w.add(osk_path_key(KES_HANG_PATH), OSK_ASSET_RECORDS, t.data(), t.size(), KES_HANG_PATH);
    for (const Mesh &m : meshes) ok = ok && w.add(m.key, OSK_ASSET_MESH, m.payload.data(), m.payload.size(), m.name);
    if (!ok || !w.finish()) { std::fprintf(stderr, "error: cannot write %s\n", argv[2]); return 1; }
    std::printf("%zu models that hang, %zu parts\n", all.size(), parts.size());
}

// osk-atsolid: atsolid.osk (osk/atsolid.h), the materials whose alpha test never throws a texel away, so that the game may draw them as
// solid. The rules are those of upstream's `osk-view --atsolid-scan`, which decodes DXT, and a texture as often as a model wears it. Here
// the textures are ETC2 (osk_etc2.cpp), so what is looked at is what the graphics chip will see; every one is read once, for all that wear it,
// only its alpha, and several are done at a time.
//
//   osk-atsolid OUT.osk PAK.osk...     the packs in the order in which the game mounts them: what is in a later one counts
#include "../../engine/gfx/gfx_meshlod.h"
#include "common/pak_writer.h"
#include "oskview/pak_view.h"

#include <osk/atsolid.h>
#include <osk/hash.h>
#include <osk/mesh.h>
#include <osk/texture.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
#include <vector>

namespace {
struct Alpha { // of one texture, every level
    struct Level { int w, h, least; std::vector<u8> a; };
    std::vector<Level> level;

    // the least one a triangle can meet: in the box around its corners and a texel more, or `stop` or less as soon as there is one
    int least(float u0, float u1, float v0, float v1, int stop) const {
        int m = 255;
        for (const Level &l : level) {
            if (l.least > stop) { m = std::min(m, l.least); continue; }
            int x0 = (int)std::floor(u0 * l.w) - 1, x1 = (int)std::ceil(u1 * l.w) + 1, y0 = (int)std::floor(v0 * l.h) - 1, y1 = (int)std::ceil(v1 * l.h) + 1;
            if (x1 - x0 >= l.w) x0 = 0, x1 = l.w - 1;
            if (y1 - y0 >= l.h) y0 = 0, y1 = l.h - 1;
            for (int y = y0; y <= y1; y++) {
                const u8 *row = &l.a[(size_t)(((y % l.h) + l.h) % l.h) * l.w];
                for (int x = x0; x <= x1; x++) m = std::min(m, (int)row[((x % l.w) + l.w) % l.w]);
                if (m <= stop) return m;
            }
        }
        return m;
    }
};

size_t swizzled(u32 x, u32 y, u32 w, u32 h) { // upstream's gxm_swizzle_index
    const u32 m = std::min(w, h);
    size_t at = 0, k = 0;
    for (; (1u << k) < m; k++) at |= (size_t)(x >> k & 1) << (2 * k + 1) | (size_t)(y >> k & 1) << (2 * k);
    return at | (size_t)((w > h ? x : y) >> k) << (2 * k);
}

const s8 k_eac[16][8] = {{-3, -6, -9, -15, 2, 5, 8, 14}, {-3, -7, -10, -13, 2, 6, 9, 12}, {-2, -5, -8, -13, 1, 4, 7, 12}, {-2, -4, -6, -13, 1, 3, 5, 12},
    {-3, -6, -8, -12, 2, 5, 7, 11}, {-3, -7, -9, -11, 2, 6, 8, 10}, {-4, -7, -8, -11, 3, 6, 7, 10}, {-3, -5, -8, -11, 2, 4, 7, 10},
    {-2, -6, -8, -10, 1, 5, 7, 9}, {-2, -5, -8, -10, 1, 4, 7, 9}, {-2, -4, -8, -10, 1, 3, 7, 9}, {-2, -5, -7, -10, 1, 4, 6, 9},
    {-3, -4, -7, -10, 2, 3, 6, 9}, {-1, -2, -3, -10, 0, 1, 2, 9}, {-4, -6, -8, -9, 3, 5, 7, 8}, {-3, -5, -7, -9, 2, 4, 6, 8}};

void block(const u8 *p, bool eac, u8 out[16]) { // texel y * 4 + x
    u64 v = 0;
    for (int i = 0; i < 8; i++) v = v << 8 | p[i];
    for (int k = 0; k < 16; k++) { // the format goes down the columns
        u8 &a = out[(k & 3) * 4 + (k >> 2)];
        if (eac) a = (u8)std::clamp((int)(v >> 56) + k_eac[v >> 48 & 15][v >> (45 - 3 * k) & 7] * (int)(v >> 52 & 15), 0, 255);
        else a = !(v >> 33 & 1) && (v >> k & 1) == 0 && (v >> (k + 16) & 1) ? 0 : 255; // paint 2 is the hole where the block is not marked as solid
    }
}

bool decode(const u8 *p, u32 size, Alpha &t) {
    const OskTextureHeader *h = (const OskTextureHeader *)p;
    if (size < sizeof *h || h->magic != OSK_TEXTURE_MAGIC || h->flags & OSK_TEXF_CUBE || (u64)h->data_offset + h->data_size > size) return false;
    const bool bc = h->format >= OSK_TEX_UBC1 && h->format <= OSK_TEX_UBC3, sw = h->layout == OSK_TEX_LAYOUT_SWIZZLED;
    if (!bc && h->format != OSK_TEX_RGBA8) return false;
    t.level.resize(std::max<u32>(1, h->mip_count));
    for (size_t m = 0; m < t.level.size(); m++) {
        Alpha::Level &l = t.level[m];
        l.w = std::max(1, h->width >> m), l.h = std::max(1, h->height >> m);
        l.a.assign((size_t)l.w * l.h, 255);
        const u8 *d = p + h->data_offset + h->mip_offset[m];
        const u32 n = bc ? 4 : 1, w = ((u32)l.w + n - 1) / n, rows = ((u32)l.h + n - 1) / n, pitch = sw ? w : (OSK_ALIGN_UP((u32)l.w, 8u) + n - 1) / n;
        const u32 bytes = h->format == OSK_TEX_UBC1 ? 8 : bc ? 16 : 4;
        for (u32 y = 0; y < rows; y++)
            for (u32 x = 0; x < w; x++) {
                const u8 *s = d + (sw ? swizzled(x, y, w, rows) : (size_t)y * pitch + x) * bytes;
                if (!bc) { l.a[(size_t)y * w + x] = s[3]; continue; }
                u8 a[16];
                block(s, bytes == 16, a);
                for (int k = 0; k < 16; k++)
                    if ((int)x * 4 + (k & 3) < l.w && (int)y * 4 + (k >> 2) < l.h) l.a[(size_t)(y * 4 + (u32)(k >> 2)) * l.w + x * 4 + (u32)(k & 3)] = a[k];
            }
        l.least = *std::min_element(l.a.begin(), l.a.end());
    }
    return true;
}

float half(u16 h) {
    const int e = h >> 10 & 31, m = h & 1023;
    const float v = e == 31 ? (m ? NAN : INFINITY) : e ? std::ldexp((float)(m | 1024), e - 25) : std::ldexp((float)m, -24);
    return h >> 15 ? -v : v;
}

struct Model { const osk::PakView *pak; const OskPakEntry *e; const OskMeshHeader *h; u32 used; std::atomic<u32> ok; };
struct Wearer { Model *m; u32 part; };

bool never(const Model &m, u32 part, const Alpha &t) { // is the material's test passed everywhere on this part?
    const u8 *base = (const u8 *)m.h;
    const OskSubmesh &s = ((const OskSubmesh *)(base + m.h->submesh_offset))[part];
    const OskMaterial &mat = ((const OskMaterial *)(base + m.h->material_offset))[s.material < m.h->material_count ? s.material : 0];
    const u8 *vb = base + m.h->vertex_offset;
    const u16 *ib = (const u16 *)(base + m.h->index_offset);
    const float opaque = mat.alpha > 0 ? mat.alpha : 1.f;
    const int need = mat.alpha_ref + OSK_ATSOLID_MARGIN;
    const OskMeshLodTable *lod = osk_meshlod_table(m.h, m.e->size);
    for (u32 l = 0; l <= (lod ? lod->level_count : 0); l++) { // all that may be drawn: the whole part, and as it is further away
        const OskMeshLodRange *r = l ? &osk_meshlod_ranges(lod)[(l - 1) * m.h->submesh_count + part] : nullptr;
        const u16 *tri = ib + (r ? r->index_first : s.index_first);
        for (u32 i = 0; i + 2 < (r ? r->index_count : s.index_count); i += 3) {
            float u0 = 1e30f, u1 = -1e30f, v0 = 1e30f, v1 = -1e30f, a = 1.f;
            for (int k = 0; k < 3; k++) {
                if (tri[i + k] >= s.vertex_count) return false;
                const u8 *p = vb + (size_t)(s.vertex_first + tri[i + k]) * m.h->vertex_stride;
                const u16 *uv = (const u16 *)(p + 12);
                const float u = half(uv[0]) * mat.uv_scale[0] + mat.uv_offset[0], v = half(uv[1]) * mat.uv_scale[1] + mat.uv_offset[1];
                if (!std::isfinite(u) || !std::isfinite(v)) return false;
                u0 = std::min(u0, u), u1 = std::max(u1, u), v0 = std::min(v0, v), v1 = std::max(v1, v), a = std::min(a, p[16 + 3] / 255.f);
            }
            a *= opaque;
            if (a * 255.f <= (float)need) return false;
            const int stop = (int)std::floor(need / a);
            if (t.least(u0, u1, v0, v1, stop) <= stop) return false;
        }
    }
    return true;
}
} // namespace

int main(int argc, char **argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: osk-atsolid OUT.osk PAK.osk...\n"); return 2; }
    std::vector<std::unique_ptr<osk::PakView>> paks;
    for (int i = 2; i < argc; i++) {
        paks.push_back(std::make_unique<osk::PakView>());
        if (!paks.back()->open(argv[i])) { std::fprintf(stderr, "osk-atsolid: cannot read %s\n", argv[i]); return 1; }
    }
    std::map<u64, std::pair<size_t, const OskPakEntry *>> meshes;
    for (size_t pi = 0; pi < paks.size(); pi++)
        for (u32 i = 0; i < paks[pi]->count(); i++)
            if (const OskPakEntry *e = paks[pi]->entry(i); e->type == OSK_ASSET_MESH) meshes[e->key] = {pi, e};

    std::vector<std::pair<size_t, const OskPakEntry *>> ordered;
    ordered.reserve(meshes.size());
    for (const auto &[key, at] : meshes) ordered.push_back(at);
    std::sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) {
        return a.first != b.first ? a.first < b.first : a.second->offset < b.second->offset;
    });

    std::vector<std::unique_ptr<Model>> models;
    std::map<const u8 *, std::pair<u32, std::vector<Wearer>>> textures; // by where they are, for the card's sake
    for (const auto &[pi, e] : ordered) {
        const osk::PakView *pv = paks[pi].get();
        const OskMeshHeader *h = (const OskMeshHeader *)pv->data(e);
        if (e->size < sizeof *h || h->magic != OSK_MESH_MAGIC || h->version != OSK_MESH_VERSION) continue;
        if (h->vertex_format != OSK_VF_STATIC && h->vertex_format != OSK_VF_STATIC_NM) continue; // people fade, and have hair
        const OskMaterial *mat = (const OskMaterial *)((const u8 *)h + h->material_offset);
        const OskSubmesh *parts = (const OskSubmesh *)((const u8 *)h + h->submesh_offset);
        const u32 not_these = OSK_MAT_ALPHA_BLEND | OSK_MAT_EFFECT | OSK_MAT_WATER | OSK_MAT_SKY | OSK_MAT_REFRACTION | OSK_MAT_DECAL | OSK_MAT_NO_ZWRITE | OSK_MAT_SHADER_ANIM;
        u32 may = 0;
        for (u32 i = 0; i < h->material_count && i < 32; i++)
            if (mat[i].flags & OSK_MAT_ALPHA_TEST && !(mat[i].flags & not_these) && mat[i].diffuse_key && mat[i].shader_class != OSK_SHADER_EFFECT &&
                mat[i].shader_class != OSK_SHADER_WATER && mat[i].shader_class != OSK_SHADER_SKY)
                may |= 1u << i;
        if (!may) continue;
        models.emplace_back(new Model{pv, e, h, 0, {may}});
        for (u32 i = 0; i < h->submesh_count; i++) {
            const u32 m = parts[i].material < h->material_count ? parts[i].material : 0;
            if (m > 31 || !(may >> m & 1)) continue;
            models.back()->used |= 1u << m;
            const u8 *t = nullptr;
            u32 size = 0;
            for (auto p = paks.rbegin(); p != paks.rend() && !t; ++p) t = (*p)->get(mat[m].diffuse_key, &size);
            if (t) textures[t].first = size, textures[t].second.push_back({models.back().get(), i});
            else models.back()->ok &= ~(1u << m);
        }
    }

    std::vector<std::pair<const u8 *, const std::pair<u32, std::vector<Wearer>> *>> list;
    for (const auto &[p, t] : textures) list.push_back({p, &t});
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (unsigned n = std::max(1u, std::thread::hardware_concurrency()); n; n--)
        pool.emplace_back([&] {
            for (size_t i; (i = next++) < list.size();) {
                Alpha t;
                const bool there = decode(list[i].first, list[i].second->first, t);
                for (const Wearer &w : list[i].second->second) {
                    const OskSubmesh &s = ((const OskSubmesh *)((const u8 *)w.m->h + w.m->h->submesh_offset))[w.part];
                    const u32 bit = 1u << (s.material < w.m->h->material_count ? s.material : 0);
                    if (w.m->ok & bit && !(there && never(*w.m, w.part, t))) w.m->ok &= ~bit;
                }
            }
        });
    for (auto &t : pool) t.join();

    std::vector<OskAtSolidEntry> found;
    OskAtSolidHeader h{};
    for (const auto &m : models)
        if (const u32 mask = m->ok & m->used) found.push_back({m->e->key, m->e->offset, m->e->size, mask}), h.materials += (u32)__builtin_popcount(mask);
    std::sort(found.begin(), found.end(), [](const OskAtSolidEntry &a, const OskAtSolidEntry &b) { return a.mesh_key < b.mesh_key; });
    h.magic = OSK_ATSOLID_MAGIC, h.version = OSK_ATSOLID_VERSION, h.header_size = h.entry_offset = sizeof h, h.entry_count = (u32)found.size();
    std::vector<u8> out(sizeof h + found.size() * sizeof found[0]);
    std::memcpy(out.data(), &h, sizeof h);
    if (!found.empty()) std::memcpy(out.data() + sizeof h, found.data(), found.size() * sizeof found[0]);
    osk::PakWriter w;
    if (!w.open(argv[1]) || !w.add(osk_synth_key(OSK_ASSET_ATSOLID, 0, 0, 0), OSK_ASSET_ATSOLID, out.data(), out.size(), "atsolid") || !w.finish()) {
        std::fprintf(stderr, "osk-atsolid: cannot write %s\n", argv[1]);
        return 1;
    }
    std::printf("%zu models with a test in %zu textures; of %u models %u materials never fail it\n", models.size(), list.size(), h.entry_count, h.materials);
    return 0;
}

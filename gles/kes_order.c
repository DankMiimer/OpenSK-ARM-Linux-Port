/* The vertices of a mesh in the order in which its triangles use them, those of the coarsest level first.
 *
 * The converter makes a mesh's coarser levels out of the vertices the full one has: one here, one there. A chip that works on
 * vertices in groups of neighbours (Mali's do, four at a time) computes the whole group for the one that is used: a net that
 * uses one vertex in eight took 5.6 ms on a Mali-G31 instead of the 2.0 it takes with its vertices side by side (kes_micro.c).
 * So they are put side by side when a mesh is loaded, on the thread that reads it: level 2's, then what level 1 has besides,
 * then the rest. No triangle changes, nor the order they come in, and not a byte more is needed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <osk/mesh.h>
#include "asset/mesh_brim.h"
#include "gfx/gfx_meshlod.h"
#include "world/synth_mesh.h"

int kes_env(const char *name, int otherwise);

typedef struct { u16 *ix; u32 n; } List;

/* KES_ORDER=2 checks itself: what the triangles are made of is the same afterwards; and says how many vertices the chip has to compute
 * for the coarsest and for the full list, in groups of four. */
static u64 what(const List *l, const u8 *vb, u32 stride) {
    u64 x = 14695981039346656037ull;
    for (u32 i = 0; i < l->n; i++)
        for (u32 b = 0; b < stride; b++) x = (x ^ vb[(size_t)l->ix[i] * stride + b]) * 1099511628211ull;
    return x;
}
static u32 groups(const List *l) {
    u8 *seen = (u8 *)calloc(16384, 1);
    u32 n = 0;
    for (u32 i = 0; seen && i < l->n; i++) n += !seen[l->ix[i] >> 2], seen[l->ix[i] >> 2] = 1;
    free(seen);
    return n * 4u;
}

/* payload: a whole OSKM in cached memory. levels: the lists that are drawn instead of the payload's own levels, or NULL. */
void kes_mesh_order(void *payload, u32 size, OskMeshLevels *levels) {
    static int s_on = -1;
    u8 *pl = (u8 *)payload;
    const OskMeshHeader *h = (const OskMeshHeader *)payload;
    if (s_on < 0) s_on = kes_env("KES_ORDER", 1);
    if (!s_on || size < sizeof *h || h->magic != OSK_MESH_MAGIC || h->version != OSK_MESH_VERSION || !h->submesh_count ||
        (h->vertex_format != OSK_VF_STATIC && h->vertex_format != OSK_VF_STATIC_NM) || h->vertex_stride < 8u ||
        h->vertex_stride != osk_vertex_stride(h->vertex_format) || osk_synth_kind(h) ||
        (u64)h->submesh_offset + (u64)h->submesh_count * sizeof(OskSubmesh) > size ||
        (u64)h->vertex_offset + (u64)h->vertex_count * h->vertex_stride > size || (h->index_offset & 1u) || h->index_offset >= size)
        return;
    const OskSubmesh *sm = (const OskSubmesh *)(pl + h->submesh_offset);
    const OskMeshLodTable *lt = osk_meshlod_table(h, size);
    const OskMeshLodRange *own = lt ? osk_meshlod_ranges(lt) : NULL, *new = levels ? osk_mesh_levels_ranges(levels) : NULL;
    const u32 ns = h->submesh_count, nl = lt ? lt->level_count : 0u, nn = levels ? levels->levels : 0u, stride = h->vertex_stride;
    u16 *ib = (u16 *)(pl + h->index_offset), *nib = levels ? (u16 *)osk_mesh_levels_indices(levels) : NULL;
    const u32 most = (size - h->index_offset) / 2u; /* indices there can be */
    if (levels && levels->submeshes != ns) return;
    u32 widest = 0, end = 0;
    for (u32 i = 0; i < ns; i++) { /* each with vertices of its own, one behind the other */
        if (sm[i].vertex_first < end || (u64)sm[i].vertex_first + sm[i].vertex_count > h->vertex_count || sm[i].vertex_count > 65536u) return;
        end = sm[i].vertex_first + sm[i].vertex_count;
        if (sm[i].vertex_count > widest) widest = sm[i].vertex_count;
    }
    if (!widest) return;
    u8 *seen = (u8 *)calloc(most / 8u + 1u, 1);
    u32 *to = (u32 *)malloc(widest * (4u + stride));
    if (!seen || !to) { free(seen), free(to); return; }
    /* every list is looked at before anything is written: none beyond the end, none reading beyond its vertices, no two sharing an index */
    for (u32 k = 0; k < ns * (1u + nl + nn); k++) {
        const u32 s = k % ns, l = k / ns;
        const u32 first = !l ? sm[s].index_first : l <= nl ? own[(l - 1u) * ns + s].index_first : new[(l - 1u - nl) * ns + s].index_first;
        const u32 n = !l ? sm[s].index_count : l <= nl ? own[(l - 1u) * ns + s].index_count : new[(l - 1u - nl) * ns + s].index_count;
        const u32 room = l <= nl ? most : levels->index_count;
        const u16 *ix = (l <= nl ? ib : nib) + first;
        if ((u64)first + n > room) goto out;
        for (u32 i = 0; i < n; i++) {
            if (ix[i] >= sm[s].vertex_count) goto out;
            if (l > nl) continue;
            const u32 at = first + i;
            if (seen[at >> 3] >> (at & 7u) & 1u) goto out;
            seen[at >> 3] |= (u8)(1u << (at & 7u));
        }
    }
    for (u32 k = 1; k < ns * nn; k++) /* (the new lists follow one another) */
        if (new[k].index_count && new[k].index_first < new[k - 1u].index_first + new[k - 1u].index_count) goto out;
    u8 *kept = (u8 *)(to + widest);
    for (u32 s = 0; s < ns; s++) {
        const u32 nv = sm[s].vertex_count;
        u8 *vb = pl + h->vertex_offset + (size_t)sm[s].vertex_first * stride;
        List list[1 + 2 * OSK_MESH_MAX_LODS];
        u32 lists = 0, next = 0;
        for (u32 l = nn; l-- > 0;) list[lists++] = (List){nib + new[l * ns + s].index_first, new[l * ns + s].index_count};
        for (u32 l = nl; l-- > 0;) list[lists++] = (List){ib + own[l * ns + s].index_first, own[l * ns + s].index_count};
        list[lists++] = (List){ib + sm[s].index_first, sm[s].index_count};
        memset(to, 0xff, nv * 4u);
        for (u32 l = 0; l < lists; l++)
            for (u32 i = 0; i < list[l].n; i++)
                if (to[list[l].ix[i]] == ~0u) to[list[l].ix[i]] = next++;
        u32 same = 1;
        for (u32 v = 0; v < nv; v++) { /* (those no triangle uses: last) */
            if (to[v] == ~0u) to[v] = next++;
            same &= to[v] == v;
        }
        if (same) continue;
        static u32 s_meshes, s_wrong, s_tri[2], s_before[2], s_after[2];
        u64 was[1 + 2 * OSK_MESH_MAX_LODS];
        if (s_on == 2) {
            for (u32 l = 0; l < lists; l++) was[l] = what(&list[l], vb, stride);
            s_tri[0] += list[0].n / 3u, s_tri[1] += list[lists - 1u].n / 3u, s_before[0] += groups(&list[0]), s_before[1] += groups(&list[lists - 1u]);
        }
        memcpy(kept, vb, (size_t)nv * stride);
        for (u32 v = 0; v < nv; v++) memcpy(vb + (size_t)to[v] * stride, kept + (size_t)v * stride, stride);
        for (u32 l = 0; l < lists; l++)
            for (u32 i = 0; i < list[l].n; i++) list[l].ix[i] = (u16)to[list[l].ix[i]];
        if (s_on == 2) {
            for (u32 l = 0; l < lists; l++) s_wrong += was[l] != what(&list[l], vb, stride);
            s_after[0] += groups(&list[0]), s_after[1] += groups(&list[lists - 1u]);
            if (!(++s_meshes & 255u))
                printf("order: %u parts, %u wrong; coarsest: %u triangles, %u vertices before, %u now; full: %u, %u, %u\n", s_meshes, s_wrong, s_tri[0], s_before[0], s_after[0],
                       s_tri[1], s_before[1], s_after[1]);
        }
    }
out:
    free(seen), free(to);
}
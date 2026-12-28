/* The end of app/fx_art.c (kes_parts.h). */
#include "actor/body_clips.h"
#include "kes_parts.h"

u32 kes_art_parts(u64 model, KesArtPart out[KES_ART_PARTS]) {
    u32 n = 0;
    if (!model || osk_body_clips_node(model) != OSK_BODYFX_NODE_NONE) return 0;
    for (u32 k = 0; k < KES_ART_PARTS; k++) {
        const u64 part = osk_part_key(model, k);
        const u32 node = osk_body_clips_node(part);
        if (!node) break;
        if (osk_art_has(part)) out[n].part = part, out[n++].node = node;
    }
    return n;
}
u32 kes_art_pieces(u64 model) {
    static struct { u64 model; u32 n; } last; /* (asked every picture of the one spell in hand) */
    KesArtPart p[KES_ART_PARTS];
    if (last.model != model) last.n = kes_art_parts(model, p), last.model = model;
    return last.n;
}
void kes_art_follow(KesArt *a, u64 model, u32 node, f32 life, int (*at)(u32 ref, u32 node, f32 m[12]), u32 ref) {
    static const OskArtTime over = {0.f, 0.f, 1.f, 0.f};
    KesArtPart p[KES_ART_PARTS];
    const u32 parts = kes_art_parts(model, p), n = parts ? parts : 1u;
    f32 m[12];
    if (!parts) p[0].part = model, p[0].node = node;
    for (u32 i = 0; i < n; i++) {
        if (!at(ref, p[i].node, m) && (parts || !at(ref, 0, m))) continue; /* (a part without its bone would hang between the feet) */
        if (a->id[i]) osk_art_move(a->id[i], m);
        else if (osk_art_has(p[i].part)) a->id[i] = osk_art_start(p[i].part, m, life, life > 0.f ? &over : NULL);
    }
}
void kes_art_end(KesArt *a) {
    for (u32 i = 0; i < KES_ART_PARTS; i++) if (a->id[i]) osk_art_stop(a->id[i]);
    memset(a, 0, sizeof *a);
}

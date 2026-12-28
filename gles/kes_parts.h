/* An effect model that hangs on bones (what a spell shows on whoever it strikes, kes_hits.inc.h; a master spell's light): one piece, or
 * several with a bone each ("PATH.nif@0", "@1" ..: osk_part_key, tools/oskc/nif_parts.h). */
#ifndef KES_PARTS_H
#define KES_PARTS_H
#include <osk/types.h>

#define KES_ART_PARTS 16u
typedef struct KesArtPart { u64 part; u32 node; } KesArtPart; /* osk_anim_name_hash */
typedef struct KesArt { u32 id[KES_ART_PARTS]; } KesArt; /* what is there of one (OskArtId) */

/* fx_art.c */
u32 kes_art_parts(u64 model, KesArtPart out[KES_ART_PARTS]); /* 0 = it is one piece */
u32 kes_art_pieces(u64 model); /* only how many */
/* Starts it, or moves it along: `at` says where a bone is (0 = there is none), node: of a model in one piece. */
void kes_art_follow(KesArt *a, u64 model, u32 node, f32 life, int (*at)(u32 ref, u32 node, f32 m[12]), u32 ref);
void kes_art_end(KesArt *a);

#endif

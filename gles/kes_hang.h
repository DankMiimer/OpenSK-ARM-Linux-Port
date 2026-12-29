/* What hangs on hinges and swings when it is pushed (signs): the table tools/osk_hangs.cpp makes from the user's own
 * game and gles/kes_hang.inc.h swings things by. In doors.osk, OSK_ASSET_RECORDS, key osk_path_key(KES_HANG_PATH): KesHangHead,
 * KesHang[models] (by mesh key), KesHangPart[parts]. All places are where the model stands at rest, in its own space. */
#ifndef KES_HANG_H
#define KES_HANG_H

#include <osk/types.h>

#define KES_HANG_PATH "kes/hangs"
#define KES_HANG_MAGIC OSK_FOURCC('K', 'H', 'N', 'G')
#define KES_HANG_VERSION 1u
#define KES_HANG_PARTS 8
#define KES_HANG_MODELS 256

typedef struct KesHangHead { u32 magic, version, models, parts; } KesHangHead;
typedef struct KesHang {
    u32 mesh[2];         /* the model as it is placed */
    u32 still[2];        /* what of it stands still; 0 = nothing that shows */
    f32 still_sphere[4];
    u32 first, count;    /* its parts, each after the one it hangs on */
} KesHang;
typedef struct KesHangPart {
    u32 mesh[2];         /* 0 = nothing that shows */
    f32 sphere[4];
    s32 parent;          /* the part it hangs on (from the model's first), -1 = on what stands still */
    f32 pivot[3], axis[3], lo, hi; /* its hinge, and how far it goes (radians) */
    f32 mass, com[3], inertia[9];  /* kg, and kg * unit^2 about the centre along the model's axes */
    f32 lin_damp, ang_damp;
    f32 box_mid[3], box_axis[3][3], box_half[3]; /* its shape */
    u32 material, layer;           /* Havok's */
} KesHangPart;
OSK_STATIC_ASSERT(sizeof(KesHangHead) == 16 && sizeof(KesHang) == 40 && sizeof(KesHangPart) == 188, "the table of what hangs");

#ifndef __cplusplus /* gles/kes_hang.inc.h */
#define KES_HANG_SEQ "kes_hang"
void kes_hang_open(void);
const void *kes_hang_clip(u64 mesh, u32 *size);
int kes_hang_sample(u32 ref, u32 part, f32 m[12]);
int kes_hang_shoves(f32 pos[3], f32 vel[3]);
int kes_hang_ray(const f32 from[3], const f32 dir[3], f32 len, u32 *owner, f32 *dist, f32 at[3], f32 normal[3]);
int kes_hang_knock(const f32 eye[3], const f32 dir[3], f32 reach, f32 speed);
u32 kes_hang_material(u32 owner);
u32 kes_hang_holds(const f32 pos[3], const f32 dir[3], u32 owner, u32 *part, f32 at[3], f32 way[3]);
void kes_hang_carries(u32 ref, u32 part, const f32 at[3], const f32 way[3], f32 pos[3], f32 dir[3]);
#endif

#endif

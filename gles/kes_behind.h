/* kes_behind.c: what stands wholly behind something else is not drawn */
#ifndef KES_BEHIND_H
#define KES_BEHIND_H
#include <osk/types.h>

typedef struct KesSeen { /* the view a picture was drawn in */
    float vp[16], cam[3], near_, far_;
    u32 n;
    int on, w, h; /* w, h: of the small picture */
} KesSeen;
void kes_behind_view(const float vp[16], const float cam[3], float near_, float far_, int on);
int kes_behind_on(void);
int kes_behind_box(const float *world, const float lo[3], const float hi[3], float spare);

void kes_behind_say(void);
void kes_behind_take(const u16 *px, const KesSeen *v);
float kes_behind_unit(float near_, float far_);

/* gxm_gles.c */
int kes_behind_ready(void); /* the chip can be asked */
int kes_behind_check(void); /* KES_BEHIND=2 or 3 */
extern __thread int kes_behind_why; /* what the last box came to (KES_BEHIND=3) */
void kes_behind_tag(const KesSeen *v);
void kes_behind_mark(int on);
void kes_behind_left(u32 tris);
#endif
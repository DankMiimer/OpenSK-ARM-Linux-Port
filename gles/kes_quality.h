/* What the player chose in Journal > System > Settings > Performance: how good the picture is, and how many there are in a second at most. Kept in data/graphics.txt (kes_quality.c). A line in settings.sh (KES_AA, KES_SIZE, KES_LEAST,
 * KES_SHADOW) goes before what belongs to the level; KES_FPS is what counts until something is chosen in the menu. */
#ifndef KES_QUALITY_H
#define KES_QUALITY_H
#ifdef __cplusplus
extern "C" {
#endif
#define KES_LEVELS 20 /* 0 .. 20 */
#define KES_LEVEL 10  /* as the port is without a choice */
#define KES_CAP_AUTO 0  /* 40; 60 where there is time with nothing left out, 30 where the handheld cannot come near 40 (kes_smooth.c) */
#define KES_CAP_NONE -1 /* a picture goes up as soon as it is done */
int kes_level(void);
void kes_level_set(int level);
int kes_cap(void); /* KES_CAP_*, 30, 40 or 60: that is kept to, whatever has to be left out for it (kes_steady.c) */
void kes_cap_set(int cap);
int kes_cap_row(void); /* in the menu: Automatic, 30, 40, 60, Unlimited */
void kes_cap_row_set(int row);

struct OskQuality;
int kes_quality_key(int mode);          /* another number after each change; mode: the engine's own setting, for who has chosen nothing here */
void kes_quality(struct OskQuality *q); /* the engine's part of the level, over the preset "m3" */
int kes_quality_edges(void);            /* smooth edges: 0 never, 1 where there is time, 2 always */
void kes_quality_sizes(int *most, int *least); /* of the world, percent */
int kes_quality_shadow(void);           /* the shadow map's width; from the next start */
unsigned kes_quality_pool(void);        /* megabytes of the engine's second pool of graphics memory */
int kes_lean(void);                     /* 1: there is little memory, 2: there is very little: nothing of the graphics is kept twice */
float kes_quality_low(void);            /* 0 from the middle up .. 1 at the lowest level */

/* gxm_gles.c */
void kes_fps_again(void); /* another cap */
int kes_free(void); /* there is none */
#ifdef __cplusplus
}
#endif
#endif

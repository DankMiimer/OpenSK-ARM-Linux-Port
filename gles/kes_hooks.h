/* Included before everything else in the renderer's sources (CMake, -include), like upstream's gxc_hooks.h: tells the layer
 * which pieces of GPU memory are given back, when the CPU copies into memory that may hold a texture, and which textures hold
 * DXT blocks although the paks were rewritten as ETC2 (the interface's own pictures). */
#ifndef KES_HOOKS_H
#define KES_HOOKS_H
#include <string.h>
/* The Vita's chip shades only what is seen in the end, in whatever order it comes, so the engine sorts solid things by material.
 * These chips shade what is nearest so far: the same order within bands of distance, the nearest band first (screen.py). */
int kes_bands(void);
unsigned kes_band(float distance);
int kes_late(void); /* gxm_gles.c */
float kes_cull_lod(void); /* how much simpler things in the distance are, 1 to 5 */
float kes_shine_px(void); /* what is smaller mirrors nothing */
unsigned kes_shadow_res(void); /* the shadow map's width: KES_SHADOW, or by how much memory there is */
int kes_lean(void); /* there is little memory: textures and pictures are kept apart from what draws read (kes_quality.c) */
#define KES_TEX 16 /* with the pool asked for: for one of these */
void kes_no_room(unsigned bytes); /* for a picture of the interface: says so in the log */
int kes_soft(void); /* can a program read the depth drawn so far? (gxm_gles.c) */
float kes_cull_px(void); /* what is smaller than this and far away is left out (gfx_governor.h) */
float kes_give(void); /* 0 .. 1: how much is given up for a steady 60 (kes_steady.c) */
float kes_caster_least(void); /* so many times the engine's least size a thing that casts a shadow has (kes_steady.c) */
unsigned kes_light_max(unsigned own); /* so many things a picture are lit by lamps in every pixel, 0: all (kes_quality.c) */
float kes_light_px(void); /* and how large they have to be for it */
float kes_relief_px(void); /* and where there is no sun, for showing what is carved on them at all */
float kes_far_land(float px); /* how far off the distant land's shape may be (kes_steady.c) */
float kes_coarse(void); /* so many times the engine's error a mesh may have */
struct OskGov;
extern unsigned *kes_kinds; /* kes_steady.c: counted there if it is not NULL */
int kes_steady_gov(struct OskGov *g);
void kes_world_done(void); /* the world is drawn, and somebody will read it (gxm_gles.c) */
void kes_world_texts(void); /* the world is drawn, now come the texts and menus */
void kes_bloom(const float grade[3][4], const float over[4], float black, float range); /* this picture's world can glow (gxm_gles.c) */
int kes_read_image(const void *surf, unsigned w, unsigned h, void *dst); /* read back a small render target (save thumbnail) */
int kes_backdrop(const void *picture, const void *full, const void *soft, float z_near, float z_far); /* what is behind a menu; 1: made, 2: one more picture, 0: not here */
int kes_is_etc2(void); /* textures in .osk paks are ETC2 rather than BC/DXT */
void kes_still(const void *p, unsigned size); /* a mesh's indices, which stay as they are (gxm_gles.c) */
int kes_fps(void); /* pictures a second: 60, 40 or 30 (KES_FPS) */
int kes_fps_mode(void); /* what the game's Graphics Mode asks for, 0: nothing */
void kes_mode(int vblanks);
#define gfx_range_alloc kes_hook_range_alloc
#define gfx_range_free kes_hook_range_free
#define gfx_range_trim kes_hook_range_trim
#ifdef KES_WATCH_COPIES
#include "gfx/vita/gfx_internal.h"
void *kes_memcpy(void *d, const void *s, size_t n);
void kes_real_bc(const void *p);
#undef memcpy
#define memcpy kes_memcpy
#define gfx_texture_create_raw(p, f, ...) (kes_real_bc((f) == SCE_GXM_TEXTURE_FORMAT_UBC3_ABGR || (f) == SCE_GXM_TEXTURE_FORMAT_UBC4_R111 ? (p) : NULL), gfx_texture_create_raw(p, f, __VA_ARGS__))
#endif
#endif
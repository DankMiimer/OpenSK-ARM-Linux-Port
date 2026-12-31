/* A picture of another shape than the Vita's 16 : 9 (screen.py puts these into the engine). The interface is drawn on a sheet of
 * 960 x 544: it keeps its proportions, across the whole width, and the height that is left over goes between its parts. */
#ifndef KES_SCREEN_H
#define KES_SCREEN_H
#include <stddef.h>
#include "kes_pad.h"
#include "kes_quality.h"

int kes_size_take(unsigned w, unsigned h); /* res= of quality.txt: 1 if it is a size of our own, which it is from then on */
int kes_size_is(unsigned w, unsigned h);
int kes_only_size(const char *quality);
int kes_fps(void); /* pictures a second: 60, 40 or 30 (KES_FPS; gxm_gles.c) */
int kes_fps_own(void); /* ... without the game's own setting for it */
float kes_aspect(void);
float kes_ui_height(void); /* of the whole screen, in the sheet's units: 544, 640 on a 3 : 2 screen, 720 on a 4 : 3 one */
/* The menus' size: they are the original's, which move their parts to the edges of the stage's "visible" rectangle, as they do on a
 * 4 : 3 television. They are told of a smaller one and drawn larger by as much. KES_UI=133: a third larger than on a Vita. */
float kes_ui_size(void);
void kes_ui_movie(const char *file); /* the menu that is opened or drawn from now on, NULL: none */
float kes_ui_dense(void); /* the screen's pixels to one of the sheet's in it, 1 where it is as large as on a Vita */
void kes_forget(const void *p, size_t n); /* what the graphics chip has now: its memory can go, it reads as zeros from now on */
void kes_ui_snap(float *x, float *y); /* a place on the sheet in it: to where a pixel begins */
void kes_ui_rect(float w, float h, double rect[4]); /* what it sees of its stage: x, y, width, height */
struct SwfPlayer;
void kes_ui_fit(struct SwfPlayer *p, const char *file); /* the few parts that do not find their edge themselves */
void kes_ui_step(struct SwfPlayer *p, const char *file); /* and those that move while it is open */
float kes_ui_wide(void); /* a menu's stage: how much of its 1280 is seen, and how much of its 720 is cut off above and below */
float kes_ui_cut(void);
unsigned kes_local_size(int tall); /* of the local map's picture: more than the screen's */
void kes_local_open(void);
void kes_local_look(const float at[2], float width); /* the middle of the screen, and the width of the whole stage */
void kes_local_rect(float at[2], float *width); /* what the picture shows; as tall as the screen has it */
int kes_local_fresh(void); /* it is to be drawn */
void kes_map_cross(int shown, int chosen); /* the mark in the middle of the map; chosen: something is there */
void kes_map_draw(const char *file);
/* the character creator (kes_creator.c) */
struct OskHudList;
int kes_creator(void); /* it is laid out for a small screen */
void kes_creator_tabs(struct OskHudList *o, unsigned hints);
int kes_creator_row(float y, float h);
void kes_creator_list(struct OskHudList *o, unsigned from);
void kes_creator_about(struct OskHudList *o, unsigned from);
void kes_creator_foot(struct OskHudList *o, unsigned from, int part);
void kes_creator_box(struct OskHudList *o, unsigned from, unsigned rects);
void kes_ui_as_is(int on); /* what is drawn from now on has its place on the screen already */
float kes_ui_over(void); /* the screen's height over that of what the map sees */
void kes_ui_item(float pos[3], float *size, int magic); /* where its item is shown */
#define KES_TALK_X (kes_ui_wide() < 900.f ? 117.f : 0.f) /* how far a conversation goes to the left and up, to show its choices */
#define KES_TALK_Y (kes_ui_wide() < 900.f ? 60.f : 0.f)
int kes_over_menu(void); /* whether a menu is open under the messages */
void kes_notice(float right); /* one of them reaches so far over it */
float kes_ui_book(void); /* how much larger the open book is */
void kes_hud_begin(void); /* clears per-frame HUD band boxes */
void kes_prompt(const float *first, size_t stride, unsigned n); /* what stands under the crosshair (x, y, w, h each): stays together there */
void kes_subtitle(const float *first, size_t stride, unsigned n); /* subtitle lines stay together at the bottom */
void kes_top(const float *first, size_t stride, unsigned n); /* top-corner messages stay together at the top */
void kes_place(float *xy, size_t stride, int fixed); /* moves a quad's four corners (x, y, u, v); fixed: it is the local map */
/* water (kes_water.inc.h) */
#define KES_RING 255 /* OskGfxDecal.quarter: no mark but a ring that spreads on water (kes_rings.inc.h) */
struct OskCollisionWorld;
unsigned short kes_strike_ground(const struct OskCollisionWorld *w, const float pos[3]); /* osk_strike_ground, or water where he wades */

#endif
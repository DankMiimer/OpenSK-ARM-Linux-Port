/* SceGxm on OpenGL ES 3.1, for OpenSK-Vita's own renderer (engine/gfx/vita, unchanged) on ARM64 Linux handhelds. See README.md. */
#ifndef KES_H
#define KES_H

#include <osk/types.h>
#include <stddef.h>

typedef struct KesProgram {
    const char *name;
    const char *vary; /* "TEXCOORD0:2 COLOR0:4": varyings and how many numbers each has */
    const char *text; /* GLSL ES without #version */
} KesProgram;
extern const KesProgram kes_programs[]; /* ends with a NULL name; the order is gxc_program_table's */

/* kes_gl.c: the context and the screen */
int kes_gl_open(void);          /* KES_SCREEN=1: a window, else off-screen */
void *kes_gl_proc(const char *name);
void *kes_gl_display(void);     /* EGL's */
void kes_gl_close(void);
void kes_gl_size(int *w, int *h);
int kes_gl_hz(void); /* refreshes a second, 0: unknown */
void kes_gl_swap(void);
/* kes_trace.c: times of a picture (kes_time_us), then numbers */
enum { TR_ASKED, TR_SENT, TR_BEGUN, TR_PUT, TR_CHIP, TR_DONE, TR_SWAP, TR_SHOWN, TR_UP, TR_WORK, TR_OWN, TR_LOOK, TR_DRAWS, TR_EVERY, TR_WORLD, TR_END, TR_N };
void kes_trace(int what, u32 picture, u64 value);
void kes_trace_close(void);
float kes_clock_share(void); /* the chip's clock, of the highest there can be now */
void kes_sdl_lock(void);
void kes_sdl_unlock(void);
int kes_gl_on_screen(void);
const char *kes_detail(void);
const char *kes_room(void);

/* gxm_gles.c */
void kes_reset(void);
void kes_dirty(const void *p, u32 size); /* the CPU wrote here: textures in it are uploaded again */
void kes_still(const void *p, u32 size); /* a mesh was loaded here and stays as it is until its memory is given back */
void *kes_memcpy(void *d, const void *s, size_t n);
int kes_touch(void *p, size_t n); /* memory that is watched for writes: about to be written by the system; 0: it is not watched */
void kes_note_alloc(void *p, u32 size);
void kes_note_free(void *p, u32 size);
int kes_shot_next(const char *path);     /* the next picture handed in goes to this file, as the player sees it: BMP or PPM */
u64 kes_time_us(void);
void kes_thread_rank(int rank); /* kes_kernel.c */
void kes_show(const u8 *px, int w, int h);

/* kes_prof.c: where the time goes */
void kes_prof_open(void);
void kes_uses_say(void); /* gxm_gles.c */
void kes_micro(void); /* kes_micro.c */
void kes_prof_close(void);
void kes_times(float out[5]);
u64 kes_own_time(void); /* this thread's, microseconds */
void kes_picture_times(u32 out[3]); /* gxm_gles.c: of what was done since it was last asked: the drawing thread's own time, how long it was busy, the graphics chip */
void kes_look_now(float out[3]); /* the world's size in percent, smooth edges, the pace */

/* kes_install.c: pictures drawn by the processor, RGBA, and the installation's screen */
int kes_picture_width(void);
int kes_text(u8 *px, int w, int h, int x, int y, int size, int bright, const char *s, int n);
int kes_words(u8 *px, int w, int h, int y, int size, int bright, int wide, const char *s);
void kes_bar(u8 *px, int w, int y, float percent);
int kes_install(void);

int kes_env(const char *name, int def);

typedef struct KesStats {
    u32 frames, scenes, draws, instances, tris, programs, uniform_binds, texture_binds, stream_binds, state_changes;
    u32 uploads, upload_kb, compiled, loaded, ahead, skipped;
    u32 draw_us, upload_us, compile_us, wait_us, swap_us;
    u32 up_read_us, up_make_us, up_order_us; /* of upload_us: reading the game's memory, room for it, putting it in rows; the rest is handing it over */
    u32 turned; /* smooth edges on or off, or another size (kes_smooth.c) */
    u32 gpu_us; /* the graphics chip at work, from fence to fence */
} KesStats;
typedef struct KesLook { int smooth, size, less, hold, fps; } KesLook; /* smooth edges, the world's size in percent, leave more out, leave nothing less out, another pace (0: this one) */
int kes_size(u32 i); /* the sizes it may choose from now, then 0 */
int kes_over(void); /* gxm_gles.c: how large the screen is in percent of the engine's picture, 100 to 200 */
int kes_cull_all(void); /* kes_hooks.c */
void kes_gl_wait(int on); /* for the screen, when a picture goes up */
KesLook kes_smooth(u32 gpu, u64 now, int late, int edges, int sizes, int draw, u32 idle); /* kes_smooth.c: what there is time for; edges, sizes: what it may decide */
/* kes_steady.c: the limit 60 */
int kes_steady(void);
void kes_light_room(int more); /* kes_quality.c: the chip has time for more things lit by the pixel (1), for the usual (0) or for fewer (-1) */
int kes_light_any(void); /* there is something to give back */
int kes_steady_room(void); /* at 60 and with the largest picture there has been time to spare for a while */
KesLook kes_steady_look(const float busy[3], float clock, int late, int edges, int gap, u64 now);
int kes_steady_draws(void);           /* so many fit into a picture, 0: no matter */
int kes_chip_spare(int n, int *worst, int *now, int *missed); /* gxm_gles.c: how much earlier the chip is done than it has to be. 0: not known */
void kes_chip_forget(void);
void kes_steady_kept(unsigned draws, unsigned fixed, float px); /* so many were drawn, so many of them cannot be left out, and how large on the screen what was left out is at most */
void kes_coarse_by(int size);
float kes_give(void);
float kes_coarse(void);
int kes_fps(void);
int kes_fps_mode(void);
void kes_picture_sums(u32 out[3]); /* gxm_gles.c: what kes_picture_times tells, since the start */
extern KesStats kes_st; /* since the last kes_stats_take */
KesStats kes_stats_take(void);
u32 kes_texture_mb(void);

#endif

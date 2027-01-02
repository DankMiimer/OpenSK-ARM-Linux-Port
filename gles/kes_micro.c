/* KES_MICRO=1: what a draw costs the processor with this driver, by what changed since the draw before it, and nothing else (bench/).
 * The graphics chip gets next to nothing to do: triangles without an area. Microseconds of a draw: "own" is the thread that draws,
 * "all" the whole process, with what the driver does in threads of its own. The program ends after it. */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kes.h"
#include "kes_api.h"

#define DRAWS 500
#define SPREAD 4096 /* bytes between one draw's block and the next one's */
enum { UB0 = 1, UB1 = 2, UB2 = 4, VB = 8, IB = 16, TEX = 32, PROG = 64, VAO = 128, UNI = 256, SAMP = 512, STATE = 1024, BASE = 2048, PLAIN = 4096, INST = 8192, WRITE = 16384, RASTER = 32768, ROWS = 65536, FRAME = 131072 };

typedef void (*DrawBase)(GLenum, GLuint, GLuint, GLsizei, GLenum, const void *, GLint);
typedef void (*Storage)(GLenum, GLsizeiptr, const void *, GLbitfield);

static double cpu(clockid_t c) { struct timespec t; clock_gettime(c, &t); return (double)t.tv_sec * 1e6 + (double)t.tv_nsec * 1e-3; }
static int by_size(const void *a, const void *b) { return *(const double *)a < *(const double *)b ? -1 : 1; }

static GLuint shader(GLenum kind, const char *text) {
    const GLuint s = glCreateShader(kind);
    GLint ok = 0;
    glShaderSource(s, 1, &text, NULL), glCompileShader(s), glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char e[600]; glGetShaderInfoLog(s, sizeof e, NULL, e), printf("micro: %s\n", e); }
    return s;
}
static GLuint program(int which, int rows) { /* rows: blocks 0 and 2 are plain uniforms */
    static const char v[] = "layout(location=0) in vec3 p; layout(location=1) in vec4 n; layout(location=2) in vec2 t; layout(location=3) in vec4 c;\n"
        "layout(std140,binding=1) uniform B { vec4 b[8]; };\n"
        "out vec2 uv; out vec4 col; void main() { vec4 w = vec4(p, 1.0); vec3 q = vec3(dot(w, k[0]), dot(w, k[1]), dot(w, k[2]));\n"
        "gl_Position = a[0] * q.x + a[1] * q.y + a[2] * q.z + a[3]; uv = t * b[0].xy + k[3].xy; col = c * n.x + a[10] + k[4]; }";
    char f[700];
    snprintf(f, sizeof f, "#version 310 es\nprecision mediump float; layout(binding=0) uniform sampler2D s0; layout(binding=1) uniform sampler2D s1; uniform highp vec4 kF0, kF1;\n"
        "in vec2 uv; in vec4 col; out vec4 o; void main() { vec4 x = texture(s0, uv); o = vec4(x.rgb * col.rgb * texture(s1, uv * %d.0).rgb + kF0.rgb * kF1.a, x.a); }", which + 2);
    char all[1600];
    snprintf(all, sizeof all, "#version 310 es\n%s%s", rows ? "uniform vec4 a[64], k[16];\n" : "layout(std140,binding=0) uniform A { vec4 a[64]; }; layout(std140,binding=2) uniform C { vec4 k[16]; };\n", v);
    const GLuint a = shader(GL_VERTEX_SHADER, all), b = shader(GL_FRAGMENT_SHADER, f), p = glCreateProgram();
    glAttachShader(p, a), glAttachShader(p, b), glLinkProgram(p);
    return p;
}

/* What a pass costs the graphics chip: a picture of 256 x 256 that is drawn into a larger one, as the shadows are, and other ways to it. */
typedef void (*CopyImage)(GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei);
typedef void (*CopyTex)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei);
static GLuint picture(GLenum kind, int w, int h, GLuint *fbo, int depth) {
    GLuint t, d;
    glGenTextures(1, &t), glBindTexture(GL_TEXTURE_2D, t), glTexStorage2D(GL_TEXTURE_2D, 1, kind, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, fbo), glBindFramebuffer(GL_FRAMEBUFFER, *fbo), glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
    if (depth) glGenRenderbuffers(1, &d), glBindRenderbuffer(GL_RENDERBUFFER, d), glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h), glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, d);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) printf("micro: a picture cannot be drawn into\n");
    glClearColor(0, 0, 0, 0), glClear(GL_COLOR_BUFFER_BIT);
    return t;
}
static void passes(void) {
    static const char v[] = "#version 310 es\nout highp vec2 t; void main(){vec2 p=vec2(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0); gl_Position=vec4(p,0,1); t=p*0.5+0.5;}";
    static const char f[] = "#version 310 es\nprecision mediump float; layout(binding=0) uniform sampler2D s; in highp vec2 t; out vec4 c; void main(){c=texture(s,t);}";
    const GLuint a = shader(GL_VERTEX_SHADER, v), b = shader(GL_FRAGMENT_SHADER, f), p = glCreateProgram();
    const CopyImage copy_image = (CopyImage)(kes_gl_proc("glCopyImageSubData") ? kes_gl_proc("glCopyImageSubData") : kes_gl_proc("glCopyImageSubDataEXT"));
    const CopyTex copy_tex = (CopyTex)kes_gl_proc("glCopyTexSubImage2D");
    GLuint vao, from, small, large[3], deep[3], fsmall, flarge[3], fdeep[3], ffrom, screen, fscreen;
    glAttachShader(p, a), glAttachShader(p, b), glLinkProgram(p), glGenVertexArrays(1, &vao);
    from = picture(GL_RG16F, 256, 256, &ffrom, 0), small = picture(GL_RG16F, 256, 256, &fsmall, 0), screen = picture(GL_RGBA8, 640, 480, &fscreen, 0);
    for (int i = 0; i < 3; i++) large[i] = picture(GL_RG16F, 512 << i, 512 << i, &flarge[i], 0), deep[i] = picture(GL_RG16F, 512 << i, 512 << i, &fdeep[i], 1);
    glBindVertexArray(vao), glUseProgram(p), glActiveTexture(GL_TEXTURE0), glBindSampler(0, 0);
    glDisable(GL_BLEND), glDisable(GL_CULL_FACE), glDisable(GL_DEPTH_TEST);
    static const char *const k_name[] = {"a picture of its own, 256 x 256", "a piece of one of 512", "a piece of one of 1024", "a piece of one of 2048", "a piece of one of 512, with depth", "a piece of one of 1024, with depth",
        "a piece of one of 2048, with depth", "its own, then copied into one of 1024 (image)", "its own, then copied into one of 2048 (image)", "its own, then copied into one of 1024 (framebuffer)", "its own, then copied into one of 2048 (framebuffer)",
        "640 x 480, all of it", "640 x 480, a piece of 256 x 256 cleared first"};
    printf("micro: a pass that fills 256 x 256 pixels; milliseconds from beginning to end\n");
    for (int k = 0; k < 13; k++) {
        if ((k == 7 || k == 8) && !copy_image) continue;
        double ms[9];
        for (int turn = 0; turn < 9; turn++) {
            glFinish();
            const u64 t0 = kes_time_us();
            for (int i = 0; i < 16; i++) {
                const GLenum all = GL_COLOR_ATTACHMENT0, ds[2] = {GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT};
                const int piece = k >= 1 && k <= 6, own = k == 0 || (k >= 7 && k <= 10), x = piece || k == 12 ? (i & 1) * 128 : 0;
                glBindFramebuffer(GL_FRAMEBUFFER, own ? fsmall : k < 4 ? flarge[k - 1] : k < 7 ? fdeep[k - 4] : fscreen);
                if (own || k == 11) glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &all);
                if (k >= 4 && k < 7) glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, ds);
                if (piece || k == 12) glEnable(GL_SCISSOR_TEST), glScissor(x, 0, 256, 256); else glDisable(GL_SCISSOR_TEST);
                glViewport(x, 0, k == 11 ? 640 : 256, k == 11 ? 480 : 256);
                if (k == 12) glClear(GL_COLOR_BUFFER_BIT);
                glBindTexture(GL_TEXTURE_2D, from);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                if (k >= 4 && k < 7) glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, ds);
                if (k == 7 || k == 8) copy_image(small, GL_TEXTURE_2D, 0, 0, 0, 0, large[k - 6], GL_TEXTURE_2D, 0, (i & 1) * 256, 0, 0, 256, 256, 1);
                if (k == 9 || k == 10) glBindTexture(GL_TEXTURE_2D, large[k - 8]), copy_tex(GL_TEXTURE_2D, 0, (i & 1) * 256, 0, 0, 0, 256, 256);
                glFlush();
            }
            glFinish();
            ms[turn] = (double)(kes_time_us() - t0) / 16000.0;
        }
        qsort(ms, 9, sizeof *ms, by_size);
        printf("micro: %-58s %6.2f\n", k_name[k], ms[4]);
    }
    (void)screen, (void)deep;
    const GLenum e = glGetError();
    if (e) printf("micro: GL error %x\n", e);
}

/* What vertices cost the chip: a net of 4096 of them, 7938 triangles, eight times; by how they lie in memory and in which order they come. */
static void nets(void) {
    static const char v[] = "#version 310 es\nlayout(location=0) in vec4 p; layout(location=1) uniform vec4 k[8];\n"
        "out highp vec2 a; out mediump vec4 b, c, d, e; void main(){ vec4 w=vec4(p.xyz,1); vec3 n=normalize(p.zxy+0.1); vec4 q=vec4(dot(w,k[0]),dot(w,k[1]),dot(w,k[2]),1);\n"
        "float l=length(q.xyz), f=min(pow(clamp(l*k[3].x-k[3].y,0.0,1.0),k[3].z),k[3].w); a=p.xy*k[4].xy+k[4].zw; b=vec4(dot(n,k[5].xyz),dot(n,k[6].xyz),dot(n,k[7].xyz),f);\n"
        "c=mix(k[5],k[6],f); d=vec4(cross(n,k[5].xyz),l); e=vec4(reflect(n,k[6].xyz),n.x); gl_Position=vec4(q.xy*0.4,0.0,1.0); }";
    static const char f[] = "#version 310 es\nprecision mediump float; in highp vec2 a; in vec4 b, c, d, e; out vec4 o; void main(){ o=b+c*d+e+vec4(a,a); }";
    const GLuint x = shader(GL_VERTEX_SHADER, v), y = shader(GL_FRAGMENT_SHADER, f), p = glCreateProgram();
    GLuint fbo, buf[6], ib[3], vao;
    const Storage storage = (Storage)kes_gl_proc("glBufferStorageEXT");
    enum { N = 64, TRIS = (N - 1) * (N - 1) * 2 };
    static u16 ix[3][TRIS * 3], sparse[TRIS * 3];
    static float vert[N * N * 8][4];
    glAttachShader(p, x), glAttachShader(p, y), glLinkProgram(p), glUseProgram(p);
    static const float k[8][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {.5f, .1f, 1.3f, .9f}, {1, 1, 0, 0}, {.3f, .4f, .5f, 1}, {.6f, .1f, .2f, 1}, {.1f, .9f, .3f, 1}};
    for (int i = 0; i < 8; i++) glUniform4fv(1 + i, 1, k[i]);
    picture(GL_RGBA8, 640, 480, &fbo, 0);
    u32 n = 0;
    for (u32 j = 0; j < N - 1; j++) for (u32 i = 0; i < N - 1; i++) {
        const u16 a = (u16)(j * N + i), six[6] = {a, (u16)(a + 1), (u16)(a + N), (u16)(a + 1), (u16)(a + N + 1), (u16)(a + N)};
        memcpy(ix[0] + n, six, sizeof six), n += 6;
    }
    memcpy(ix[1], ix[0], sizeof ix[0]);
    u32 dice = 1;
    for (u32 i = TRIS - 1; i > 0; i--) { /* the triangles shuffled */
        dice = dice * 1664525u + 1013904223u;
        const u32 j = (dice >> 8) % (i + 1);
        u16 t[3];
        memcpy(t, ix[1] + i * 3, 6), memcpy(ix[1] + i * 3, ix[1] + j * 3, 6), memcpy(ix[1] + j * 3, t, 6);
    }
    n = 0;
    for (u32 b = 0; b < N - 1; b += 7) for (u32 j = 0; j < N - 1; j++) for (u32 i = b; i < b + 7 && i < N - 1; i++) { /* in strips seven wide: what was just computed is used again */
        const u16 a = (u16)(j * N + i), six[6] = {a, (u16)(a + 1), (u16)(a + N), (u16)(a + 1), (u16)(a + N + 1), (u16)(a + N)};
        memcpy(ix[2] + n, six, sizeof six), n += 6;
    }
    glGenVertexArrays(1, &vao), glBindVertexArray(vao), glGenBuffers(6, buf), glGenBuffers(3, ib);
    for (int s = 0; s < 2; s++) { /* close together; and one of eight in memory used */
        memset(vert, 0, sizeof vert);
        for (u32 i = 0; i < N * N; i++) { float *q = vert[i * (s ? 8u : 1u)]; q[0] = (float)(i % N) / 32.f - 1.f, q[1] = (float)(i / N) / 32.f - 1.f, q[2] = .2f; }
        glBindBuffer(GL_COPY_WRITE_BUFFER, buf[s]), glBufferData(GL_COPY_WRITE_BUFFER, sizeof vert, vert, GL_STATIC_DRAW);
    }
    static u16 apart[TRIS * 3];
    memset(vert, 0, sizeof vert);
    for (u32 i = 0; i < N * N; i++) { float *q = vert[i + (i / 4u % 2u) * N * N * 7u]; q[0] = (float)(i % N) / 32.f - 1.f, q[1] = (float)(i / N) / 32.f - 1.f, q[2] = .2f; } /* every other group of four at the other end */
    glBindBuffer(GL_COPY_WRITE_BUFFER, buf[3]), glBufferData(GL_COPY_WRITE_BUFFER, sizeof vert, vert, GL_STATIC_DRAW);
    for (u32 i = 0; i < TRIS * 3; i++) apart[i] = (u16)(ix[2][i] + (ix[2][i] / 4u % 2u) * N * N * 7u);
    for (u32 i = 0; i < TRIS * 3; i++) sparse[i] = (u16)(ix[2][i] * 8u);
    for (int s = 4; s < 6 && storage; s++) { /* the game's memory: vertices and indices in one piece that stays mapped. 5: the processor does not read from it */
        const GLbitfield f = (s == 4 ? GL_MAP_READ_BIT : 0) | GL_MAP_WRITE_BIT | 0x0040 | 0x0080;
        glBindBuffer(GL_COPY_WRITE_BUFFER, buf[s]), storage(GL_COPY_WRITE_BUFFER, 4u << 20, NULL, f);
        u8 *m = (u8 *)glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, 4u << 20, f);
        if (!m) continue;
        for (u32 i = 0; i < N * N; i++) { float q[4] = {(float)(i % N) / 32.f - 1.f, (float)(i / N) / 32.f - 1.f, .2f, 0.f}; memcpy(m + i * 16u, q, 16); }
        memcpy(m + (2u << 20), ix[2], sizeof ix[2]);
    }
    struct { const char *name; int order, memory, told; } k_test[] = {{"row by row", 0, 0, 1}, {"in strips, each vertex used again soon", 2, 0, 1}, {"shuffled", 1, 0, 1},
        {"in strips, one in eight of the vertices in memory used", 3, 1, 1}, {"the same, the range not told", 3, 1, 0},
        {"in strips, every other four at the far end of eight times the memory", 4, 3, 1}, {"in strips, in memory mapped for good", 5, 4, 1}, {"the same, not to be read by the processor", 5, 5, 1}};
    printf("micro: 8 nets of 4096 vertices and 7938 triangles; milliseconds from beginning to end\n");
    glEnableVertexAttribArray(0);
    for (u32 t = 0; t < sizeof k_test / sizeof *k_test; t++) {
        double ms[2][9];
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib[0]), glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof ix[0], k_test[t].order == 3 ? sparse : k_test[t].order == 4 ? apart : ix[k_test[t].order == 5 ? 2 : k_test[t].order], GL_STATIC_DRAW);
        const void *at = NULL;
        if (k_test[t].order == 5) { if (!storage) continue; glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buf[k_test[t].memory]), at = (const void *)(uintptr_t)(2u << 20); }
        glBindVertexBuffer(0, buf[k_test[t].memory], 0, 16), glVertexAttribFormat(0, 4, GL_FLOAT, GL_FALSE, 0), glVertexAttribBinding(0, 0);
        for (int cut = 0; cut < 2; cut++) for (int turn = 0; turn < 9; turn++) { /* cut: nothing of them is in the picture */
            glFinish();
            const u64 t0 = kes_time_us();
            for (int i = 0; i < 4; i++) {
                glBindFramebuffer(GL_FRAMEBUFFER, fbo), glViewport(0, 0, 640, 480), glDisable(GL_SCISSOR_TEST), glClear(GL_COLOR_BUFFER_BIT);
                if (cut) glEnable(GL_SCISSOR_TEST), glScissor(0, 0, 1, 1);
                for (int j = 0; j < 8; j++) {
                    if (k_test[t].told) glDrawRangeElements(GL_TRIANGLES, 0, (k_test[t].memory == 1 || k_test[t].memory == 3 ? 8u : 1u) * N * N - 1u, TRIS * 3, GL_UNSIGNED_SHORT, at);
                    else glDrawElements(GL_TRIANGLES, TRIS * 3, GL_UNSIGNED_SHORT, at);
                }
                glFlush();
            }
            glFinish();
            ms[cut][turn] = (double)(kes_time_us() - t0) / 4000.0;
        }
        qsort(ms[0], 9, sizeof(double), by_size), qsort(ms[1], 9, sizeof(double), by_size);
        printf("micro: %-58s %6.2f   out of the picture %6.2f\n", k_test[t].name, ms[0][4], ms[1][4]);
    }
    /* the same triangles in more and more draws. The chip is kept busy while the draws are handed over: what it takes for them is the time
     * between the end of that and their own */
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib[0]), glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof ix[2], ix[2], GL_STATIC_DRAW), glBindVertexBuffer(0, buf[0], 0, 16);
    static const struct { u32 draws; int change, tris; } k_cut[] = {{8, 0, 1}, {64, 0, 1}, {512, 0, 1}, {512, 1, 1}, {2048, 0, 1}, {2048, 1, 1}, {2048, 1, 0}, {512, 1, 0}};
    const PFNGLFENCESYNCPROC fence = (PFNGLFENCESYNCPROC)kes_gl_proc("glFenceSync");
    const PFNGLCLIENTWAITSYNCPROC waited = (PFNGLCLIENTWAITSYNCPROC)kes_gl_proc("glClientWaitSync");
    const PFNGLDELETESYNCPROC fence_gone = (PFNGLDELETESYNCPROC)kes_gl_proc("glDeleteSync");
    GLuint busy;
    picture(GL_RGBA8, 640, 480, &busy, 0);
    printf("micro: triangles in so many draws; milliseconds of the chip\n");
    for (u32 t = 0; t < sizeof k_cut / sizeof *k_cut; t++) {
        double ms[2][9];
        const u32 per = k_cut[t].tris ? 63504u / k_cut[t].draws * 3u : 3u;
        for (int cut = 0; cut < 2; cut++) for (int turn = 0; turn < 9; turn++) {
            GLsync end[2];
            for (int i = 0; i < 2; i++) {
                glBindFramebuffer(GL_FRAMEBUFFER, i ? fbo : busy), glViewport(0, 0, 640, 480), glDisable(GL_SCISSOR_TEST), glClear(GL_COLOR_BUFFER_BIT);
                if (cut) glEnable(GL_SCISSOR_TEST), glScissor(0, 0, 1, 1); /* (corners are worked on while the last picture's pixels are: busy with corners, then) */
                if (!i) for (int j = 0; j < (cut ? 900 : 300); j++) glDrawRangeElements(GL_TRIANGLES, 0, N * N - 1u, TRIS * 3, GL_UNSIGNED_SHORT, NULL);
                for (u32 j = 0; i && j < k_cut[t].draws; j++) {
                    if (k_cut[t].change) { const float c[4] = {1.f, 1.f, 0.f, (float)j * 1e-4f}; glUniform4fv(5, 1, c); }
                    glDrawRangeElements(GL_TRIANGLES, 0, N * N - 1u, (GLsizei)per, GL_UNSIGNED_SHORT, (const void *)(uintptr_t)((j * per) % (TRIS * 3u - per + 1u) / 3u * 6u));
                }
                end[i] = fence(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
                glFlush();
            }
            const int early = waited(end[0], 0, 0) == GL_TIMEOUT_EXPIRED; /* (else the chip was done too soon, and this says nothing) */
            waited(end[0], 0, 1000000000ull);
            const u64 t0 = kes_time_us();
            waited(end[1], 0, 1000000000ull);
            ms[cut][turn] = early ? (double)(kes_time_us() - t0) / 1000.0 : 999.0;
            fence_gone(end[0]), fence_gone(end[1]);
        }
        qsort(ms[0], 9, sizeof(double), by_size), qsort(ms[1], 9, sizeof(double), by_size);
        printf("micro: %5u draws of %5u triangles%-32s %6.2f   out of the picture %6.2f\n", k_cut[t].draws, per / 3u, k_cut[t].change ? ", a constant changed each time" : "", ms[0][4], ms[1][4]);
    }
    const GLenum e = glGetError();
    if (e) printf("micro: GL error %x\n", e);
    glDisable(GL_SCISSOR_TEST);
}

void kes_micro(void) {
    const u32 size = 32u << 20;
    const Storage storage = (Storage)kes_gl_proc("glBufferStorageEXT");
    const DrawBase base = (DrawBase)(kes_gl_proc("glDrawRangeElementsBaseVertex") ? kes_gl_proc("glDrawRangeElementsBaseVertex") : kes_gl_proc("glDrawRangeElementsBaseVertexEXT"));
    printf("micro: %s, %s\nmicro: extensions %s\n", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_EXTENSIONS));
    passes(), nets();
    GLuint fbo, pic, tex[32], samp[4], prog[4];
    GLint loc[4][2];
    glGenTextures(1, &pic), glBindTexture(GL_TEXTURE_2D, pic), glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 640, 480);
    glGenFramebuffers(1, &fbo), glBindFramebuffer(GL_FRAMEBUFFER, fbo), glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pic, 0);
    glGenTextures(32, tex), glGenSamplers(4, samp);
    static u32 px[64 * 64];
    for (int i = 0; i < 32; i++) {
        for (int k = 0; k < 64 * 64; k++) px[k] = (u32)(k * 2654435761u) ^ (u32)i;
        glBindTexture(GL_TEXTURE_2D, tex[i]), glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 64, 64), glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    for (int i = 0; i < 4; i++) {
        glSamplerParameteri(samp[i], GL_TEXTURE_MIN_FILTER, GL_LINEAR), glSamplerParameteri(samp[i], GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glSamplerParameteri(samp[i], GL_TEXTURE_WRAP_S, i & 1 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        prog[i] = program(i, 0), loc[i][0] = glGetUniformLocation(prog[i], "kF0"), loc[i][1] = glGetUniformLocation(prog[i], "kF1");
    }
    const GLuint prows = program(0, 1);
    const GLint ra = glGetUniformLocation(prows, "a"), rk = glGetUniformLocation(prows, "k");
    glViewport(0, 0, 640, 480);
    for (int mapped = storage ? 1 : 0; mapped >= 0; mapped--) {
        GLuint buf;
        glGenBuffers(1, &buf), glBindBuffer(GL_COPY_WRITE_BUFFER, buf);
        u8 *m;
        if (mapped) {
            const GLbitfield f = GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | 0x0040 | 0x0080; /* persistent, coherent */
            storage(GL_COPY_WRITE_BUFFER, size, NULL, f), m = (u8 *)glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, size, f);
        } else glBufferData(GL_COPY_WRITE_BUFFER, size, NULL, GL_DYNAMIC_DRAW), m = (u8 *)glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, size, GL_MAP_WRITE_BIT);
        if (!m) { printf("micro: no memory\n"); return; }
        memset(m, 0, size);
        if (mapped) { /* a driver that looks at the blocks itself (Mesa's Panfrost) reads them from here, value by value */
            const u64 t0 = kes_time_us();
            u32 sum = 0;
            for (u32 i = 0; i < 65536u; i++) sum += ((volatile u32 *)m)[i * 16u + (i & 15u)];
            const u64 t1 = kes_time_us();
            for (u32 i = 0; i < 65536u; i++) sum += ((volatile u32 *)m)[i];
            const u64 t2 = kes_time_us();
            for (u32 i = 0; i < 65536u; i++) ((volatile u32 *)m)[i] = sum & 0u;
            const u64 t3 = kes_time_us();
            printf("micro: the mapped memory, nanoseconds for 4 bytes: read here and there %.0f, read in a row %.0f, written in a row %.0f\n", (double)(t1 - t0) / 65.536, (double)(t2 - t1) / 65.536, (double)(t3 - t2) / 65.536);
        }
        u16 *ix = (u16 *)(m + (16u << 20)); /* 500 lists of 120 indices, 512 bytes apart */
        for (u32 d = 0; d < DRAWS; d++) for (u32 i = 0; i < 120u; i++) ix[d * 256u + i] = (u16)(i % 64u);
        if (!mapped) glUnmapBuffer(GL_COPY_WRITE_BUFFER), m = NULL;
        GLuint vao[8];
        glGenVertexArrays(8, vao);
        for (int i = 0; i < 8; i++) {
            glBindVertexArray(vao[i]);
            static const GLint n[4] = {3, 4, 2, 4};
            static const GLenum t[4] = {GL_FLOAT, GL_BYTE, GL_HALF_FLOAT, GL_UNSIGNED_BYTE};
            static const GLuint at[4] = {0, 12, 16, 20};
            for (GLuint a = 0; a < 4; a++) glEnableVertexAttribArray(a), glVertexAttribFormat(a, n[a], t[a], a == 1 || a == 3, at[a]), glVertexAttribBinding(a, 0);
            glBindVertexBuffer(0, buf, 8u << 20, 24), glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buf);
        }
        static const struct { int what; const char *name; } k_test[] = {
            {0, "nothing"}, {PLAIN, "nothing, the range not told"}, {IB, "where the indices are"}, {IB | PLAIN, "where the indices are, the range not told"},
            {UB0, "block 0 (1024 bytes)"}, {UB1, "block 1 (128)"}, {UB2, "block 2 (256)"}, {UB0 | UB1 | UB2, "all three blocks"}, {UB2 | WRITE, "block 2, written just before"},
            {UNI, "two uniforms"}, {VB, "where the vertices are"}, {BASE, "where the vertices are, as a base vertex"}, {IB | BASE, "indices and base vertex"}, {IB | VB, "indices and vertices"},
            {TEX, "a texture"}, {SAMP, "a sampler"}, {VAO, "the vertex layout"}, {STATE, "blending"}, {RASTER, "depth test and culled side"}, {PROG, "the program"}, {INST, "nothing, as 1 instance"},
            {IB | UB2, "a mesh of the engine's: indices, block 2"}, {IB | UB2 | VB, "the same, vertices"}, {IB | UB2 | BASE, "the same, base vertex"},
            {ROWS, "256 bytes of plain uniforms instead of block 2"}, {ROWS | FRAME, "the same, and 1024 instead of block 0"}, {IB | ROWS | VB, "a mesh of the engine's with plain uniforms: indices, vertices, 256 bytes"},
            {IB | UB0 | UB2 | VB, "the same, vertices, block 0"}, {IB | UB2 | VB | TEX, "the same, vertices, texture"}, {IB | UB2 | VB | TEX | VAO | PROG, "the same, vertices, texture, layout, program"},
        };
        printf("micro: memory %s; microseconds of a draw, by what changes        own   all\n", mapped ? "mapped for good" : "the driver's own");
        for (u32 k = 0; k < sizeof k_test / sizeof *k_test; k++) {
            const int w = k_test[k].what;
            if ((w & BASE && !base) || (w & WRITE && !m)) continue;
            double own[15], all[15];
            for (int turn = 0; turn < 15; turn++) {
                glFinish();
                glBindFramebuffer(GL_FRAMEBUFFER, fbo), glClear(GL_COLOR_BUFFER_BIT);
                glBindVertexArray(vao[0]), glUseProgram(w & ROWS ? prows : prog[0]);
                glBindVertexBuffer(0, buf, 8u << 20, 24);
                for (GLuint b = 0; b < 3; b++) glBindBufferRange(GL_UNIFORM_BUFFER, b, buf, 0, b == 0 ? 1024 : b == 1 ? 128 : 256);
                for (GLuint u = 0; u < 2; u++) glActiveTexture(GL_TEXTURE0 + u), glBindTexture(GL_TEXTURE_2D, tex[u]), glBindSampler(u, samp[0]);
                glDisable(GL_BLEND), glDisable(GL_CULL_FACE);
                const double a = cpu(CLOCK_THREAD_CPUTIME_ID), p = cpu(CLOCK_PROCESS_CPUTIME_ID);
                for (u32 i = 0; i < DRAWS; i++) {
                    if (w & PROG) glUseProgram(prog[i & 3u]);
                    if (w & VAO) glBindVertexArray(vao[i & 7u]);
                    if (w & WRITE) memset(m + i * SPREAD + 2048, (int)turn & 1, 256);
                    if (w & UB0) glBindBufferRange(GL_UNIFORM_BUFFER, 0, buf, i * SPREAD, 1024);
                    if (w & UB1) glBindBufferRange(GL_UNIFORM_BUFFER, 1, buf, i * SPREAD + 1024, 128);
                    if (w & UB2) glBindBufferRange(GL_UNIFORM_BUFFER, 2, buf, i * SPREAD + 2048, 256);
                    if (w & UNI) { const float v[4] = {(float)i, 1, 2, 3}; glUniform4fv(loc[0][0], 1, v), glUniform4fv(loc[0][1], 1, v); }
                    if (w & ROWS) { static float v[64][4]; v[0][0] = (float)i; glUniform4fv(rk, 16, v[0]); if (w & FRAME) glUniform4fv(ra, 64, v[0]); }
                    if (w & VB) glBindVertexBuffer(0, buf, (8u << 20) + i * 6144u, 24);
                    if (w & TEX) glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, tex[i & 31u]);
                    if (w & SAMP) glBindSampler(0, samp[i & 3u]);
                    if (w & STATE) { if (i & 1u) glEnable(GL_BLEND); else glDisable(GL_BLEND); }
                    if (w & RASTER) { if (i & 1u) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE); glDepthFunc(i & 1u ? GL_LEQUAL : GL_ALWAYS); }
                    const void *at = (const void *)(uintptr_t)((16u << 20) + (w & IB ? i * 512u : 0u));
                    if (w & BASE) base(GL_TRIANGLES, 0, 63, 120, GL_UNSIGNED_SHORT, at, (GLint)(i * 256u));
                    else if (w & INST) glDrawElementsInstanced(GL_TRIANGLES, 120, GL_UNSIGNED_SHORT, at, 1);
                    else if (w & PLAIN) glDrawElements(GL_TRIANGLES, 120, GL_UNSIGNED_SHORT, at);
                    else glDrawRangeElements(GL_TRIANGLES, 0, 63, 120, GL_UNSIGNED_SHORT, at);
                }
                glFlush();
                own[turn] = (cpu(CLOCK_THREAD_CPUTIME_ID) - a) / DRAWS;
                glFinish();
                all[turn] = (cpu(CLOCK_PROCESS_CPUTIME_ID) - p) / DRAWS;
            }
            qsort(own, 15, sizeof *own, by_size), qsort(all, 15, sizeof *all, by_size);
            printf("micro: %-58s %5.1f %5.1f\n", k_test[k].name, own[7], all[7]);
        }
        glDeleteBuffers(1, &buf);
        const GLenum e = glGetError();
        if (e) printf("micro: GL error %x\n", e);
    }
    fflush(stdout);
}

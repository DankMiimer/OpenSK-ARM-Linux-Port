/* The film before the title: the original shows Bethesda's logo when it starts, Data/Video/BGS_Logo.bik. Here that is the player's own
 * file as it is, data/intro.bik (install.py puts it there); without it there is no film. The engine has the frame for it
 * (app/vita/boot_film.h, with the Vita's player): it starts before everything else, the game loads behind it, and the title comes when
 * both are done. A thread here takes the file apart and decodes (libavcodec, ffmpeg.org, LGPL 2.1), the drawing thread shows
 * (film_step in gxm_gles.c). Pictures that would come too late are left out, the sound goes on. */
#include "kes_film.h"

#include "app/vita/boot_film.h"
#include "platform/input.h"

#include <libavcodec/avcodec.h>
#include <libavutil/log.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kes.h"

#define RING 4u /* decoded ahead */

static struct {
    FILE *f;
    AVCodecContext *video, *audio;
    AVPacket *p;
    AVFrame *heard;
    u32 *at, pictures, tracks, biggest; /* where each picture begins; lowest bit: it needs no other */
    u32 num, den;
    float last[2], phase, step; /* of the sound, on its way to 48 kHz */
    AVFrame *ring[RING];
    u32 number[RING];
    pthread_t thread;
    atomic_uint head, tail;
    atomic_int on, stop, all, held; /* all: decoded to the end; held: the drawing thread has one in its hands */
    _Atomic u64 t0;
    u32 shown, late;
    u64 work;
} F;

static u32 le32(const u8 *b) { return b[0] | (u32)b[1] << 8 | (u32)b[2] << 16 | (u32)b[3] << 24; }

static u64 due(u32 picture) { return atomic_load(&F.t0) + (u64)picture * 1000000u * F.den / F.num; }

/* ---- the file ---------------------------------------------------------------------------------------------------- */

static AVCodecContext *decoder(enum AVCodecID id, const u8 extra[4]) {
    const AVCodec *c = avcodec_find_decoder(id);
    AVCodecContext *x = c ? avcodec_alloc_context3(c) : NULL;
    if (!x) return NULL;
    x->extradata = av_mallocz(4 + AV_INPUT_BUFFER_PADDING_SIZE);
    if (x->extradata) memcpy(x->extradata, extra, 4), x->extradata_size = 4;
    return x;
}

static int open_file(const char *path) {
    u8 h[44], t[8];
    if (!(F.f = fopen(path, "rb")) || fread(h, 1, sizeof h, F.f) != sizeof h || memcmp(h, "BIK", 3) || h[3] < 'b' || h[3] > 'k') return 0;
    const u32 size = le32(h + 4) + 8u, w = le32(h + 20), high = le32(h + 24);
    F.pictures = le32(h + 8), F.num = le32(h + 28), F.den = le32(h + 32), F.tracks = le32(h + 40);
    if (!F.pictures || F.pictures > 100000u || !w || w > 1920u || !high || high > 1088u || !F.num || !F.den || F.tracks > 16u) return 0;
    if (F.num / F.den > 120u) return 0;
    if (!(F.video = decoder(AV_CODEC_ID_BINKVIDEO, h + 36))) return 0;
    F.video->codec_tag = le32(h), F.video->width = (int)w, F.video->height = (int)high;
    if (avcodec_open2(F.video, F.video->codec, NULL) < 0) return 0;
    if (h[3] == 'k') fseek(F.f, 4, SEEK_CUR);
    fseek(F.f, 4 * (long)F.tracks, SEEK_CUR);
    for (u32 i = 0; i < F.tracks; i++) {
        if (fread(t, 1, 4, F.f) != 4) return 0;
        const u32 rate = t[0] | (u32)t[1] << 8, flags = t[2] | (u32)t[3] << 8;
        if (i || rate < 8000u || rate > 48000u) continue; /* (further ones are other languages) */
        F.audio = decoder(flags & 0x1000u ? AV_CODEC_ID_BINKAUDIO_DCT : AV_CODEC_ID_BINKAUDIO_RDFT, h);
        if (!F.audio) continue;
        F.audio->sample_rate = (int)rate;
        av_channel_layout_default(&F.audio->ch_layout, flags & 0x2000u ? 2 : 1);
        if (avcodec_open2(F.audio, F.audio->codec, NULL) < 0) avcodec_free_context(&F.audio);
        else F.step = (float)rate / 48000.f;
    }
    fseek(F.f, 4 * (long)F.tracks, SEEK_CUR);
    if (!(F.at = malloc((F.pictures + 1u) * 4u)) || fread(F.at, 4, F.pictures, F.f) != F.pictures) return 0;
    F.at[F.pictures] = size;
    for (u32 i = 0; i < F.pictures; i++) {
        const u32 a = F.at[i] & ~1u, b = F.at[i + 1] & ~1u;
        if (b <= a || b - a > (8u << 20)) return 0;
        if (b - a > F.biggest) F.biggest = b - a;
    }
    F.p = av_packet_alloc(), F.heard = av_frame_alloc();
    for (u32 i = 0; i < RING; i++)
        if (!(F.ring[i] = av_frame_alloc())) return 0;
    return F.p && F.heard;
}

static void close_file(void) {
    if (F.f) fclose(F.f);
    avcodec_free_context(&F.video), avcodec_free_context(&F.audio);
    av_packet_free(&F.p), av_frame_free(&F.heard);
    for (u32 i = 0; i < RING; i++) av_frame_free(&F.ring[i]);
    free(F.at);
    memset(&F, 0, sizeof F);
}

/* ---- decoding ---------------------------------------------------------------------------------------------------- */

static void hear(const u8 *b, u32 n) {
    if (av_new_packet(F.p, (int)n) < 0) return;
    memcpy(F.p->data, b, n);
    if (avcodec_send_packet(F.audio, F.p) < 0) { av_packet_unref(F.p); return; }
    av_packet_unref(F.p);
    while (avcodec_receive_frame(F.audio, F.heard) >= 0) {
        const int ch = F.heard->ch_layout.nb_channels, apart = F.heard->format == AV_SAMPLE_FMT_FLTP;
        s16 out[1024][2];
        u32 k = 0;
        for (int i = 0; i < F.heard->nb_samples; i++) {
            float now[2];
            for (int c = 0; c < 2; c++) {
                const int from = c < ch ? c : 0;
                now[c] = apart ? ((const float *)F.heard->extended_data[from])[i] : ((const float *)F.heard->data[0])[i * ch + from];
            }
            for (; F.phase < 1.f; F.phase += F.step) {
                for (int c = 0; c < 2; c++) {
                    const float v = (F.last[c] + (now[c] - F.last[c]) * F.phase) * 32767.f;
                    out[k][c] = (s16)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v);
                }
                if (++k == 1024u) kes_film_sound_put(out[0], k), k = 0;
            }
            F.phase -= 1.f, F.last[0] = now[0], F.last[1] = now[1];
        }
        if (k) kes_film_sound_put(out[0], k);
        av_frame_unref(F.heard);
    }
}

static int look(const u8 *b, u32 n, u32 picture) {
    if (av_new_packet(F.p, (int)n) < 0) return 0;
    memcpy(F.p->data, b, n);
    if (F.at[picture] & 1u) F.p->flags |= AV_PKT_FLAG_KEY;
    u64 t = kes_time_us();
    const int sent = avcodec_send_packet(F.video, F.p);
    av_packet_unref(F.p);
    if (sent < 0) return 0;
    F.work += kes_time_us() - t;
    while (!atomic_load(&F.stop) && atomic_load(&F.head) - atomic_load(&F.tail) >= RING) usleep(3000);
    if (atomic_load(&F.stop)) return 0;
    const u32 h = atomic_load(&F.head);
    AVFrame *f = F.ring[h % RING];
    av_frame_unref(f);
    t = kes_time_us();
    if (avcodec_receive_frame(F.video, f) < 0) return 1; /* (the picture before it stays) */
    F.work += kes_time_us() - t;
    F.number[h % RING] = picture;
    atomic_store(&F.head, h + 1u);
    return 1;
}

static void *film_main(void *arg) {
    u8 *b = malloc(F.biggest);
    (void)arg;
    for (u32 i = 0; b && i < F.pictures && !atomic_load(&F.stop); i++) {
        const u32 at = F.at[i] & ~1u, n = (F.at[i + 1] & ~1u) - at;
        u32 k = 0;
        if (fseek(F.f, (long)at, SEEK_SET) || fread(b, 1, n, F.f) != n) break;
        for (u32 t = 0; t < F.tracks; t++) {
            if (n - k < 4u) { k = n; break; }
            const u32 s = le32(b + k);
            k += 4u;
            if (s > n - k) { k = n; break; }
            if (!t && F.audio && s >= 4u) hear(b + k, s);
            k += s;
        }
        if (k >= n || !look(b + k, n - k, i)) break;
    }
    free(b);
    atomic_store(&F.all, 1);
    while (!atomic_load(&F.stop) && atomic_load(&F.head) != atomic_load(&F.tail)) usleep(5000);
    if (!atomic_load(&F.stop) && atomic_load(&F.t0))
        while (!atomic_load(&F.stop) && kes_time_us() < due(F.pictures)) usleep(5000);
    kes_film_sound_end(atomic_load(&F.stop));
    atomic_store(&F.on, 0);
    return NULL;
}

/* ---- the drawing thread ------------------------------------------------------------------------------------------ */

int kes_film_on(void) { return atomic_load_explicit(&F.on, memory_order_relaxed); }

static int take(KesFilmPicture *p) {
    const u32 h = atomic_load(&F.head);
    u32 t = atomic_load(&F.tail);
    if (h == t || atomic_load(&F.stop)) return 0;
    const u64 now = kes_time_us();
    if (!atomic_load(&F.t0)) { /* a few are there before it begins */
        if (h - t < RING && !atomic_load(&F.all)) return 0;
        atomic_store(&F.t0, now), kes_film_sound_go();
    }
    for (; h - t > 1u && due(F.number[(t + 1u) % RING]) <= now; F.late++) atomic_store(&F.tail, ++t);
    if (due(F.number[t % RING]) > now) return 0;
    const AVFrame *f = F.ring[t % RING];
    for (int i = 0; i < 3; i++) p->plane[i] = f->data[i], p->pitch[i] = f->linesize[i];
    p->w = f->width, p->h = f->height;
    return 1;
}

int kes_film_take(KesFilmPicture *p) {
    atomic_store(&F.held, 1);
    const int is = take(p);
    if (!is) atomic_store(&F.held, 0);
    return is;
}
void kes_film_back(void) { F.shown++, atomic_fetch_add(&F.tail, 1), atomic_store(&F.held, 0); }

/* ---- the game (app/vita/boot_film.h) ----------------------------------------------------------------------------- */

u32 osk_boot_film_start(const char *path) {
    if (!kes_env("KES_FILM", 1)) return 0;
    memset(&F, 0, sizeof F);
    av_log_set_level(AV_LOG_QUIET);
    if (!open_file(path)) {
        printf("kes: %s is no film for this\n", path);
        close_file();
        return 0;
    }
    if (F.audio && !kes_film_sound()) avcodec_free_context(&F.audio);
    atomic_store(&F.on, 1);
    if (pthread_create(&F.thread, NULL, film_main, NULL)) {
        kes_film_sound_end(1);
        close_file();
        return 0;
    }
    return 1;
}

/* A button ends it, but only from here on: until now the game was not loaded, and there would be nothing to see instead. */
void osk_boot_film_wait(int now) {
    if (!F.f) return;
    const u64 from = kes_time_us();
    const char *why = now ? "not wanted" : "at its end";
    OskInput in;
    if (now) atomic_store(&F.stop, 1);
    else osk_input_poll(&in);
    while (atomic_load(&F.on)) {
        usleep(10000);
        if (atomic_load(&F.stop)) continue;
        osk_input_poll(&in);
        if (in.pressed) why = "button", atomic_store(&F.stop, 1);
        else if (!atomic_load(&F.t0) && kes_time_us() - from > 3000000u) why = "it never began", atomic_store(&F.stop, 1);
    }
    pthread_join(F.thread, NULL);
    const u32 made = atomic_load(&F.head);
    printf("kes: the film is over (%s): %u of %u pictures shown, %u too late, %u us to decode one; waited %u ms for it\n", why, F.shown, F.pictures, F.late,
           (u32)(made ? F.work / made : 0u), (u32)((kes_time_us() - from) / 1000u));
}
void osk_boot_film_free(void) {
    if (!F.f || kes_film_on()) return;
    while (atomic_load(&F.held)) usleep(1000);
    close_file();
}

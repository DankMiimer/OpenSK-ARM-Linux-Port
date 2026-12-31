/* See kes_wma.h. The decoder itself is libavcodec's (ffmpeg.org, LGPL 2.1), built with nothing else in it: build_gles.sh. */
#include "kes_wma.h"

#include "audio/adpcm.h"

#include <libavcodec/avcodec.h>
#include <libavutil/log.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define BLOCK OSK_SOUND_BLOCK_FRAMES

struct KesWma {
    KesWmaInfo i;
    KesWmaRead read;
    void *user;
    AVCodecContext *c;
    AVPacket *p;
    AVFrame *f;
    u32 *marks;       /* frames decoded after each packet */
    u32 packet, packets;
    int flushed;
    s16 *pcm;         /* [channels as handed on][room] */
    u32 room, have, out;
    u64 at;           /* the frame pcm begins with */
    int index[2];     /* the coder's step, from block to block */
};

static u32 le32(const u8 *b) { return b[0] | (u32)b[1] << 8 | (u32)b[2] << 16 | (u32)b[3] << 24; }
static u32 le16(const u8 *b) { return b[0] | (u32)b[1] << 8; }

/* The files name rates that make the same data as a lower one; the decoder needs that one. (As ffmpeg's reader of .xwm has it.) */
static u32 true_bits(u32 ch, u32 rate, u32 bits)
{
    if (ch == 1) {
        if ((rate == 22050 || rate == 32000) && (bits == 48000 || bits == 192000)) return 20000;
        if (rate == 44100 && (bits == 96000 || bits == 192000)) return 48000;
    } else {
        if (rate == 22050 && (bits == 48000 || bits == 192000)) return 32000;
        if ((rate == 32000 || rate == 44100) && bits == 192000) return 48000;
    }
    return bits;
}

int kes_wma_look(KesWmaInfo *i, KesWmaRead read, void *user, u32 size)
{
    u8 b[20];
    u32 at = 0, bytes = 0;
    memset(i, 0, sizeof *i);
    if (size < 64 || !read(user, 0, b, 12)) return 0;
    if (!memcmp(b, "FUZE", 4)) {
        const u32 lips = le32(b + 8);
        if (lips > size - 24) return 0;
        i->mono = 1, at = 12 + lips;
        if (!read(user, at, b, 12)) return 0;
    }
    if (memcmp(b, "RIFF", 4) || memcmp(b + 8, "XWMA", 4)) return 0;
    for (at += 12; at + 8 <= size;) {
        if (!read(user, at, b, 8)) return 0;
        u32 n = le32(b + 4);
        const u32 body = at + 8;
        if (n > size - body) n = size - body;
        if (!memcmp(b, "fmt ", 4) && n >= 16) {
            if (!read(user, body, b, 16) || le16(b) != 0x161) return 0;
            i->channels = (u8)le16(b + 2), i->rate = le32(b + 4), i->bits = le32(b + 8) * 8, i->align = le16(b + 12);
        } else if (!memcmp(b, "dpds", 4) && n >= 4) {
            i->marks_at = body, i->marks = n / 4;
            if (!read(user, body + (i->marks - 1) * 4, b, 4)) return 0;
            bytes = le32(b);
        } else if (!memcmp(b, "data", 4)) {
            i->data_at = body, i->data_size = n;
            break;
        }
        at = body + n + (n & 1);
    }
    if (!i->data_size || i->channels < 1 || i->channels > 2 || i->rate < 8000 || i->rate > 48000 || !i->align || i->align > 16384 || !i->bits) return 0;
    if (i->marks && i->marks * i->align != i->data_size && i->data_size % i->marks == 0) i->align = i->data_size / i->marks;
    if (i->align > i->data_size) return 0;
    i->frames = bytes ? bytes / (2u * i->channels) : (u32)((u64)i->data_size * 8 * i->rate / i->bits);
    i->bits = true_bits(i->channels, i->rate, i->bits);
    if (i->channels == 1) i->mono = 1;
    return i->frames > 0;
}

void kes_wma_header(const KesWmaInfo *i, OskSoundHeader *h)
{
    memset(h, 0, sizeof *h);
    h->magic = OSK_SOUND_MAGIC, h->version = OSK_SOUND_VERSION, h->header_size = sizeof *h;
    h->codec = OSK_SOUND_IMA_ADPCM, h->channels = i->mono ? 1 : 2, h->flags = OSK_SOUND_F_STREAM;
    h->sample_rate = i->rate, h->num_frames = i->frames;
    h->block_bytes = OSK_SOUND_BLOCK_BYTES, h->block_frames = BLOCK, h->data_offset = sizeof *h;
    h->data_size = (i->frames + BLOCK - 1) / BLOCK * OSK_SOUND_BLOCK_BYTES * h->channels;
}

void kes_wma_close(KesWma *w)
{
    if (!w) return;
    avcodec_free_context(&w->c);
    av_packet_free(&w->p);
    av_frame_free(&w->f);
    free(w->marks);
    free(w->pcm);
    free(w);
}

KesWma *kes_wma_open(const KesWmaInfo *i, KesWmaRead read, void *user)
{
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_WMAV2);
    KesWma *w = calloc(1, sizeof *w);
    if (!w || !codec) goto no;
    av_log_set_level(AV_LOG_QUIET);
    w->i = *i, w->read = read, w->user = user, w->out = i->mono ? 1 : 2;
    w->packets = i->data_size / i->align;
    if (i->marks >= w->packets && (w->marks = malloc(w->packets * 4u))) {
        if (!read(user, i->marks_at, w->marks, w->packets * 4u)) goto no;
        for (u32 k = 0; k < w->packets; k++) w->marks[k] /= 2u * i->channels;
    }
    w->c = avcodec_alloc_context3(codec), w->p = av_packet_alloc(), w->f = av_frame_alloc();
    if (!w->c || !w->p || !w->f) goto no;
    if (!(w->c->extradata = av_mallocz(6 + AV_INPUT_BUFFER_PADDING_SIZE))) goto no;
    w->c->extradata_size = 6, w->c->extradata[4] = 31; /* .xwm says nothing about it, and this is how all are made */
    w->c->sample_rate = (int)i->rate, w->c->bit_rate = i->bits, w->c->block_align = (int)i->align, w->c->codec_tag = 0x161;
    av_channel_layout_default(&w->c->ch_layout, i->channels);
    if (avcodec_open2(w->c, codec, NULL) < 0 || av_new_packet(w->p, (int)i->align) < 0) goto no;
    w->index[0] = w->index[1] = -1;
    return w;
no:
    kes_wma_close(w);
    return NULL;
}

/* One frame of the decoder's behind what there is. 0: there are no more. */
static int decode(KesWma *w)
{
    for (int bad = 0;;) {
        const int r = avcodec_receive_frame(w->c, w->f);
        if (!r) break;
        if (r != AVERROR(EAGAIN) || w->flushed) return 0;
        if (w->packet >= w->packets) {
            w->flushed = 1;
            avcodec_send_packet(w->c, NULL);
            continue;
        }
        if (av_packet_make_writable(w->p) < 0 || !w->read(w->user, w->i.data_at + w->packet * w->i.align, w->p->data, w->i.align)) return 0;
        w->packet++;
        if (avcodec_send_packet(w->c, w->p) < 0 && ++bad > 8) return 0;
    }
    const u32 n = (u32)w->f->nb_samples;
    if (w->have + n > w->room) {
        const u32 room = w->have + n + 4096;
        s16 *more = malloc(room * w->out * sizeof *more);
        if (!more) return 0;
        for (u32 c = 0; c < w->out; c++)
            if (w->have) memcpy(more + c * room, w->pcm + c * w->room, w->have * sizeof *more);
        free(w->pcm);
        w->pcm = more, w->room = room;
    }
    const float *l = (const float *)w->f->extended_data[0], *r = (const float *)w->f->extended_data[w->i.channels - 1];
    for (u32 c = 0; c < w->out; c++) {
        const float *from = c ? r : l;
        const int both = w->out < w->i.channels;
        s16 *to = w->pcm + c * w->room + w->have;
        for (u32 k = 0; k < n; k++) {
            const float v = (both ? (l[k] + r[k]) * 0.5f : from[k]) * 32768.f;
            to[k] = (s16)lrintf(v < -32768.f ? -32768.f : v > 32767.f ? 32767.f : v);
        }
    }
    w->have += n;
    av_frame_unref(w->f);
    return 1;
}

static void drop(KesWma *w, u32 n)
{
    if (n > w->have) n = w->have;
    for (u32 c = 0; c < w->out && n < w->have; c++) memmove(w->pcm + c * w->room, w->pcm + c * w->room + n, (w->have - n) * sizeof *w->pcm);
    w->have -= n, w->at += n;
}

/* A piece of music comes round again: on from a packet before the place wanted. The decoder keeps the first three frames to itself
 * then, and it is at the last whole frame but one of what a packet's mark says. */
static void seek(KesWma *w, u64 to)
{
    if (to < w->at || to > w->at + 4u * w->i.rate) {
        const u32 frame = w->i.rate <= 16000 ? 512 : w->i.rate <= 22050 ? 1024 : 2048;
        u32 p = 0;
        while (w->marks && p + 1 < w->packets && w->marks[p] + 2u * frame <= to) p++;
        do {
            avcodec_flush_buffers(w->c);
            w->packet = p, w->flushed = 0, w->have = 0, w->at = 0;
            w->index[0] = w->index[1] = -1;
            if (p && !decode(w)) return;
            if (p) {
                const u64 m = w->marks[w->packet - 1] / frame, pos = m > 1u ? (m - 1u) * frame : 0u;
                w->at = pos > w->have ? pos - w->have : 0u;
            }
        } while (w->at > to && p--);
    }
    while (w->at < to) {
        if (!w->have && !decode(w)) return;
        drop(w, to - w->at < w->have ? (u32)(to - w->at) : w->have);
    }
}
static inline u32 nearest(const OskImaState *s, s32 want)
{
    s32 d = want - s->predictor;
    const s32 step = osk_ima_steps[s->index];
    const u32 sign = d < 0 ? 8 : 0;
    if (d < 0) d = -d;
    d = d * 4 / step;
    return sign | (u32)(d > 7 ? 7 : d);
}

static void encode(const s16 *x, u32 n, u8 *dst, int *index)
{
    OskImaState s = {x[0], *index};
    if (s.index < 0) { /* the first block of all: the step its beginning asks for */
        s32 most = 0;
        for (u32 k = 1; k < 32 && k < n; k++) {
            const s32 d = abs(x[k] - x[k - 1]);
            if (d > most) most = d;
        }
        for (s.index = 0; s.index < 88 && osk_ima_steps[s.index] < most / 2; s.index++) {}
    }
    dst[0] = (u8)x[0], dst[1] = (u8)((u16)x[0] >> 8), dst[2] = (u8)s.index, dst[3] = 0;
    for (u32 k = 0; k < BLOCK; k += 2) {
        const u32 a = nearest(&s, x[k < n ? k : n - 1]);
        osk_ima_step(&s, a);
        const u32 b = nearest(&s, x[k + 1 < n ? k + 1 : n - 1]);
        osk_ima_step(&s, b);
        dst[4 + k / 2] = (u8)(a | b << 4);
    }
    *index = s.index;
}

int kes_wma_blocks(KesWma *w, u32 first, u32 count, u8 *dst)
{
    static const s16 quiet[BLOCK];
    if (w->at != (u64)first * BLOCK) seek(w, (u64)first * BLOCK);
    for (; count; count--) {
        while (w->have < BLOCK && decode(w)) {}
        const u32 n = w->have < BLOCK ? w->have : BLOCK;
        for (u32 c = 0; c < w->out; c++, dst += OSK_SOUND_BLOCK_BYTES) encode(n ? w->pcm + c * w->room : quiet, n ? n : BLOCK, dst, &w->index[c]);
        if (n == BLOCK) drop(w, n);
        else w->at += BLOCK, w->have = 0;
    }
    return 1;
}
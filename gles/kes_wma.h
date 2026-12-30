/* The game's voices (.fuz) and music (.xwm) as they are: decoded while they play, handed on in the engine's own sound blocks
 * (osk/audio.h). So the installer need not convert the 61,000 voice files. */
#ifndef KES_WMA_H
#define KES_WMA_H
#include <osk/audio.h>

typedef int (*KesWmaRead)(void *user, u32 offset, void *dst, u32 bytes); /* 1: all of it */
typedef struct KesWmaInfo {
    u32 rate, frames, bits, align;      /* bits: per second */
    u32 data_at, data_size;             /* the packets */
    u32 marks_at, marks;                /* "dpds": how many bytes are decoded after each packet */
    u8 channels, mono;                  /* mono: a voice, however it was recorded */
} KesWmaInfo;
typedef struct KesWma KesWma;

/* What it is, without decoding anything; 0: neither of the two. */
int kes_wma_look(KesWmaInfo *info, KesWmaRead read, void *user, u32 size);
/* The header the engine would find before such a sound. */
void kes_wma_header(const KesWmaInfo *info, OskSoundHeader *h);
KesWma *kes_wma_open(const KesWmaInfo *info, KesWmaRead read, void *user);
/* `count` groups of blocks from group `first` on. 0: it cannot be read. */
int kes_wma_blocks(KesWma *w, u32 first, u32 count, u8 *dst);
void kes_wma_close(KesWma *w);
#endif
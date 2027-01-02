/* The film before the title (kes_film.c), for the drawing thread. */
#ifndef KES_FILM_H
#define KES_FILM_H

#include <osk/types.h>

typedef struct KesFilmPicture {
    const u8 *plane[3]; /* brightness, then U and V at half the size; TV range, BT.601 */
    int pitch[3];
    int w, h;
} KesFilmPicture;
int kes_film_on(void);                  /* from its start until it is over */
int kes_film_take(KesFilmPicture *p);   /* 1: this one is due now; it stays until kes_film_back */
void kes_film_back(void);

/* kes_audio.c: its sound, 48 kHz in stereo. The game's own is silent meanwhile */
int kes_film_sound(void);               /* before anything else uses SDL; 0: there is none */
void kes_film_sound_put(const s16 *frames, u32 n);
void kes_film_sound_go(void);
void kes_film_sound_end(int now);       /* else what is there is played to its end */

#endif

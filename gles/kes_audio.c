/* Sound through SDL (engine/audio/device.h): 48 kHz, stereo. Without a sound device the game runs on, silent. */
#include "audio/device.h"

#include <SDL2/SDL.h>
#include <stdio.h>

#include "kes_film.h"

static SDL_AudioDeviceID s_dev;
static u32 s_bytes, s_grain;
static Uint32 s_retry_ms;
static SDL_AudioDeviceID s_film;

static int audio_open_dev(int quiet) {
    SDL_AudioSpec want = {.freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = (Uint16)(s_grain < 1024u ? 1024u : s_grain)}, have;
    if (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!s_dev) {
        if (!quiet) fprintf(stderr, "kes: no sound: %s\n", SDL_GetError());
        return 0;
    }
    if (!quiet) printf("kes: sound through %s, %d frames\n", SDL_GetCurrentAudioDriver(), have.samples);
    SDL_PauseAudioDevice(s_dev, 0);
    return 1;
}

/* The film before the title has the sound to itself: most of these systems give it to one only. */
int kes_film_sound(void) {
    SDL_AudioSpec want = {.freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024}, have;
    if (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) s_film = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0); /* begins silent */
    return s_film != 0;
}
void kes_film_sound_put(const s16 *frames, u32 n) { if (s_film) SDL_QueueAudio(s_film, frames, n * 4u); }
void kes_film_sound_go(void) { if (s_film) SDL_PauseAudioDevice(s_film, 0); }
void kes_film_sound_end(int now) {
    if (!s_film) return;
    for (int i = 0; !now && i < 100 && SDL_GetQueuedAudioSize(s_film); i++) SDL_Delay(10);
    SDL_CloseAudioDevice(s_film), s_film = 0;
}

int osk_audio_device_open(u32 grain) {
    s_grain = grain, s_bytes = grain * 4u, s_retry_ms = SDL_GetTicks() + 2000u;
    if (kes_film_on()) { s_retry_ms = SDL_GetTicks(); return 0; } /* (opened below, when it is over) */
    audio_open_dev(0);
    return 0;
}
int osk_audio_device_write(const s16 *buf) {
    if (kes_film_on()) { SDL_Delay(s_bytes / 192u); return 0; }
    if (!s_dev) {
        const Uint32 now = SDL_GetTicks();
        if (s_grain && SDL_TICKS_PASSED(now, s_retry_ms)) {
            s_retry_ms = now + 2000u;
            if (audio_open_dev(1)) printf("kes: sound recovered\n");
        }
        if (!s_dev) { SDL_Delay(s_bytes / 192u); return 0; } /* 192 bytes a millisecond */
    }
    const u32 most = s_bytes > 12288u ? s_bytes : 12288u; /* kept ahead: 64 ms to absorb handheld frame hitches */
    for (int i = 0; SDL_GetQueuedAudioSize(s_dev) > most; i++) {
        if (i > 500) { /* suspended (clamshell sleep) or ALSA stalled: close and retry on resume */
            fprintf(stderr, "kes: the sound stalled, reopening\n");
            osk_audio_device_close();
            s_retry_ms = SDL_GetTicks() + 1000u;
            return 0;
        }
        SDL_Delay(2);
    }
    return SDL_QueueAudio(s_dev, buf, s_bytes) < 0 ? -1 : 0;
}
void osk_audio_device_close(void) {
    if (s_dev) SDL_CloseAudioDevice(s_dev);
    s_dev = 0;
}
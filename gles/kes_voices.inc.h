/* Part of the engine's audio/io.c (screen.py). The installer converts neither voices nor music (tools/patch_oskc.py): music.osk holds
 * the game's own files, voices.osk only a list of where each voice is in "Skyrim - Voices.bsa", which lies beside it or in ../game. */
#include <osk/hash.h>
#include <stdio.h>

typedef struct KesVoices {
    char name[112];
    u64 bytes; /* of the archive: another one has its voices elsewhere */
    u32 count, zero;
} KesVoices; /* and OskAudioEntry[count], with places in bytes */

static void kes_voices_mount(OskAudio *a, const char *path, OskAudioPak *list)
{
    u8 first[4];
    if (list->count && osk_file_read_at(&list->file, osk_audio_entry_offset(list, &list->toc[0]), first, 4) == 4 && !memcmp(first, "RIFF", 4))
        list->raw = 1;
    for (u32 n = 0; a->pak_count < OSK_AUDIO_MAX_PAKS; n++) {
        char key[32], at[640];
        KesVoices v;
        OskAudioPak *own, *p = &a->paks[a->pak_count];
        snprintf(key, sizeof key, "kes/voices/%u", (unsigned)n);
        const OskAudioEntry *e = osk_audio_pak_find(osk_path_key(key), &own);
        if (!e || own != list) return;
        const u64 from = osk_audio_entry_offset(list, e);
        if (e->size < sizeof v || osk_file_read_at(&list->file, from, &v, sizeof v) != (s64)sizeof v || (e->size - sizeof v) / sizeof *p->toc != v.count) return;
        v.name[sizeof v.name - 1] = 0;
        const char *end = strrchr(path, '/');
        const int dir = end ? (int)(end - path) + 1 : 0;
        int there = 0;
        for (int k = 0; k < 2 && !there; k++) {
            snprintf(at, sizeof at, "%.*s%s%s", dir, path, k ? "../game/" : "", v.name);
            if (osk_file_open(&p->file, at) != OSK_OK) continue;
            if (!(there = p->file.size == v.bytes)) osk_file_close(&p->file);
        }
        if (!there) {
            OSK_LOGE("audio: %s is not there any more, or is another one: its voices are missing", v.name);
            continue;
        }
        p->toc = osk_heap_alloc(a->heap, v.count * sizeof *p->toc + 1, 16);
        if (!p->toc || osk_file_read_at(&list->file, from + sizeof v, p->toc, v.count * sizeof *p->toc) != (s64)(v.count * sizeof *p->toc)) {
            OSK_LOGE("audio: no room for the list of %s", v.name);
            if (p->toc) osk_heap_free(a->heap, p->toc);
            p->toc = NULL;
            osk_file_close(&p->file);
            continue;
        }
        p->count = v.count, p->raw = p->bytes = 1;
        a->pak_count++;
        OSK_LOGI("audio: %u voices in %s", (unsigned)v.count, at);
    }
}

typedef struct KesAt { OskAudioPak *pak; u64 offset; } KesAt;
static int kes_read(void *user, u32 offset, void *dst, u32 bytes)
{
    const KesAt *t = user;
    return osk_file_read_at(&t->pak->file, t->offset + offset, dst, bytes) == (s64)bytes;
}
static int kes_stream_read(void *user, u32 offset, void *dst, u32 bytes)
{
    OskStream *s = user;
    return osk_file_read_at(&s->pak->file, s->offset + offset, dst, bytes) == (s64)bytes;
}

static void kes_stream_close(OskStream *s)
{
    kes_wma_close(s->wma);
    s->wma = NULL;
}
static int kes_stream_open(OskStream *s)
{
    KesWmaInfo i;
    kes_stream_close(s);
    if (!s->pak->raw || !kes_wma_look(&i, kes_stream_read, s, s->size)) return 0;
    kes_wma_header(&i, &s->hdr);
    s->wma = kes_wma_open(&i, kes_stream_read, s);
    return s->wma != NULL;
}

/* How long it is; -1: it cannot be read. */
f32 kes_seconds(OskAudioPak *pak, const OskAudioEntry *e)
{
    KesAt at = {pak, osk_audio_entry_offset(pak, e)};
    KesWmaInfo i;
    return kes_wma_look(&i, kes_read, &at, e->size) ? (f32)((double)i.frames / (double)i.rate) : -1.f;
}
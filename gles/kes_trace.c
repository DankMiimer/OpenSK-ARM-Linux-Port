/* What became of every picture, and when: asked for, drawn, done by the chip, on the screen. With KES_TRACE=FILE it goes to FILE when
 * the game ends; bench/late.py finds from it why the ones that came late did. Without it nothing is noted. */
#include "kes.h"

#include <stdio.h>
#include <stdlib.h>

#define MANY (1u << 16)
typedef struct { u64 at[TR_N]; } Row;
static Row *s_row;
static int s_on = -1;
static u32 s_last;

void kes_trace(int what, u32 picture, u64 value) {
    if (s_on < 0) {
        const char *f = getenv("KES_TRACE");
        s_row = f && *f ? (Row *)calloc(MANY, sizeof *s_row) : NULL, s_on = s_row != NULL;
    }
    if (!s_on) return;
    Row *r = &s_row[picture & (MANY - 1u)];
    if (what == TR_ASKED) *r = (Row){{0}}, __atomic_store_n(&s_last, picture, __ATOMIC_RELAXED); /* the first that is known of it */
    r->at[what] = value;
}
void kes_trace_close(void) {
    FILE *f = s_on > 0 ? fopen(getenv("KES_TRACE"), "w") : NULL;
    if (!f) return;
    static const char *const k_name[TR_N] = {"asked", "sent", "begun", "put", "chip", "done", "swap", "shown", "up", "work", "own", "look", "draws", "every", "world", "end"};
    fprintf(f, "picture");
    for (int i = 0; i < TR_N; i++) fprintf(f, ",%s", k_name[i]);
    fprintf(f, "\n");
    for (u32 n = s_last >= MANY ? s_last - MANY + 1u : 1u; n <= s_last; n++) {
        const Row *r = &s_row[n & (MANY - 1u)];
        fprintf(f, "%u", n);
        for (int i = 0; i < TR_N; i++) fprintf(f, ",%llu", (unsigned long long)r->at[i]);
        fprintf(f, "\n");
    }
    fclose(f);
}
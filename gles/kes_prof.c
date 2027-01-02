/* Where does the processor's time go? With KES_PROF=FILE every thread is looked at once a millisecond of its own time; where it was,
 * and through which calls it came there, goes to FILE when the game ends (bench/prof.py makes a table of it). Without it nothing is
 * here but kes_times(), what the recorder of the engine's routes asks for (screen.py, app/route.c). */
#include "kes.h"

#include <dirent.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#define DEEP 12
#define SAMPLES (1u << 19)
typedef struct { int tid; u32 n, rec; u64 pc[DEEP]; } Sample; /* rec: while a route was recorded */
static u64 s_recorded; /* when a picture of a route was, last */
static Sample *s_sample;
static atomic_uint s_n;
static struct { int tid; int timer; char name[16]; } s_seen[64];
static int s_nseen;

static void on_prof(int sig, siginfo_t *info, void *u) {
    (void)sig, (void)info;
#ifdef __aarch64__
    const u32 i = atomic_fetch_add_explicit(&s_n, 1u, memory_order_relaxed);
    if (i >= SAMPLES) return;
    const mcontext_t *m = &((const ucontext_t *)u)->uc_mcontext;
    Sample *s = &s_sample[i];
    s->tid = (int)syscall(__NR_gettid);
    s->rec = kes_time_us() - __atomic_load_n(&s_recorded, __ATOMIC_RELAXED) < 200000u;
    u32 n = 0;
    s->pc[n++] = m->pc, s->pc[n++] = m->regs[30];
    extern const char __executable_start[], etext[];
    const u64 from = (u64)(uintptr_t)__executable_start, to = (u64)(uintptr_t)etext;
    if ((m->pc < from || m->pc >= to) && (m->regs[30] < from || m->regs[30] >= to)) /* a library that keeps no frames (the driver): the first address of ours on the stack is where it was called */
    {
        /* it lies right below the frame of our function that called. Without that frame, as far up as the end of this page: what is behind it may not be there */
        const u64 fp = m->regs[29], low = m->sp;
        const int framed = fp > low && fp < low + (64u << 10);
        for (u64 k = 0, all = framed ? (fp - low) >> 3 : (0x1000u - (low & 0xFFFu)) >> 3; k < all; k++) {
            const u64 v = framed ? ((const u64 *)fp)[-1 - (s64)k] : ((const u64 *)low)[k];
            if (v >= from && v < to) { s->pc[n++] = v; break; }
        }
    }
    const u64 sp = m->sp; /* the chain of frames, as far as it stays within 256 KB of the stack and goes up */
    for (u64 fp = m->regs[29], was = sp; n < DEEP && fp >= was && fp < sp + (256u << 10) && !(fp & 7u);) {
        const u64 next = ((const u64 *)fp)[0], lr = ((const u64 *)fp)[1];
        if (lr < 4096u) break;
        s->pc[n++] = lr, was = fp + 16u, fp = next;
    }
    s->n = n;
#else
    (void)u;
#endif
}
static void threads(void) { /* those that are new since */
    DIR *d = opendir("/proc/self/task");
    const struct dirent *e;
    while (d && (e = readdir(d))) {
        const int tid = atoi(e->d_name);
        int known = tid <= 0 || s_nseen >= 64;
        for (int i = 0; i < s_nseen; i++) known |= s_seen[i].tid == tid;
        if (known) continue;
        char path[64];
        snprintf(path, sizeof path, "/proc/self/task/%d/comm", tid);
        FILE *f = fopen(path, "r");
        s_seen[s_nseen].tid = tid;
        if (f && fgets(s_seen[s_nseen].name, 16, f)) s_seen[s_nseen].name[strcspn(s_seen[s_nseen].name, "\n")] = 0;
        if (f) fclose(f);
        struct sigevent ev;
        memset(&ev, 0, sizeof ev);
        ev.sigev_notify = 4 /* SIGEV_THREAD_ID */, ev.sigev_signo = SIGPROF;
        ev._sigev_un._tid = tid;
        const struct itimerspec every = {{0, 1000000}, {0, 1000000}};
        if (!syscall(__NR_timer_create, (clockid_t)((~(unsigned)tid << 3) | 6u), &ev, &s_seen[s_nseen].timer)) syscall(__NR_timer_settime, s_seen[s_nseen].timer, 0, &every, NULL);
        s_nseen++;
    }
    if (d) closedir(d);
}
static void *watch_main(void *arg) {
    (void)arg;
    for (;;) threads(), sleep(2);
    return NULL;
}
static void prof_write(void) {
    signal(SIGPROF, SIG_IGN);
    FILE *f = fopen(getenv("KES_PROF"), "w"), *m = fopen("/proc/self/maps", "r");
    if (!f) return;
    const u32 n = atomic_load(&s_n) < SAMPLES ? atomic_load(&s_n) : SAMPLES;
    for (int i = 0; i < s_nseen; i++) fprintf(f, "T %d %s\n", s_seen[i].tid, s_seen[i].name);
    for (char l[512]; m && fgets(l, sizeof l, m);)
        if (strstr(l, "r-xp") || strstr(l, "r--p")) fprintf(f, "M %s", l);
    if (m) fclose(m);
    for (u32 i = 0; i < n; i++) {
        fprintf(f, "%s%d", s_sample[i].rec ? "+" : "", s_sample[i].tid);
        for (u32 k = 0; k < s_sample[i].n; k++) fprintf(f, " %llx", (unsigned long long)s_sample[i].pc[k]);
        fputc('\n', f);
    }
    fclose(f);
    printf("kes: %u samples of where the time goes\n", n);
}
void kes_prof_open(void) { /* before the others begin */
    const char *to = getenv("KES_PROF");
    if (!to || !*to) return;
    void *p = mmap(NULL, SAMPLES * sizeof *s_sample, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return;
    s_sample = (Sample *)p;
    struct sigaction a = {.sa_sigaction = on_prof, .sa_flags = SA_SIGINFO | SA_RESTART};
    sigaction(SIGPROF, &a, NULL);
    pthread_t t;
    if (!pthread_create(&t, NULL, watch_main, NULL)) pthread_detach(t);
}
void kes_prof_close(void) { if (s_sample) prof_write(), s_sample = NULL; }

static u64 clock_us(clockid_t c) {
    struct timespec t;
    return clock_gettime(c, &t) ? 0 : (u64)t.tv_sec * 1000000u + (u64)t.tv_nsec / 1000u;
}
/* microseconds, since the one before: this thread's own time and the whole program's; of the picture that was done last: the drawing thread's own time, how long it
 * was busy with it, and the chip (gxm_gles.c). The order is that of the recorder's columns. */
void kes_times(float out[5]) {
    __atomic_store_n(&s_recorded, kes_time_us(), __ATOMIC_RELAXED);
    static u64 was[2];
    const u64 now[2] = {clock_us(CLOCK_THREAD_CPUTIME_ID), clock_us(CLOCK_PROCESS_CPUTIME_ID)};
    u32 of[3];
    kes_picture_times(of);
    out[0] = was[0] ? (float)(now[0] - was[0]) : 0.f, out[1] = (float)of[0], out[2] = was[1] ? (float)(now[1] - was[1]) : 0.f, out[3] = (float)of[1], out[4] = (float)of[2];
    was[0] = now[0], was[1] = now[1];
}
u64 kes_own_time(void) { return clock_us(CLOCK_THREAD_CPUTIME_ID); }

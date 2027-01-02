/* The few system calls OpenSK-Vita's renderer makes besides SceGxm and memory blocks. */
#include "kes.h"

#include <fcntl.h>
#include <link.h>
#include <sched.h>
#include <psp2/appmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

u64 kes_time_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u64)t.tv_sec * 1000000u + (u64)t.tv_nsec / 1000u;
}
int kes_env(const char *name, int def) {
    const char *e = getenv(name);
    return e && *e ? atoi(e) : def;
}

/* What the next picture waits for goes before what can come a little later (reading, shapes to stand on, saving): to the system they are all
 * alike, and there are more of them than processors. rank 2: the drawing, 1: a picture waits for it, -1: it can wait; of the thread that
 * asks, and of those it makes from then on. The drawing goes before everything else there is: a quarter fewer pictures came late with it,
 * while a nicer number alone did nothing. (It waits for the chip or the game in every picture, so the others get their turn.) Going up
 * needs rights that not every system gives its games: then it stays as it is. KES_PRIO=0: all alike; 1: nicer numbers only. */
void kes_thread_rank(int rank) {
    const int how = kes_env("KES_PRIO", 2);
    const id_t me = (id_t)syscall(SYS_gettid);
    if (!how || !rank) return;
    const int to = getpriority(PRIO_PROCESS, me) + (rank > 0 ? -6 : 8);
    setpriority(PRIO_PROCESS, me, to < -19 ? -19 : to > 19 ? 19 : to);
    if (how == 2 && rank == 2 && sched_setscheduler(0, SCHED_RR, &(struct sched_param){.sched_priority = 1})) printf("kes: no right to let the drawing go first\n");
}

SceUInt64 sceKernelGetProcessTimeWide(void) {
    static u64 start;
    if (!start) start = kes_time_us() - 1000000u;
    return kes_time_us() - start;
}
int sceKernelGetThreadId(void) { return (int)syscall(SYS_gettid); }

int sceClibPrintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int n = vprintf(fmt, ap);
    va_end(ap);
    return n;
}

/* The end of the program. The threads are in the middle of something: nothing is taken down, the system does that. */
int sceKernelExitProcess(int res) {
    extern void osk_platform_shutdown(void);
    extern int osk_save_io_busy(void);
    for (int i = 0; i < 60 && osk_save_io_busy(); i++) usleep(50000); /* let any in-flight save finish writing (up to 3 s) */
    usleep(100000);
    osk_platform_shutdown();
    kes_uses_say(), kes_prof_close(), kes_trace_close();
    fflush(NULL);
    _exit(res);
}

#define NO_FILE ((int)0x80010002)
static FILE *s_file[16];

SceUID sceIoOpen(const char *path, int flags, SceMode mode) {
    (void)mode;
    for (int i = 0; i < 16; i++)
        if (!s_file[i]) return (s_file[i] = fopen(path, flags & SCE_O_WRONLY ? "wb" : "rb")) ? i + 1 : NO_FILE;
    return NO_FILE;
}
int sceIoClose(SceUID fd) {
    if (fd < 1 || fd > 16 || !s_file[fd - 1]) return NO_FILE;
    fclose(s_file[fd - 1]);
    s_file[fd - 1] = NULL;
    return 0;
}
SceSSize sceIoRead(SceUID fd, void *buf, SceSize n) {
    return fd < 1 || fd > 16 || !s_file[fd - 1] ? NO_FILE : (SceSSize)fread(buf, 1, n, s_file[fd - 1]);
}
SceSSize sceIoWrite(SceUID fd, const void *buf, SceSize n) {
    return fd < 1 || fd > 16 || !s_file[fd - 1] ? NO_FILE : (SceSSize)fwrite(buf, 1, n, s_file[fd - 1]);
}
int sceIoGetstat(const char *path, SceIoStat *st) {
    FILE *f = fopen(path, "rb"); /* kes_compat.c knows the folder */
    if (!f) return NO_FILE;
    memset(st, 0, sizeof *st);
    fseek(f, 0, SEEK_END);
    st->st_size = ftell(f);
    fclose(f);
    return 0;
}

/* With very little memory the system drops pages of programs (GL's alone has 30 to 60 MB) and reads them again when they are needed, and then
 * all that is around them as well: up to 512 KB for 4, which drops others. Once what is used is there, only what is missing is read. */
static int text_of(struct dl_phdr_info *m, size_t size, void *sum) {
    (void)size;
    for (int i = 0; i < m->dlpi_phnum; i++) {
        const ElfW(Phdr) *h = &m->dlpi_phdr[i];
        if (h->p_type != PT_LOAD || h->p_flags & PF_W || h->p_memsz < 256u << 10) continue;
        const uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE) - 1u, from = (m->dlpi_addr + h->p_vaddr) & ~page, to = (m->dlpi_addr + h->p_vaddr + h->p_memsz + page) & ~page;
        if (!madvise((void *)from, to - from, MADV_RANDOM)) *(size_t *)sum += to - from;
    }
    return 0;
}
void kes_text_sparing(void) {
    size_t sum = 0;
    dl_iterate_phdr(text_of, &sum);
    printf("kes: %u MB of programs are read page by page from here\n", (unsigned)(sum >> 20));
}

void osk_usb_link_start(void) {} /* app/vita/usblink.c: test runs over a Vita's cable */
void osk_file_list_begin(const char *folder) { (void)folder; } /* platform/vita/file_list_vita.c: Linux knows itself what is not there */
void osk_file_list_end(void) {}
int sceAppMgrGetDevInfo(const char *dev, uint64_t *size, uint64_t *left) {
    struct statvfs s;
    const char *data = getenv("KES_DATA");
    (void)dev;
    if (statvfs(data && *data ? data : "data", &s) < 0) return -1;
    *size = (uint64_t)s.f_blocks * s.f_frsize, *left = (uint64_t)s.f_bavail * s.f_frsize;
    return 0;
}

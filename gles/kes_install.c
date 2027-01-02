/* What is shown before there is a game: the installation's screen, and the letters and the bar for the first start's.
 * With KES_INSTALL (the name of Python 3) the program is nothing but that screen: install/install.py finds the player's copy of Skyrim,
 * makes the game's data from it and says how far it is; here it is drawn, and the buttons are read. It ends with 0 when the game can
 * start, with 10 when the player wants out. */
#include "kes.h"
#include "kes_letters.h"
#include "platform/input.h"
#include "app/data_check.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* ---- letters ---- */
int kes_text(u8 *px, int w, int h, int x, int y, int size, int bright, const char *s, int n) { /* px NULL: only how wide it is */
    int at = 0;
    for (; n && *s; n--, s++) {
        const int c = *s < 32 || *s > 126 ? '?' - 32 : *s - 32, lw = k_letters[size][c].w, all = lw * k_letters[size][c].h;
        const int x0 = x + (at + 32) / 64 + k_letters[size][c].x, y0 = y + k_letters[size][c].y;
        const char *q = px ? k_letters[size][c].px : "";
        for (int i = 0; i < all && *q; q++) {
            int run = 0;
            while (*q >= '0' && *q <= '9') run = run * 10 + *q++ - '0';
            for (run = run ? run : 1; run-- && i < all; i++) {
                const int a = x0 + i % lw, b = y0 + i / lw, v = (*q - 'a') * bright / 15;
                u8 *o = px + ((size_t)b * (size_t)w + (size_t)a) * 4;
                if (v && a >= 0 && b >= 0 && a < w && b < h)
                    for (int k = 0; k < 3; k++) o[k] = v > o[k] ? (u8)v : o[k];
            }
        }
        at += k_letters[size][c].on;
    }
    return (at + 63) / 64;
}
/* in lines no wider than `wide`, in the middle; '|' ends a paragraph. Returns where the next line would be */
int kes_words(u8 *px, int w, int h, int y, int size, int bright, int wide, const char *s) {
    while (*s) {
        int n = 0, fits = 0;
        for (; s[n] && s[n] != '|'; n++)
            if (s[n] == ' ') { if (kes_text(NULL, 0, 0, 0, 0, size, 0, s, n) > wide) break; fits = n; }
        if (kes_text(NULL, 0, 0, 0, 0, size, 0, s, n) <= wide) fits = n;
        while (!fits && n > 1 && kes_text(NULL, 0, 0, 0, 0, size, 0, s, n) > wide) n--; /* one long word */
        if (!fits) fits = n;
        kes_text(px, w, h, (w - kes_text(NULL, 0, 0, 0, 0, size, 0, s, fits)) / 2, y, size, bright, s, fits);
        y += k_line[size], s += fits;
        if (*s == '|') y += k_line[size] / 2;
        while (*s == ' ' || *s == '|') s++;
    }
    return y;
}
void kes_bar(u8 *px, int w, int y, float percent) {
    const int x0 = w / 8, x1 = w - x0, to = x0 + 3 + (int)((float)(x1 - x0 - 6) * percent / 100.f);
    for (int j = 0; j < 14; j++)
        for (int i = x0; i < x1; i++) {
            const int edge = !j || j == 13 || i == x0 || i == x1 - 1, in = j > 2 && j < 11 && i > x0 + 2 && i < to;
            if (edge || in) memset(px + ((y + j) * w + i) * 4, edge ? 110 : 200, 3);
        }
}
int kes_picture_width(void) { /* of a picture 480 high, in the screen's shape */
    int sw, sh;
    kes_gl_size(&sw, &sh);
    const int longer = sw > sh ? sw : sh, shorter = sw > sh ? sh : sw;
    return shorter > 0 ? (longer * 480 / shorter) & ~7 : 640;
}

/* ---- install.py ---- */
static struct { pid_t pid; int fd, n; char buf[2048]; } s_child = {.fd = -1};
static volatile sig_atomic_t s_end;
static void on_end(int sig) { (void)sig, s_end = 1; }

static void child_start(const char *what, const char *after) {
    int p[2];
    char *args[] = {getenv("KES_INSTALL"), "-u", "install/install.py", (char *)what, ".", (char *)after, NULL};
    s_child.n = 0, s_child.fd = -1, s_child.pid = 0;
    if (pipe(p)) return;
    fflush(NULL);
    s_child.pid = fork();
    if (!s_child.pid) {
        dup2(p[1], 1);
        for (int i = 3; i < 256; i++) close(i);
        signal(SIGTERM, SIG_DFL), signal(SIGINT, SIG_DFL);
        execvp(args[0], args);
        _exit(127);
    }
    close(p[1]);
    s_child.fd = p[0];
}
/* 1: a line, 0: none yet, -1: it has ended */
static int child_line(char *out, size_t cap, int wait) {
    for (;;) {
        char *e = memchr(s_child.buf, '\n', (size_t)s_child.n);
        if (e) {
            *e = 0;
            snprintf(out, cap, "%s", s_child.buf);
            s_child.n -= (int)(e + 1 - s_child.buf);
            memmove(s_child.buf, e + 1, (size_t)s_child.n);
            return 1;
        }
        if (s_child.n == (int)sizeof s_child.buf) s_child.n = 0;
        if (s_child.fd < 0) return -1;
        struct pollfd f = {s_child.fd, POLLIN, 0};
        if (poll(&f, 1, wait) <= 0) return 0;
        const ssize_t n = read(s_child.fd, s_child.buf + s_child.n, sizeof s_child.buf - (size_t)s_child.n);
        if (n < 0 && errno == EINTR) return 0;
        if (n <= 0) {
            close(s_child.fd), s_child.fd = -1;
            return -1;
        }
        s_child.n += (int)n;
    }
}
static int child_end(void) { /* asks it to, gives it time to tidy up; its exit code */
    int st = 0;
    if (s_child.pid <= 0) return 127;
    if (s_child.fd >= 0) kill(s_child.pid, SIGTERM);
    for (int i = 0; i < 300 && waitpid(s_child.pid, &st, WNOHANG) == 0; i++) usleep(100000);
    if (s_child.fd >= 0) close(s_child.fd), s_child.fd = -1;
    s_child.pid = 0;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}

/* ---- the screen ---- */
enum { LOOK, ASK, WORK, SURE, STOPPING, TROUBLE };
enum { START, AFTER, PLAY, QUIT };
static struct {
    int is, row, rows[6], n, wait; /* wait: seconds until it starts by itself */
    int playable, fits, done, begun, renew, delete_, left, step, steps, secs; /* fits: the data that is there is what this program reads */
    float percent;
    char text[256], note[256], trouble[1600];
} S;

static const char k_old[] = "This version of the port needs new data for the game. With the old data parts of the game may not work.";
static const char *how_long(int s, char *out, size_t cap) {
    const int m = s < 1800 ? (s + 59) / 60 : (s + 150) / 300 * 5;
    if (m >= 60) snprintf(out, cap, "%d h %d min", m / 60, m % 60);
    else snprintf(out, cap, "%d min", m < 1 ? 1 : m);
    return out;
}
static void rows(void) {
    S.n = S.row = 0;
    if (S.playable) {
        S.rows[S.n++] = S.fits ? PLAY : START, S.rows[S.n++] = S.fits ? START : PLAY;
    } else S.rows[S.n++] = START, S.rows[S.n++] = AFTER;
    S.rows[S.n++] = QUIT;
}
static void draw(u8 *px, int w, int h) {
    char t[512], a[64];
    const int wide = w - 48;
    for (int i = 0; i < w * h * 4; i++) px[i] = (i & 3) == 3 ? 255 : 0;
    kes_words(px, w, h, 24, 0, 230, wide, S.is == WORK || S.is == SURE || S.is == STOPPING ? "Installing Skyrim" : "Skyrim");
    if (S.is == LOOK) kes_words(px, w, h, 200, 1, 170, wide, S.note[0] ? S.note : "Looking at your Skyrim files ...");
    if (S.is == TROUBLE) {
        const int y = S.playable ? kes_words(px, w, h, 78, 1, 170, wide, S.fits ? "This version of the port has new data for the game. The old data can still be played." : k_old) + 22 : 100;
        kes_words(px, w, h, y, 1, 200, wide, S.trouble);
        kes_words(px, w, h, h - 40, 2, 150, wide, S.playable ? "A: try again      B: play" : "A: try again      B: quit");
    }
    if (S.is == ASK) {
        int y = kes_words(px, w, h, 78, 1, 170, wide,
                          S.playable ? S.fits ? "This version of the port has new data for the game." : k_old
                          : S.begun  ? "The installation is not finished. It goes on where it stopped."
                                     : "Your Skyrim files are here. This handheld now makes the game's data from them, once.") + 22;
        for (int i = 0; i < S.n; i++, y += 36) {
            const int on = i == S.row;
            switch (S.rows[i]) {
            case START:
                snprintf(t, sizeof t, "%s: about %s", S.renew ? "Make it now" : S.begun ? "Go on" : "Install", how_long(S.left, a, sizeof a));
                break;
            case AFTER: snprintf(t, sizeof t, "Your copied Skyrim files:  <  %s  >", S.delete_ ? "delete when done" : "keep"); break;
            case PLAY: snprintf(t, sizeof t, S.fits ? "Play" : "Play all the same"); break;
            default: snprintf(t, sizeof t, "Quit");
            }
            if (on)
                for (int j = y - 5; j < y + 29; j++)
                    for (int x = 24; x < w - 24; x++) memset(px + (j * w + x) * 4, 45, 3);
            kes_words(px, w, h, y, 1, on ? 245 : 150, wide, t);
        }
        y += 12;
        if (S.rows[S.row] == AFTER) y = kes_words(px, w, h, y, 2, 130, wide, "Deleting them makes 4 GB of room. Only the voices stay: the game plays them from there. The files on your PC are not touched.");
        else if (S.note[0]) y = kes_words(px, w, h, y, 2, 200, wide, S.note);
        else if (!S.playable) y = kes_words(px, w, h, y, 2, 130, wide, "Keep the handheld on its charger. You can stop at any time and go on later.");
        if (S.wait > 0) snprintf(t, sizeof t, "A: choose      It starts by itself in %d s", S.wait);
        kes_words(px, w, h, h - 40, 2, 150, wide, S.wait > 0 ? t : "A: choose");
    }
    if (S.is == WORK || S.is == SURE || S.is == STOPPING) {
        if (S.steps) snprintf(t, sizeof t, "Step %d of %d|%s", S.step, S.steps, S.text);
        else snprintf(t, sizeof t, "Starting ...|%s", S.text);
        kes_words(px, w, h, 104, 1, 180, wide, t);
        kes_bar(px, w, 214, S.percent);
        snprintf(t, sizeof t, "%d %%      about %s left", (int)S.percent, how_long(S.secs, a, sizeof a));
        if (S.steps) kes_words(px, w, h, 240, 1, 200, wide, t);
        kes_words(px, w, h, 304, 2, 130, wide, "Keep the handheld on its charger. You can stop at any time: the next start goes on from here.");
        if (S.is == SURE) kes_words(px, w, h, h - 76, 1, 245, wide, "Stop for now?");
        kes_words(px, w, h, h - 40, 2, 150, wide, S.is == STOPPING ? "Stopping ..." : S.is == SURE ? "A: stop      B: go on" : "B: stop");
    }
}
static void heard(char *l) { /* a line of install.py's */
    char *v = strchr(l, ' ');
    if (!v) return;
    *v++ = 0;
    int a = 0, b = 0;
    sscanf(v, "%d %d", &a, &b);
    if (!strcmp(l, "playable")) S.playable = a, S.fits = a && osk_data_check("ux0:data/opensk/", S.trouble, sizeof S.trouble), S.trouble[0] = 0;
    else if (!strcmp(l, "done")) S.done = a;
    else if (!strcmp(l, "begun")) S.begun = a;
    else if (!strcmp(l, "renew")) S.renew = a;
    else if (!strcmp(l, "after")) S.delete_ = !strcmp(v, "delete");
    else if (!strcmp(l, "left")) S.left = a;
    else if (!strcmp(l, "note")) snprintf(S.note, sizeof S.note, "%s", v);
    else if (!strcmp(l, "error")) snprintf(S.trouble, sizeof S.trouble, "%s", v);
    else if (!strcmp(l, "at")) S.percent = (float)atof(v), v = strchr(v, ' '), S.secs = v ? atoi(v) : 0;
    else if (!strcmp(l, "step")) {
        S.step = a, S.steps = b;
        for (int i = 0; i < 2 && v; i++) v = strchr(v, ' '), v = v ? v + 1 : v;
        snprintf(S.text, sizeof S.text, "%s", v ? v : "");
    }
}
static void look(void) {
    memset(&S, 0, sizeof S);
    S.is = LOOK;
    child_start("look", NULL);
}

int kes_install(void) {
    if (kes_gl_open() < 0) return 3;
    const int w = kes_picture_width(), h = 480;
    u8 *px = malloc((size_t)w * (size_t)h * 4), *was = calloc((size_t)w * (size_t)h, 4);
    if (!px || !was) return 3;
    const char *shot = getenv("KES_INSTALL_SHOT");
    OskInput in;
    osk_input_poll(&in);
    signal(SIGTERM, on_end), signal(SIGINT, on_end), signal(SIGHUP, on_end), signal(SIGPIPE, SIG_IGN);
    u64 asked = 0;
    int nav = 0, code = -1;
    look();
    for (int fresh = 3; code < 0;) {
        char l[2048];
        int r = 0;
        if (S.is == ASK || S.is == TROUBLE) usleep(50000);
        else while ((r = child_line(l, sizeof l, 50)) > 0) heard(l);
        if (r < 0) { /* it has ended */
            const int bad = child_end(), looked = S.is == LOOK;
            if (bad) {
                if (!S.trouble[0]) snprintf(S.trouble, sizeof S.trouble, bad == 127 ? "This system has no Python 3, which the installation needs. Installing PortMaster brings it."
                                                                                    : "The installation ended unexpectedly (%d).|The file log.txt tells more. Another try goes on from here.", bad);
                S.is = TROUBLE;
                printf("kes: %s\n", S.trouble);
            } else if (looked && !S.done) S.is = ASK, rows(), asked = kes_time_us();
            else code = 0;
        }
        osk_input_poll(&in);
        const int to = in.buttons & OSK_BTN_UP || in.ly > 0.6f ? -1 : in.buttons & OSK_BTN_DOWN || in.ly < -0.6f ? 1 : in.buttons & OSK_BTN_LEFT || in.lx < -0.6f ? -2 : in.buttons & OSK_BTN_RIGHT || in.lx > 0.6f ? 2 : 0;
        const int moved = to != nav ? to : 0, a = !!(in.pressed & OSK_BTN_CROSS), b = !!(in.pressed & OSK_BTN_CIRCLE);
        nav = to;
        if (in.pressed || moved) asked = 0; /* somebody is there */
        if (S.is == LOOK && S.note[0] && b) s_end = 1; /* (the test bench waits on this screen: bench/wait.py) */
        if (S.is == ASK) {
            S.wait = asked && !S.playable ? 60 - (int)((kes_time_us() - asked) / 1000000u) : 0;
            if (moved == 1 || moved == -1) S.row = (S.row + moved + S.n) % S.n;
            const int row = S.rows[S.row], go = a || (asked && !S.playable && S.wait <= 0);
            if (row == AFTER && (a || moved == 2 || moved == -2)) S.delete_ = !S.delete_;
            else if (go && row == START) {
                S.is = WORK;
                child_start("run", S.delete_ ? "delete" : "keep");
            } else if (a && row == PLAY) code = 0;
            else if (a && row == QUIT) code = 10;
        } else if (S.is == TROUBLE) {
            if (a) look();
            else if (b) code = S.playable ? 0 : 10;
        } else if (S.is == WORK) {
            if (b) S.is = SURE;
        } else if (S.is == SURE) {
            if (b) S.is = WORK;
            else if (a) S.is = STOPPING, fresh = 3;
        }
        if (s_end) S.is = STOPPING;
        draw(px, w, h);
        if (memcmp(px, was, (size_t)w * (size_t)h * 4)) memcpy(was, px, (size_t)w * (size_t)h * 4), fresh = 3;
        if (fresh) { /* the screen has more than one picture */
            fresh--;
            kes_show(px, w, h);
            FILE *f = shot && fresh == 2 ? fopen(shot, "wb") : NULL; /* (test runs) */
            if (f) {
                fprintf(f, "P6 %d %d 255\n", w, h);
                for (int i = 0; i < w * h; i++) fwrite(px + i * 4, 1, 3, f);
                fclose(f);
            }
        }
        if (S.is == STOPPING && !fresh) {
            child_end();
            code = 10;
        }
    }
    kes_show(NULL, 0, 0);
    kes_gl_close();
    fflush(NULL);
    _exit(code);
}
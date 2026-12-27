/* The character creator. The engine draws it itself, from pictures and places made for a Vita's screen (ui/racemenu.c). On a small screen
 * its parts are as large as the other menus: the kinds of things above, the list on the left, what the race is like on the right, name and
 * race below. racemenu.c lays each of them out as always, and what it added to the list since `from` is then put where it goes. */
#include <osk/types.h>

#include "hud/hud.h"
#include "kes_screen.h"

static float larger(float share) { return 1.f + share * (kes_ui_size() - 1.f); }
#define TABS larger(0.6f)
#define LIST larger(0.9f)
#define FOOT larger(0.7f)
static float top(void) { return 12.f + 37.f * TABS; }
static float bottom(void) { return kes_ui_height() - 41.f * FOOT; }
static float middle(void) { return 0.5f * (top() + bottom()); }

int kes_creator(void) { return kes_ui_wide() < 900.f; }

/* the sheet's place (x, y) goes to (to_x, to_y), and all else around it */
static void put(OskHudList *o, u32 from, float size, float x, float y, float to_x, float to_y) {
    for (u32 i = from; i < o->quad_count; i++) {
        OskHudQuad *q = &o->quads[i];
        q->x = to_x + (q->x - x) * size, q->y = to_y + (q->y - y) * size, q->w *= size, q->h *= size;
    }
}
void kes_creator_tabs(OskHudList *o, u32 hints) { /* the pictures of the two buttons beside them come last */
    if (!kes_creator()) return;
    put(o, 0, TABS, 480.f, 34.f, 480.f, 6.f);
    for (u32 i = hints; i < o->quad_count; i++) o->quads[i].x = i == hints ? 6.f : 954.f - o->quads[i].w;
}
#define ROW 286.f /* the middle of the one that is chosen, on the sheet */
int kes_creator_row(float y, float h) { /* 0: it would lie on what is above or below the list */
    return !kes_creator() || (middle() + (y - ROW) * LIST > top() - 4.f && middle() + (y + h - ROW) * LIST < bottom() + 4.f);
}
void kes_creator_list(OskHudList *o, u32 from) {
    if (!kes_creator()) return;
    put(o, from, LIST, 138.f, ROW, 4.f, middle());
    OskHudQuad *q = &o->quads[from]; /* its frame ends where they begin */
    if (from >= o->quad_count || q->h < 300.f) return;
    const float a = (top() - q->y) / q->h, b = (bottom() - q->y) / q->h, v = q->v1 - q->v0;
    if (a > 0.f && b < 1.f) q->v1 = q->v0 + b * v, q->v0 += a * v, q->y = top(), q->h = bottom() - top();
}
void kes_creator_about(OskHudList *o, u32 from) { /* 325 wide on the sheet, from 344 on; the bar's picture comes first: its shade goes under the text */
    if (!kes_creator() || from + 2u > o->quad_count) return;
    const float size = larger(0.6f);
    float end = 0.f, x = 960.f, y = bottom();
    for (u32 i = from + 1u; i < o->quad_count; i++)
        if (o->quads[i].y + o->quads[i].h > end) end = o->quads[i].y + o->quads[i].h;
    put(o, from + 1u, size, 669.f, end, 950.f, bottom() - 10.f);
    for (u32 i = from + 1u; i < o->quad_count; i++) {
        const OskHudQuad *q = &o->quads[i];
        x = q->x < x ? q->x : x, y = q->y < y ? q->y : y;
    }
    OskHudQuad *q = &o->quads[from];
    const float u = q->u1 - q->u0, v = q->v1 - q->v0;
    q->u0 += 0.45f * u, q->u1 = q->u0 + 0.1f * u, q->v0 += 0.35f * v, q->v1 = q->v0 + 0.1f * v;
    q->x = x - 12.f, q->y = y - 10.f, q->w = 960.f - q->x, q->h = bottom() - q->y;
}
void kes_creator_foot(OskHudList *o, u32 from, int part) { /* the bar, what the buttons do, the name and the race */
    if (!kes_creator()) return;
    if (part == 0) put(o, from, FOOT, 480.f, 503.f, 480.f, bottom());
    if (part == 1) put(o, from, FOOT, 47.f, 503.f, 14.f, bottom());
    if (part == 2) put(o, from, FOOT, 895.f, 503.f, 950.f, bottom());
}
void kes_creator_box(OskHudList *o, u32 from, u32 rects) { /* a question, or the letters for the name */
    if (!kes_creator() || rects >= o->rect_count) return;
    const OskHudRect all = o->rects[rects];
    const float x = all.x + 0.5f * all.w, y = all.y + 0.5f * all.h, high = (bottom() - top() - 8.f) / all.h, wide = 944.f / all.w;
    float size = kes_ui_size();
    size = size > wide ? wide : size, size = size > high ? high : size;
    put(o, from, size, x, y, 480.f, middle());
    for (u32 i = rects; i < o->rect_count; i++) {
        OskHudRect *r = &o->rects[i];
        const float x0 = 480.f + (r->x - x) * size, y0 = middle() + (r->y - y) * size;
        r->x = (s16)x0, r->y = (s16)y0, r->w = (s16)(r->w * size + 0.5f), r->h = (s16)(r->h * size + 0.5f);
    }
}

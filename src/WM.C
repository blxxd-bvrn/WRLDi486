/*
 * WM.C - window manager: window tree, non-client painting (Windows 3.1
 * frames, captions, buttons, scroll bars), hit testing, input dispatch,
 * moving/sizing, minimise/maximise, MDI children, timers, caret, cursor
 * and the dirty-rectangle compositor loop.
 */
#include "wrld.h"

WINDOW *desk, *active;
int wm_quit, wm_pumpdepth;
int cfg_sound = 1, cfg_blink = 530, cfg_icon_spacing = 76, cfg_saver = 0, cfg_saver_min = 5;

#define HT_NONE    0
#define HT_CLIENT  1
#define HT_CAPTION 2
#define HT_SYSMENU 3
#define HT_MIN     4
#define HT_MAX     5
#define HT_MENU    6
#define HT_VSCROLL 7
#define HT_HSCROLL 8
#define HT_LEFT    9
#define HT_RIGHT   10
#define HT_TOP     11
#define HT_BOTTOM  12
#define HT_TL      13
#define HT_TR      14
#define HT_BL      15
#define HT_BR      16
#define HT_ICON    17
#define HT_BORDER  18
#define HT_DESKTOP 19

#define SC_RESTORE 0x7F00
#define SC_MOVE    0x7F10
#define SC_SIZE    0x7F20
#define SC_MIN     0x7F30
#define SC_MAX     0x7F40
#define SC_CLOSE   0x7F60
#define SC_SWITCH  0x7F70
#define SC_NEXT    0x7F80

typedef struct { RECT ir, client, cap, sys, minb, maxb, menu, vsr, hsr; int f; } NC;
static void refit_mdi(WINDOW *w);

#define MAXDIRTY 24
static RECT dirty[MAXDIRTY];
static int ndirty;
static WINDOW *capture;
#define MAXGRAVE 64
static WINDOW *grave[MAXGRAVE];
static int ngrave;
static int drag_on, drag_t;
static RECT drag_r;
static WINDOW *press_w;
static int press_ht;
static int sb_press_vert = -1;
extern int sb_cur_part;
static WINDOW *sb_press_w;
static int caret_phase = 1;
static long caret_next, last_input;
static int forced_cursor = -1, busy_cursor, cur_hide;
static int create_count;

typedef struct { RECT r; void (*paint)(void *); void *ctx; } OVL;
static OVL ovl[8];
static int novl;

/* ------------------------------------------------------------ cursors */
typedef struct { int w, h, hx, hy; BYTE far *p; } CURS;
static CURS curs[CUR_COUNT];
static int cur_dx = -100, cur_dy = -100, cur_dshape = 0;

static const char *c_arrow[] = {
    "X           ", "XX          ", "X.X         ", "X..X        ",
    "X...X       ", "X....X      ", "X.....X     ", "X......X    ",
    "X.......X   ", "X........X  ", "X.....XXXXX ", "X..X..X     ",
    "X.X X..X    ", "XX  X..X    ", "X    X..X   ", "     X..X   ",
    "      X..X  ", "      X..X  ", "       XX   ", NULL};
static const char *c_wait[] = {
    "XXXXXXXXXXXXXXX", "X.............X", "XXXXXXXXXXXXXXX", " X...........X ",
    " X...........X ", " X..X.X.X.X..X ", " X...X.X.X...X ", "  X...X.X...X  ",
    "   X...X...X   ", "    X.....X    ", "     X.X.X     ", "     X...X     ",
    "    X..X..X    ", "   X...X...X   ", "  X....X....X  ", " X.....X.....X ",
    " X....X.X....X ", " X...X.X.X...X ", " X..X.X.X.X..X ", "XXXXXXXXXXXXXXX",
    "X.............X", "XXXXXXXXXXXXXXX", NULL};
static const char *c_ibeam[] = {
    "III III", "   I   ", "   I   ", "   I   ", "   I   ", "   I   ", "   I   ",
    "   I   ", "   I   ", "   I   ", "   I   ", "   I   ", "   I   ", "   I   ",
    "   I   ", "III III", NULL};
static const char *c_cross[] = {
    "       I       ", "       I       ", "       I       ", "       I       ",
    "       I       ", "       I       ", "               ", "IIIIII   IIIIII",
    "               ", "       I       ", "       I       ", "       I       ",
    "       I       ", "       I       ", "       I       ", NULL};
static const char *c_ns[] = {
    "    .    ", "   .X.   ", "  .XXX.  ", " .XXXXX. ", ".XXXXXXX.", "....X....",
    "   .X.   ", "   .X.   ", "   .X.   ", "   .X.   ", "   .X.   ", "   .X.   ",
    "....X....", ".XXXXXXX.", " .XXXXX. ", "  .XXX.  ", "   .X.   ", "    .    ", NULL};
static const char *c_nwse[] = {
    "........       ", ".XXXXX.        ", ".XXXX.         ", ".XXX.          ",
    ".XX.X.         ", ".X. .X.        ", "..   .X.       ", "      .X.      ",
    "       .X.   ..", "        .X. .X.", "         .X.XX.", "          .XXX.",
    "         .XXXX.", "        .XXXXX.", "       ........", NULL};
static const char *c_hand[] = {
    "     XX         ", "    X..X        ", "    X..X        ", "    X..X        ",
    "    X..XXX      ", "    X..X..XXX   ", " XX X..X..X..XX ", "X..XX..X..X..X.X",
    "X...X........X.X", " X..X..........X", "  X............X", "  X...........X ",
    "   X..........X ", "   X.........X  ", "    X........X  ", "    XXXXXXXXXX  ", NULL};
static const char *c_no[] = {
    "     XXXXX     ", "   XX.....XX   ", "  X..XXXXX..X  ", " X.XX     XX.X ",
    " X.X.X      X.X", "X.X X.X     X.X", "X.X  X.X    X.X", "X.X   X.X   X.X",
    "X.X    X.X  X.X", "X.X     X.X X.X", " X.X     X.XX.X", " X.XX     XX.X ",
    "  X..XXXXX..X  ", "   XX.....XX   ", "     XXXXX     ", NULL};

static void cur_make(int id, const char **art, int hx, int hy, int mode)
{
    int w = 0, h = 0, x, y, v;
    char ch;
    CURS *c = &curs[id];
    while (art[h]) { if ((int)strlen(art[h]) > w) w = strlen(art[h]); h++; }
    if (mode == 1) { int t = w; w = h; h = t; }         /* transpose */
    c->w = w; c->h = h; c->hx = hx; c->hy = hy;
    c->p = (BYTE far *)farmalloc((long)w * h);
    if (!c->p) return;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            if (mode == 1) ch = (y < (int)strlen(art[x])) ? art[x][y] : ' ';
            else if (mode == 2) { int sx0 = w - 1 - x; ch = (sx0 < (int)strlen(art[y])) ? art[y][sx0] : ' '; }
            else ch = (x < (int)strlen(art[y])) ? art[y][x] : ' ';
            v = ch == 'X' ? 1 : ch == '.' ? 2 : ch == 'I' ? 3 : 0;
            c->p[y * w + x] = v;
        }
}

static void cur_init(void)
{
    CURS *m;
    int x, y, cx, cy;
    cur_make(CUR_ARROW, c_arrow, 0, 0, 0);
    cur_make(CUR_WAIT, c_wait, 7, 10, 0);
    cur_make(CUR_IBEAM, c_ibeam, 3, 8, 0);
    cur_make(CUR_CROSS, c_cross, 7, 7, 0);
    cur_make(CUR_SIZENS, c_ns, 4, 8, 0);
    cur_make(CUR_SIZEWE, c_ns, 8, 4, 1);
    cur_make(CUR_SIZENWSE, c_nwse, 7, 7, 0);
    cur_make(CUR_SIZENESW, c_nwse, 7, 7, 2);
    cur_make(CUR_HAND, c_hand, 5, 0, 0);
    cur_make(CUR_NO, c_no, 7, 7, 0);
    /* MOVE = NS and WE arrows overlaid */
    m = &curs[CUR_MOVE];
    m->w = 19; m->h = 19; m->hx = 9; m->hy = 9;
    m->p = (BYTE far *)farmalloc(19L * 19);
    if (!m->p) return;
    memset(m->p, 0, 19 * 19);
    for (y = 0; y < curs[CUR_SIZENS].h; y++)
        for (x = 0; x < curs[CUR_SIZENS].w; x++) {
            cx = x + 5; cy = y;
            if (curs[CUR_SIZENS].p[y * curs[CUR_SIZENS].w + x]) m->p[cy * 19 + cx] = curs[CUR_SIZENS].p[y * curs[CUR_SIZENS].w + x];
        }
    for (y = 0; y < curs[CUR_SIZEWE].h; y++)
        for (x = 0; x < curs[CUR_SIZEWE].w; x++) {
            cx = x; cy = y + 5;
            if (curs[CUR_SIZEWE].p[y * curs[CUR_SIZEWE].w + x] == 1 || !m->p[cy * 19 + cx])
                if (curs[CUR_SIZEWE].p[y * curs[CUR_SIZEWE].w + x]) m->p[cy * 19 + cx] = curs[CUR_SIZEWE].p[y * curs[CUR_SIZEWE].w + x];
        }
}

static void cur_rect(RECT *r)
{
    CURS *c = &curs[cur_dshape];
    r_set(r, cur_dx - c->hx, cur_dy - c->hy, c->w, c->h);
}

static void cur_draw(void)
{
    CURS *c = &curs[cur_dshape];
    int x, y, v, x0 = cur_dx - c->hx, y0 = cur_dy - c->hy;
    if (!c->p) return;
    if (!g_visible(x0, y0, c->w, c->h)) return;
    for (y = 0; y < c->h; y++)
        for (x = 0; x < c->w; x++) {
            v = c->p[y * c->w + x];
            if (v == 1) g_pixel(x0 + x, y0 + y, C_BLACK);
            else if (v == 2) g_pixel(x0 + x, y0 + y, C_WHITE);
            else if (v == 3) g_invert(x0 + x, y0 + y, 1, 1);
        }
}

/* ------------------------------------------------------------ tree helpers */
static void unlink_w(WINDOW *w)
{
    WINDOW *p = w->parent;
    if (!p) return;
    if (w->prev) w->prev->next = w->next; else p->first = w->next;
    if (w->next) w->next->prev = w->prev; else p->last = w->prev;
    w->prev = w->next = NULL;
}

static void link_top(WINDOW *p, WINDOW *w)
{
    w->parent = p;
    w->next = NULL;
    w->prev = p->last;
    if (p->last) p->last->next = w; else p->first = w;
    p->last = w;
}

static void link_bottom(WINDOW *p, WINDOW *w)
{
    w->parent = p;
    w->prev = NULL;
    w->next = p->first;
    if (p->first) p->first->prev = w; else p->last = w;
    p->first = w;
}

static WINDOW *toplevel(WINDOW *w)
{
    while (w && w->parent && w->parent != desk) w = w->parent;
    return w;
}

static int find_in(WINDOW *p, WINDOW *w)
{
    WINDOW *c;
    for (c = p->first; c; c = c->next) {
        if (c == w) return 1;
        if (c->first && find_in(c, w)) return 1;
    }
    return 0;
}

int wm_isvalid(WINDOW *w)
{
    if (!w || !desk) return 0;
    if (w == desk) return 1;
    return find_in(desk, w) && !w->dead;
}

static void collect(WINDOW *p, WINDOW **list, int *n, int max)
{
    WINDOW *w;
    for (w = p->first; w; w = w->next) {
        if (*n < max) list[(*n)++] = w;
        if (w->first) collect(w, list, n, max);
    }
}

/* ------------------------------------------------------------ geometry */
static void nc_calc(WINDOW *w, NC *n)
{
    int f = 0, y, x;
    RECT *r = &w->r;
    memset(n, 0, sizeof(NC));
    if (w->style & WS_THICK) f = M_FRAME;
    else if (w->style & WS_DLGFRAME) f = M_DLGFRAME;
    else if (w->style & WS_BORDER) f = 1;
    n->f = f;
    y = r->t + f;
    if (w->style & WS_CAPTION) {
        r_set(&n->cap, r->l + f, y, r->r - r->l - 2 * f, 18);
        if (w->style & WS_SYSMENU) r_set(&n->sys, n->cap.l, y, 18, 18);
        x = n->cap.r;
        if (w->style & WS_MAXBOX) { r_set(&n->maxb, x - 18, y, 18, 18); x -= 19; }
        if (w->style & WS_MINBOX) { r_set(&n->minb, x - 18, y, 18, 18); x -= 19; }
        y += 19;
    }
    if (w->menu) { r_set(&n->menu, r->l + f, y, r->r - r->l - 2 * f, 18); y += 19; }
    n->ir.l = r->l + f; n->ir.t = y; n->ir.r = r->r - f; n->ir.b = r->b - f;
    if (n->ir.b < n->ir.t) n->ir.b = n->ir.t;
    if (n->ir.r < n->ir.l) n->ir.r = n->ir.l;
    n->client = n->ir;
    if (w->style & WS_VSCROLL) {
        n->client.r -= 16;
        n->vsr.l = n->ir.r - 16; n->vsr.r = n->ir.r + 1;
        n->vsr.t = n->ir.t - 1;
        n->vsr.b = (w->style & WS_HSCROLL) ? n->ir.b - 15 : n->ir.b + 1;
    }
    if (w->style & WS_HSCROLL) {
        n->client.b -= 16;
        n->hsr.t = n->ir.b - 16; n->hsr.b = n->ir.b + 1;
        n->hsr.l = n->ir.l - 1;
        n->hsr.r = (w->style & WS_VSCROLL) ? n->ir.r - 15 : n->ir.r + 1;
    }
    if (n->client.r < n->client.l) n->client.r = n->client.l;
    if (n->client.b < n->client.t) n->client.b = n->client.t;
}

void wm_client(WINDOW *w, RECT *out)
{
    NC n;
    if (w == desk) { r_set(out, 0, 0, SCR_W, SCR_H); return; }
    nc_calc(w, &n);
    *out = n.client;
}

int wm_cw(WINDOW *w) { RECT r; wm_client(w, &r); return r.r - r.l; }
int wm_ch(WINDOW *w) { RECT r; wm_client(w, &r); return r.b - r.t; }

int wm_nc_menu(WINDOW *w, RECT *bar)
{
    NC n;
    nc_calc(w, &n);
    *bar = n.menu;
    return w->menu != NULL;
}

static void area_of(WINDOW *p, RECT *a)
{
    wm_client(p, a);
}

static void icon_cell(WINDOW *w, RECT *r)
{
    r_set(r, w->iconx - 22, w->icony - 1, M_ICONW, M_ICONH - 2);
}

static void icon_slot(WINDOW *w)
{
    RECT a;
    WINDOW *o;
    int i, j, cols, x, y, used, sp = cfg_icon_spacing;
    area_of(w->parent, &a);
    cols = (a.r - a.l) / sp;
    if (cols < 1) cols = 1;
    for (j = 0; j < 8; j++)
        for (i = 0; i < cols; i++) {
            x = a.l + i * sp + (sp - 32) / 2;
            y = a.b - (j + 1) * M_ICONH + 2;
            used = 0;
            for (o = w->parent->first; o; o = o->next)
                if (o != w && o->state == WST_MIN && abs(o->iconx - x) < 20 && abs(o->icony - y) < 20) used = 1;
            if (!used) { w->iconx = x; w->icony = y; w->iconset = 1; return; }
        }
    w->iconx = a.l + (sp - 32) / 2;
    w->icony = a.b - M_ICONH + 2;
    w->iconset = 1;
}

/* ------------------------------------------------------------ dirty rectangles */
void wm_dirty(RECT *r)
{
    RECT a, scr;
    int i;
    r_set(&scr, 0, 0, SCR_W, SCR_H);
    if (!r_inter(&a, r, &scr)) return;
    for (i = 0; i < ndirty; i++) {
        if (r_contains(&dirty[i], &a)) return;
        if (r_contains(&a, &dirty[i])) { dirty[i] = a; return; }
    }
    if (ndirty < MAXDIRTY) { dirty[ndirty++] = a; return; }
    for (i = 1; i < ndirty; i++) r_union(&dirty[0], &dirty[0], &dirty[i]);
    r_union(&dirty[0], &dirty[0], &a);
    ndirty = 1;
}

void wm_repaint_all(void)
{
    RECT r;
    r_set(&r, 0, 0, SCR_W, SCR_H);
    wm_dirty(&r);
}

void wm_invalidate(WINDOW *w)
{
    RECT r, pc;
    if (!w || w->dead) return;
    if (w == desk) { wm_repaint_all(); return; }
    if (w->state == WST_MIN) icon_cell(w, &r); else r = w->r;
    if (w->parent && w->parent != desk) {
        wm_client(w->parent, &pc);
        if (!r_inter(&r, &r, &pc)) return;
    }
    wm_dirty(&r);
}

void wm_invalrect(WINDOW *w, int x, int y, int ww, int hh)
{
    RECT r, c;
    if (!w || w->dead || w->state == WST_MIN) return;
    wm_client(w, &c);
    r_set(&r, c.l + x, c.t + y, ww, hh);
    if (!r_inter(&r, &r, &c)) return;
    if (w->parent && w->parent != desk) {
        wm_client(w->parent, &c);
        if (!r_inter(&r, &r, &c)) return;
    }
    wm_dirty(&r);
}

static void frame_dirty(RECT *r, int t)
{
    RECT s;
    r_set(&s, r->l, r->t, r->r - r->l, t); wm_dirty(&s);
    r_set(&s, r->l, r->b - t, r->r - r->l, t); wm_dirty(&s);
    r_set(&s, r->l, r->t, t, r->b - r->t); wm_dirty(&s);
    r_set(&s, r->r - t, r->t, t, r->b - r->t); wm_dirty(&s);
}

/* ------------------------------------------------------------ painting */
static int bgcol(int bg)
{
    if (bg == BG_WINDOW) return SYSC(SC_WINDOW);
    if (bg == BG_FACE) return SYSC(SC_BTNFACE);
    if (bg == BG_WORK) return SYSC(SC_APPWORKSPACE);
    return bg;
}

static int frame_active(WINDOW *w)
{
    if (w->style & WS_MDICHILD) return w->parent == active && w->parent->mdiact == w;
    return w == active;
}

static int is_dark(int c) { return c <= 6 || c == 8; }

static void draw_sysbox(RECT *s, int mdi)
{
    int x = s->l, y = s->t;
    g_fill(x, y, 18, 18, SYSC(SC_BTNFACE));
    if (!mdi) {
        g_rect(x + 2, y + 7, 13, 3, C_BLACK);
        g_hline(x + 3, y + 8, 11, C_WHITE);
        g_vline(x + 15, y + 8, 2, SYSC(SC_BTNSHADOW));
        g_hline(x + 3, y + 10, 13, SYSC(SC_BTNSHADOW));
    } else {
        g_rect(x + 4, y + 7, 9, 3, C_BLACK);
        g_hline(x + 5, y + 8, 7, C_WHITE);
        g_vline(x + 13, y + 8, 2, SYSC(SC_BTNSHADOW));
        g_hline(x + 5, y + 10, 9, SYSC(SC_BTNSHADOW));
    }
}

static void draw_capbtn(RECT *b, int kind, int pressed)
{
    int x = b->l, y = b->t, o, cx, i;
    int sh = SYSC(SC_BTNSHADOW), hi = SYSC(SC_BTNHIGHLIGHT);
    g_fill(x, y, 18, 18, SYSC(SC_BTNFACE));
    if (!pressed) {
        g_hline(x, y, 17, hi); g_vline(x, y, 17, hi);
        g_hline(x, y + 17, 18, sh); g_hline(x + 1, y + 16, 17, sh);
        g_vline(x + 17, y, 18, sh); g_vline(x + 16, y + 1, 17, sh);
        o = 0;
    } else {
        g_hline(x, y, 18, sh); g_vline(x, y, 18, sh);
        o = 1;
    }
    cx = x + 8 + o;
    if (kind == 0) for (i = 0; i < 4; i++) g_hline(cx - 3 + i, y + 7 + i + o, 7 - 2 * i, C_BLACK);
    else if (kind == 1) for (i = 0; i < 4; i++) g_hline(cx - i, y + 6 + i + o, 2 * i + 1, C_BLACK);
    else {
        for (i = 0; i < 4; i++) g_hline(cx - i, y + 2 + i + o, 2 * i + 1, C_BLACK);
        for (i = 0; i < 4; i++) g_hline(cx - 3 + i, y + 9 + i + o, 7 - 2 * i, C_BLACK);
    }
}

static void paint_nc(WINDOW *w)
{
    NC n;
    int act, f, x, y, W, H, bc, cc, tc, fc, tl, tr, tw, tx, i;
    GSTATE gs;
    nc_calc(w, &n);
    act = frame_active(w);
    f = n.f;
    x = w->r.l; y = w->r.t; W = w->r.r - x; H = w->r.b - y;
    fc = SYSC(SC_WINDOWFRAME);
    if (f == M_FRAME) {
        bc = SYSC(act ? SC_ACTIVEBORDER : SC_INACTIVEBORDER);
        g_rect(x, y, W, H, fc);
        g_rect(x + 1, y + 1, W - 2, H - 2, bc);
        g_rect(x + 2, y + 2, W - 4, H - 4, bc);
        g_rect(x + 3, y + 3, W - 6, H - 6, fc);
        if (w->state != WST_MAX) {
            g_vline(x + 22, y + 1, 2, fc); g_vline(x + W - 23, y + 1, 2, fc);
            g_vline(x + 22, y + H - 3, 2, fc); g_vline(x + W - 23, y + H - 3, 2, fc);
            g_hline(x + 1, y + 22, 2, fc); g_hline(x + W - 3, y + 22, 2, fc);
            g_hline(x + 1, y + H - 23, 2, fc); g_hline(x + W - 3, y + H - 23, 2, fc);
        }
    } else if (f == M_DLGFRAME) {
        bc = act ? SYSC(SC_ACTIVECAPTION) : SYSC(SC_INACTIVEBORDER);
        g_rect(x, y, W, H, fc);
        for (i = 1; i <= 3; i++) g_rect(x + i, y + i, W - 2 * i, H - 2 * i, bc);
        g_rect(x + 4, y + 4, W - 8, H - 8, fc);
    } else if (f == 1) g_rect(x, y, W, H, fc);

    if (w->style & WS_CAPTION) {
        cc = SYSC(act ? SC_ACTIVECAPTION : SC_INACTIVECAPTION);
        tc = SYSC(act ? SC_CAPTIONTEXT : SC_INACTIVECAPTIONTEXT);
        g_fill(n.cap.l, n.cap.t, n.cap.r - n.cap.l, 18, cc);
        g_hline(n.cap.l, n.cap.b, n.cap.r - n.cap.l, fc);
        tl = n.cap.l; tr = n.cap.r;
        if (w->style & WS_SYSMENU) {
            draw_sysbox(&n.sys, (w->style & WS_MDICHILD) != 0);
            g_vline(n.sys.r, n.cap.t, 18, fc);
            tl = n.sys.r + 1;
        }
        if (w->style & WS_MAXBOX) {
            draw_capbtn(&n.maxb, w->state == WST_MAX ? 2 : 1, press_w == w && press_ht == HT_MAX);
            g_vline(n.maxb.l - 1, n.cap.t, 18, fc);
            tr = n.maxb.l - 1;
        }
        if (w->style & WS_MINBOX) {
            draw_capbtn(&n.minb, 0, press_w == w && press_ht == HT_MIN);
            g_vline(n.minb.l - 1, n.cap.t, 18, fc);
            tr = n.minb.l - 1;
        }
        tw = t_width(FNT_SYSTEM, w->title);
        tx = tl + (tr - tl - tw) / 2;
        if (tx < tl + 3) tx = tl + 3;
        g_save(&gs);
        g_cliprel(tl, n.cap.t, tr - tl, 18);
        g_text(tx, n.cap.t + 1, w->title, FNT_SYSTEM, tc);
        g_restore(&gs);
    }
    if (w->menu) {
        g_fill(n.menu.l, n.menu.t, n.menu.r - n.menu.l, 18, SYSC(SC_MENU));
        menu_paintbar(w, &n.menu, menu_barsel(w));
        g_hline(n.menu.l, n.menu.b, n.menu.r - n.menu.l, fc);
    }
    if (w->style & WS_VSCROLL)
        sb_paint(n.vsr.l, n.vsr.t, n.vsr.b - n.vsr.t, 1, &w->vs, (sb_press_w == w && sb_press_vert == 1) ? sb_cur_part : 0);
    if (w->style & WS_HSCROLL)
        sb_paint(n.hsr.l, n.hsr.t, n.hsr.r - n.hsr.l, 0, &w->hs, (sb_press_w == w && sb_press_vert == 0) ? sb_cur_part : 0);
    if ((w->style & WS_VSCROLL) && (w->style & WS_HSCROLL))
        g_fill(n.ir.r - 15, n.ir.b - 15, 15, 15, SYSC(SC_BTNFACE));
}

void wm_paint_win_icon(WINDOW *w, int x, int y)
{
    GSTATE gs;
    g_save(&gs);
    g_ox += x; g_oy += y;
    g_cliprel(0, 0, 32, 32);
    wm_send(w, WM_PAINTICON, 0, 0);
    g_restore(&gs);
}

static void paint_icon(WINDOW *w, int bgc)
{
    int act, tw, lw, x, n, h, i, last, tc;
    const char *t = w->title;
    act = (w->style & WS_MDICHILD) ? (w->parent->mdiact == w) : (w == active);
    wm_paint_win_icon(w, w->iconx, w->icony);
    tw = t_width(FNT_SANS, t);
    h = t_height(FNT_SANS);
    tc = is_dark(bgc) ? C_WHITE : C_BLACK;
    if (act) tc = SYSC(SC_HIGHLIGHTTEXT);
    if (tw <= M_ICONW - 4) {
        lw = tw + 4;
        x = w->iconx + 16 - lw / 2;
        if (act) g_fill(x, w->icony + 33, lw, h + 1, SYSC(SC_HIGHLIGHT));
        g_text(x + 2, w->icony + 33, t, FNT_SANS, tc);
        return;
    }
    n = 0; last = -1; lw = 0;
    while (t[n]) {
        lw += t_charw(FNT_SANS, (unsigned char)t[n]);
        if (t[n] == ' ') last = n;
        if (lw > M_ICONW - 4) break;
        n++;
    }
    if (last > 0) n = last;
    lw = M_ICONW - 2;
    x = w->iconx + 16 - lw / 2;
    if (act) g_fill(x, w->icony + 33, lw, 2 * h + 1, SYSC(SC_HIGHLIGHT));
    tw = t_widthn(FNT_SANS, t, n);
    g_textn(w->iconx + 16 - tw / 2, w->icony + 33, t, n, FNT_SANS, tc);
    t += n;
    while (*t == ' ') t++;
    i = strlen(t);
    while (i > 0 && t_widthn(FNT_SANS, t, i) > M_ICONW - 4) i--;
    tw = t_widthn(FNT_SANS, t, i);
    g_textn(w->iconx + 16 - tw / 2, w->icony + 33 + h, t, i, FNT_SANS, tc);
}

static void paint_window(WINDOW *w, RECT *clip)
{
    RECT c, cl, c2, ic;
    NC n;
    WINDOW *ch;
    int bg;
    if (!r_inter(&c, &w->r, clip)) return;
    g_tgt = NULL; g_ox = g_oy = 0; g_clip = c;
    paint_nc(w);
    nc_calc(w, &n);
    cl = n.client;
    if (!r_inter(&c2, &cl, &c)) return;
    g_tgt = NULL; g_ox = cl.l; g_oy = cl.t; g_clip = c2;
    bg = bgcol(w->bg);
    if (bg >= 0) g_fill(0, 0, cl.r - cl.l, cl.b - cl.t, bg);
    w->busy++;
    w->proc(w, WM_PAINT, 0, 0);
    w->busy--;
    g_tgt = NULL; g_ox = cl.l; g_oy = cl.t; g_clip = c2;
    ctl_paintall(w);
    g_tgt = NULL; g_ox = cl.l; g_oy = cl.t; g_clip = c2;
    if (w->caretvis && caret_phase && frame_active(w) && w->careth > 0)
        g_invert(w->caretx, w->carety, 1, w->careth);
    if (w->style & WS_MDIPARENT) {
        for (ch = w->first; ch; ch = ch->next) {
            if (ch->state != WST_MIN || ch->dead) continue;
            icon_cell(ch, &ic);
            if (!r_inter(&ic, &ic, &c2)) continue;
            g_tgt = NULL; g_ox = g_oy = 0; g_clip = ic;
            paint_icon(ch, SYSC(SC_APPWORKSPACE));
        }
        for (ch = w->first; ch; ch = ch->next)
            if (ch->state != WST_MIN && !ch->dead) paint_window(ch, &c2);
    }
}

static void paint_band(RECT *b)
{
    WINDOW *w, *start = NULL;
    RECT ic;
    int i;
    for (w = desk->last; w; w = w->prev)
        if (w->state != WST_MIN && r_contains(&w->r, b)) { start = w; break; }
    if (!start) {
        g_tgt = NULL; g_ox = g_oy = 0; g_clip = *b;
        desk_paint(b);
        for (w = desk->first; w; w = w->next) {
            if (w->state != WST_MIN || w->dead) continue;
            icon_cell(w, &ic);
            if (!r_inter(&ic, &ic, b)) continue;
            g_tgt = NULL; g_ox = g_oy = 0; g_clip = ic;
            paint_icon(w, SYSC(SC_DESKTOP));
        }
        start = desk->first;
    }
    for (w = start; w; w = w->next)
        if (w->state != WST_MIN && !w->dead) paint_window(w, b);
    for (i = 0; i < novl; i++) {
        if (!r_inter(&ic, &ovl[i].r, b)) continue;
        g_tgt = NULL; g_ox = g_oy = 0; g_clip = ic;
        ovl[i].paint(ovl[i].ctx);
    }
}

static void overlay_band(RECT *b)
{
    if (drag_on) {
        g_clip = *b;
        g_xorframe(drag_r.l, drag_r.t, drag_r.r - drag_r.l, drag_r.b - drag_r.t, drag_t);
    }
    if (!cur_hide) { g_clip = *b; cur_draw(); }
}

static void flush_dirty(void)
{
    RECT list[MAXDIRTY], t;
    int n, i, j, merged;
    if (!ndirty) return;
    do {
        merged = 0;
        for (i = 0; i < ndirty && !merged; i++)
            for (j = i + 1; j < ndirty; j++)
                if (r_inter(&t, &dirty[i], &dirty[j])) {
                    r_union(&dirty[i], &dirty[i], &dirty[j]);
                    dirty[j] = dirty[--ndirty];
                    merged = 1;
                    break;
                }
    } while (merged);
    n = ndirty;
    for (i = 0; i < n; i++) list[i] = dirty[i];
    ndirty = 0;
    for (i = 0; i < n; i++) g_compose(&list[i], paint_band, overlay_band);
}

void wm_overlay(RECT *r, void (*paint)(void *), void *ctx)
{
    int i;
    for (i = 0; i < novl; i++)
        if (ovl[i].ctx == ctx) {
            wm_dirty(&ovl[i].r);
            if (!r) { ovl[i] = ovl[--novl]; return; }
            ovl[i].r = *r; ovl[i].paint = paint;
            wm_dirty(r);
            return;
        }
    if (!r || novl >= 8) return;
    ovl[novl].r = *r; ovl[novl].paint = paint; ovl[novl].ctx = ctx;
    novl++;
    wm_dirty(r);
}

/* ------------------------------------------------------------ window lifetime */
long wm_send(WINDOW *w, int msg, int a, long b)
{
    long r;
    if (!w || w->dead || !w->proc) return 0;
    w->busy++;
    r = w->proc(w, msg, a, b);
    w->busy--;
    return r;
}

long wm_defproc(WINDOW *w, int msg, int a, long b)
{
    (void)a; (void)b;
    switch (msg) {
    case WM_CLOSE: wm_destroy(w); return 1;
    case WM_PAINTICON:
        if (w->icon) g_image(w->icon, 0, 0);
        return 1;
    case WM_QUERYEND: return 1;
    }
    return 0;
}

WINDOW *wm_create(const char *title, int x, int y, int w, int h,
                  unsigned style, WNDPROC proc, void *data, WINDOW *parent)
{
    WINDOW *n;
    RECT a;
    int k;
    n = (WINDOW *)calloc(1, sizeof(WINDOW));
    if (!n) return NULL;
    if (!parent) parent = desk;
    if (parent != desk) style |= WS_MDICHILD;
    area_of(parent, &a);
    if (w == CW_DEFAULT) w = (a.r - a.l) * 2 / 3;
    if (h == CW_DEFAULT) h = (a.b - a.t) * 2 / 3;
    if (x == CW_DEFAULT || y == CW_DEFAULT) {
        k = create_count++ % 8;
        x = 16 + k * 22;
        y = 16 + k * 22;
        if (parent != desk) { x = 4 + k * 20; y = 4 + k * 20; }
    }
    x += a.l; y += a.t;
    if (x + w > a.r && parent == desk) x = a.r - w;
    if (y + h > a.b && parent == desk) y = a.b - h;
    if (x < a.l && parent == desk) x = a.l;
    if (y < a.t && parent == desk) y = a.t;
    r_set(&n->r, x, y, w, h);
    n->rnorm = n->r;
    str_ncpy(n->title, title ? title : "", sizeof(n->title));
    n->style = style;
    n->proc = proc ? proc : wm_defproc;
    n->data = data;
    n->bg = BG_WINDOW;
    n->minw = 112;
    n->minh = 2 * M_FRAME + M_CAPTION + 8;
    n->icon = icon_get("APP");
    n->vs.max = 0; n->vs.page = 1;
    n->hs.max = 0; n->hs.page = 1;
    n->cursor = CUR_ARROW;
    n->tperiod = 0;
    link_top(parent, n);
    n->busy++;
    n->proc(n, WM_CREATE, 0, 0);
    n->busy--;
    if (n->dead) return NULL;
    if (n->menu) n->minh += M_MENU;
    wm_invalidate(n);
    if (!(style & WS_POPUP)) wm_activate(n);
    return n;
}

static WINDOW *find_modal(WINDOW *top)
{
    WINDOW *o;
    for (o = desk->last; o; o = o->prev)
        if (o->owner == top && o->modal && !o->dead) return o;
    return NULL;
}

static void raise_w(WINDOW *w)
{
    WINDOW *p = w->parent;
    if (!p || p->last == w) return;
    unlink_w(w);
    link_top(p, w);
    wm_invalidate(w);
}

static void mdi_activate(WINDOW *c)
{
    WINDOW *p = c->parent, *old = p->mdiact;
    raise_w(c);
    p->mdiact = c;
    if (old != c) {
        if (old && !old->dead) wm_invalidate(old);
        wm_invalidate(c);
        wm_send(p, WM_MDIACTIVATE, 1, (long)(void far *)c);
    }
}

void wm_activate(WINDOW *w)
{
    WINDOW *top, *old, *m, *own[16], *o;
    int n = 0, i;
    if (!w || w == desk || w->dead) return;
    if (w->style & WS_MDICHILD) mdi_activate(w);
    top = toplevel(w);
    while ((m = find_modal(top)) != NULL && m != top) { raise_w(top); top = m; }
    if (top->owner && !top->owner->dead) raise_w(top->owner);
    raise_w(top);
    for (o = desk->first; o; o = o->next)
        if (o->owner == top && !o->dead && n < 16) own[n++] = o;
    for (i = 0; i < n; i++) raise_w(own[i]);
    old = active;
    if (old == top) return;
    active = top;
    if (old && !old->dead) { wm_send(old, WM_ACTIVATE, 0, 0); wm_invalidate(old); }
    wm_send(top, WM_ACTIVATE, 1, 0);
    wm_invalidate(top);
}

static WINDOW *next_active(WINDOW *skip)
{
    WINDOW *o;
    for (o = desk->last; o; o = o->prev)
        if (o != skip && !o->dead && o->state != WST_MIN && !(o->style & WS_POPUP)) return o;
    for (o = desk->last; o; o = o->prev)
        if (o != skip && !o->dead && !(o->style & WS_POPUP)) return o;
    return NULL;
}

void wm_destroy(WINDOW *w)
{
    WINDOW *o, *p, *own[16];
    int n = 0, i;
    if (!w || w == desk || w->dead) return;
    for (o = desk->first; o; o = o->next)
        if (o->owner == w && !o->dead && n < 16) own[n++] = o;
    for (i = 0; i < n; i++) wm_destroy(own[i]);
    while (w->first) wm_destroy(w->first);
    w->busy++;
    w->proc(w, WM_DESTROY, 0, 0);
    w->busy--;
    wm_invalidate(w);
    w->dead = 1;
    if (capture == w) capture = NULL;
    if (press_w == w) press_w = NULL;
    if (sb_press_w == w) sb_press_w = NULL;
    p = w->parent;
    unlink_w(w);
    w->parent = p;
    if (w->modal && w->owner && wm_isvalid(w->owner) && w->owner->disabled > 0) w->owner->disabled--;
    ctl_freeall(w);
    if (p && p != desk && p->mdiact == w) {
        p->mdiact = NULL;
        for (o = p->last; o; o = o->prev) if (!o->dead) { p->mdiact = o; wm_invalidate(o); break; }
    }
    if (active == w) {
        active = NULL;
        if (w->owner && wm_isvalid(w->owner)) wm_activate(w->owner);
        else { o = next_active(w); if (o) wm_activate(o); }
    }
    if (ngrave < MAXGRAVE) grave[ngrave++] = w;
}

static void free_grave(void)
{
    int i, j = 0;
    for (i = 0; i < ngrave; i++) {
        if (grave[i]->busy > 0 || grave[i]->hold > 0) { grave[j++] = grave[i]; continue; }
        free(grave[i]);
    }
    ngrave = j;
}

void wm_settitle(WINDOW *w, const char *t)
{
    if (!w || w->dead) return;
    if (!strcmp(w->title, t)) return;
    str_ncpy(w->title, t, sizeof(w->title));
    wm_invalidate(w);
}

static void shift_children(WINDOW *p, int dx, int dy)
{
    WINDOW *c;
    for (c = p->first; c; c = c->next) {
        r_off(&c->r, dx, dy);
        r_off(&c->rnorm, dx, dy);
        c->iconx += dx; c->icony += dy;
        if (c->first) shift_children(c, dx, dy);
    }
}

void wm_setrect(WINDOW *w, int x, int y, int ww, int hh)
{
    int dx, dy, resized;
    if (!w || w->dead) return;
    if (ww < 1) ww = 1;
    if (hh < 1) hh = 1;
    dx = x - w->r.l; dy = y - w->r.t;
    resized = (ww != w->r.r - w->r.l) || (hh != w->r.b - w->r.t);
    if (!dx && !dy && !resized) return;
    wm_invalidate(w);
    if (dx || dy) shift_children(w, dx, dy);
    r_set(&w->r, x, y, ww, hh);
    if (w->state == WST_NORMAL) w->rnorm = w->r;
    if (resized) wm_send(w, WM_SIZE, wm_cw(w), wm_ch(w));
    if (dx || dy) wm_send(w, WM_MOVE, 0, 0);
    if (resized) refit_mdi(w);
    wm_invalidate(w);
}

void wm_sizeclient(WINDOW *w, int cw, int ch)
{
    RECT c, save = w->r;
    int fw, fh;
    /* measure the frame on a large rectangle: a tiny window clamps its client to zero */
    r_set(&w->r, 0, 0, 1000, 1000);
    wm_client(w, &c);
    fw = 1000 - (c.r - c.l);
    fh = 1000 - (c.b - c.t);
    w->r = save;
    wm_setrect(w, w->r.l, w->r.t, cw + fw, ch + fh);
}

void wm_minimize(WINDOW *w)
{
    WINDOW *o;
    if (!w || w->dead || w->state == WST_MIN) return;
    if (w->state == WST_NORMAL) w->rnorm = w->r;
    wm_invalidate(w);
    w->prevstate = w->state;
    w->state = WST_MIN;
    if (!w->iconset) icon_slot(w);
    else {
        RECT a;
        area_of(w->parent, &a);
        if (w->iconx < a.l || w->icony < a.t || w->iconx > a.r - 32 || w->icony > a.b - 32) icon_slot(w);
        else {
            for (o = w->parent->first; o; o = o->next)
                if (o != w && o->state == WST_MIN && abs(o->iconx - w->iconx) < 20 && abs(o->icony - w->icony) < 20) { icon_slot(w); break; }
        }
    }
    wm_invalidate(w);
    wm_send(w, WM_SIZE, 0, 0);
    if (w->parent == desk && active == w) {
        o = next_active(w);
        if (o && o->state != WST_MIN) wm_activate(o);
    }
}

static void refit_mdi(WINDOW *w)
{
    WINDOW *c;
    RECT a;
    if (!(w->style & WS_MDIPARENT)) return;
    wm_client(w, &a);
    for (c = w->first; c; c = c->next) {
        if (c->dead) continue;
        if (c->state == WST_MAX) {
            r_set(&c->r, a.l - M_FRAME, a.t - M_FRAME, a.r - a.l + 2 * M_FRAME, a.b - a.t + 2 * M_FRAME);
            wm_send(c, WM_SIZE, wm_cw(c), wm_ch(c));
        }
    }
    wm_arrange_icons(w);
}

static void move_to(WINDOW *w, RECT *nr)
{
    int dx = nr->l - w->r.l, dy = nr->t - w->r.t;
    if (w->first && (dx || dy)) shift_children(w, dx, dy);
    w->r = *nr;
}

void wm_maximize(WINDOW *w)
{
    RECT a, nr;
    int f;
    if (!w || w->dead || w->state == WST_MAX) return;
    if (w->state == WST_NORMAL) w->rnorm = w->r;
    wm_invalidate(w);
    f = (w->style & WS_THICK) ? M_FRAME : (w->style & WS_DLGFRAME) ? M_DLGFRAME : (w->style & WS_BORDER) ? 1 : 0;
    area_of(w->parent, &a);
    nr.l = a.l - f; nr.t = a.t - f; nr.r = a.r + f; nr.b = a.b + f;
    move_to(w, &nr);
    w->state = WST_MAX;
    wm_send(w, WM_SIZE, wm_cw(w), wm_ch(w));
    refit_mdi(w);
    wm_invalidate(w);
    wm_activate(w);
}

void wm_restore(WINDOW *w)
{
    if (!w || w->dead) return;
    if (w->state == WST_MIN) {
        wm_invalidate(w);
        w->state = (w->prevstate == WST_MAX) ? WST_MAX : WST_NORMAL;
        wm_send(w, WM_SIZE, wm_cw(w), wm_ch(w));
        refit_mdi(w);
        wm_invalidate(w);
        wm_activate(w);
        return;
    }
    if (w->state == WST_NORMAL) return;
    wm_invalidate(w);
    move_to(w, &w->rnorm);
    w->state = WST_NORMAL;
    wm_send(w, WM_SIZE, wm_cw(w), wm_ch(w));
    refit_mdi(w);
    wm_invalidate(w);
    wm_activate(w);
}

void wm_arrange_icons(WINDOW *p)
{
    WINDOW *c;
    if (!p) p = desk;
    for (c = p->first; c; c = c->next) if (c->state == WST_MIN) { wm_invalidate(c); c->iconx = -9999; c->icony = -9999; }
    for (c = p->first; c; c = c->next) if (c->state == WST_MIN) { icon_slot(c); wm_invalidate(c); }
}

static int tileable(WINDOW *c)
{
    return !c->dead && c->state != WST_MIN && !(c->style & WS_POPUP) && !c->modal &&
           (c->style & WS_THICK);
}

void wm_cascade(WINDOW *p)
{
    WINDOW *c, *list[32];
    RECT a;
    int n = 0, i, w, h;
    if (!p) p = desk;
    area_of(p, &a);
    for (c = p->first; c && n < 32; c = c->next) if (tileable(c)) list[n++] = c;
    if (!n) return;
    w = (a.r - a.l) * 3 / 4; h = (a.b - a.t) * 3 / 4;
    for (i = 0; i < n; i++) {
        if (list[i]->state == WST_MAX) { list[i]->state = WST_NORMAL; }
        wm_setrect(list[i], a.l + i * 21, a.t + i * 21, w, h);
        list[i]->rnorm = list[i]->r;
    }
    wm_activate(list[n - 1]);
}

void wm_tile(WINDOW *p, int vert)
{
    WINDOW *c, *list[32];
    RECT a;
    int n = 0, i, cols, rows, cw, ch, k, cr, hasicons = 0;
    if (!p) p = desk;
    area_of(p, &a);
    for (c = p->first; c; c = c->next) if (c->state == WST_MIN && !c->dead) hasicons = 1;
    if (hasicons) a.b -= M_ICONH;
    for (c = p->last; c && n < 32; c = c->prev) if (tileable(c)) list[n++] = c;
    if (!n) return;
    cols = 1;
    while (cols * cols < n) cols++;
    if (vert) { rows = (n + cols - 1) / cols; }
    else { rows = cols; cols = (n + rows - 1) / rows; }
    k = 0;
    if (!vert) {
        rows = (n + cols - 1) / cols;
        { int t = rows; rows = cols; cols = t; }
        rows = (n + cols - 1) / cols;
    }
    ch = (a.b - a.t) / rows;
    for (cr = 0; cr < rows; cr++) {
        int inrow = (cr == rows - 1) ? n - k : cols;
        if (inrow > cols) inrow = cols;
        cw = (a.r - a.l) / (inrow ? inrow : 1);
        for (i = 0; i < inrow && k < n; i++, k++) {
            if (list[k]->state == WST_MAX) list[k]->state = WST_NORMAL;
            wm_setrect(list[k], a.l + i * cw, a.t + cr * ch, cw, ch);
            list[k]->rnorm = list[k]->r;
        }
    }
}

WINDOW *wm_find_app(const char *app)
{
    WINDOW *w;
    for (w = desk->first; w; w = w->next)
        if (!w->dead && !str_icmp(w->app, app)) return w;
    return NULL;
}

void wm_toplevel_list(WINDOW **list, int *n, int max)
{
    WINDOW *w;
    *n = 0;
    for (w = desk->last; w && *n < max; w = w->prev)
        if (!w->dead && !(w->style & WS_POPUP) && w->title[0]) list[(*n)++] = w;
}

/* ------------------------------------------------------------ timers / caret / cursor */
void wm_settimer(WINDOW *w, long ms)
{
    if (!w) return;
    w->tperiod = ms;
    w->tnext = tick_ms() + ms;
}

static void caret_dirty(WINDOW *w)
{
    if (w->careth > 0) wm_invalrect(w, w->caretx, w->carety, 1, w->careth);
}

void wm_setcaret(WINDOW *w, int x, int y, int h)
{
    if (!w) return;
    if (w->caretvis && w->caretx == x && w->carety == y && w->careth == h) return;
    if (w->caretvis) caret_dirty(w);
    w->caretx = x; w->carety = y; w->careth = h; w->caretvis = 1;
    caret_phase = 1;
    caret_next = tick_ms() + cfg_blink;
    caret_dirty(w);
}

void wm_hidecaret(WINDOW *w)
{
    if (!w || !w->caretvis) return;
    caret_dirty(w);
    w->caretvis = 0;
}

void wm_capture(WINDOW *w) { capture = w; }

void wm_setcursor(int c) { forced_cursor = c; }

void wm_hide_cursor(int hide)
{
    RECT r;
    cur_hide = hide;
    cur_rect(&r);
    wm_dirty(&r);
}

static int hit_nc(WINDOW *w, int x, int y)
{
    NC n;
    int f;
    nc_calc(w, &n);
    if (r_in(&n.client, x, y)) return HT_CLIENT;
    if (r_in(&n.sys, x, y)) return HT_SYSMENU;
    if (r_in(&n.minb, x, y)) return HT_MIN;
    if (r_in(&n.maxb, x, y)) return HT_MAX;
    if (r_in(&n.cap, x, y)) return HT_CAPTION;
    if (w->menu && r_in(&n.menu, x, y)) return HT_MENU;
    if ((w->style & WS_VSCROLL) && r_in(&n.vsr, x, y)) return HT_VSCROLL;
    if ((w->style & WS_HSCROLL) && r_in(&n.hsr, x, y)) return HT_HSCROLL;
    if (r_in(&n.ir, x, y)) return HT_CLIENT;
    f = n.f;
    if ((w->style & WS_THICK) && w->state == WST_NORMAL) {
        int l = x < w->r.l + f, r = x >= w->r.r - f, t = y < w->r.t + f, b = y >= w->r.b - f;
        int cl = x < w->r.l + 22, cr = x >= w->r.r - 22, ct = y < w->r.t + 22, cb = y >= w->r.b - 22;
        if ((t && cl) || (l && ct)) return HT_TL;
        if ((t && cr) || (r && ct)) return HT_TR;
        if ((b && cl) || (l && cb)) return HT_BL;
        if ((b && cr) || (r && cb)) return HT_BR;
        if (l) return HT_LEFT;
        if (r) return HT_RIGHT;
        if (t) return HT_TOP;
        if (b) return HT_BOTTOM;
    }
    return HT_BORDER;
}

static int in_icon(WINDOW *w, int x, int y)
{
    RECT r;
    r_set(&r, w->iconx - 6, w->icony - 2, 44, 36);
    if (r_in(&r, x, y)) return 1;
    r_set(&r, w->iconx - 20, w->icony + 33, 72, 16);
    return r_in(&r, x, y);
}

static WINDOW *hit_in(WINDOW *w, int x, int y, int *ht)
{
    WINDOW *c;
    RECT cl;
    int h = hit_nc(w, x, y);
    if (h == HT_CLIENT && (w->style & WS_MDIPARENT)) {
        wm_client(w, &cl);
        if (r_in(&cl, x, y)) {
            for (c = w->last; c; c = c->prev)
                if (!c->dead && c->state != WST_MIN && r_in(&c->r, x, y)) return hit_in(c, x, y, ht);
            for (c = w->last; c; c = c->prev)
                if (!c->dead && c->state == WST_MIN && in_icon(c, x, y)) { *ht = HT_ICON; return c; }
        }
    }
    *ht = h;
    return w;
}

static WINDOW *hit(int x, int y, int *ht)
{
    WINDOW *w;
    for (w = desk->last; w; w = w->prev)
        if (!w->dead && w->state != WST_MIN && r_in(&w->r, x, y)) return hit_in(w, x, y, ht);
    for (w = desk->last; w; w = w->prev)
        if (!w->dead && w->state == WST_MIN && in_icon(w, x, y)) { *ht = HT_ICON; return w; }
    *ht = HT_DESKTOP;
    return desk;
}

static int auto_cursor(void)
{
    WINDOW *w;
    CONTROL *c;
    RECT cl;
    int ht;
    if (menu_active()) return CUR_ARROW;
    if (capture && !capture->dead) return capture->cursor;
    w = hit(ms_x, ms_y, &ht);
    switch (ht) {
    case HT_LEFT: case HT_RIGHT: return CUR_SIZEWE;
    case HT_TOP: case HT_BOTTOM: return CUR_SIZENS;
    case HT_TL: case HT_BR: return CUR_SIZENWSE;
    case HT_TR: case HT_BL: return CUR_SIZENESW;
    case HT_CLIENT:
        if (toplevel(w)->disabled) return CUR_ARROW;
        wm_client(w, &cl);
        for (c = w->ctl; c; c = c->next)
            if (!(c->flags & CF_HIDDEN) && r_in(&c->r, ms_x - cl.l, ms_y - cl.t))
                return (c->type == CT_EDIT && !(c->flags & CF_DISABLED)) ? CUR_IBEAM : CUR_ARROW;
        return w->cursor;
    }
    return CUR_ARROW;
}

static void update_cursor(void)
{
    int want;
    RECT r;
    want = forced_cursor >= 0 ? forced_cursor : busy_cursor ? CUR_WAIT : auto_cursor();
    if (want < 0 || want >= CUR_COUNT || !curs[want].p) want = CUR_ARROW;
    if (want == cur_dshape && ms_x == cur_dx && ms_y == cur_dy) return;
    cur_rect(&r); wm_dirty(&r);
    cur_dshape = want; cur_dx = ms_x; cur_dy = ms_y;
    cur_rect(&r); wm_dirty(&r);
}

void wm_busy(int on)
{
    busy_cursor = on;
    update_cursor();
    flush_dirty();
}

static void background(void)
{
    WINDOW *list[96];
    int n = 0, i;
    long now = tick_ms();
    au_poll();
    collect(desk, list, &n, 96);
    for (i = 0; i < n; i++) {
        WINDOW *w = list[i];
        if (w->dead || w->tperiod <= 0) continue;
        if (now >= w->tnext || w->tnext - now > w->tperiod + 1000) {
            w->tnext = now + w->tperiod;
            wm_send(w, WM_TIMER, 0, 0);
        }
    }
    for (i = 0; i < n; i++)
        if (!list[i]->dead && (list[i]->style & WS_IDLE) && (list[i]->state != WST_MIN || (list[i]->style & WS_BGIDLE)))
            wm_send(list[i], WM_IDLE, 0, 0);
    if (now >= caret_next || caret_next - now > 5000) {
        caret_phase ^= 1;
        caret_next = now + cfg_blink;
        for (i = 0; i < n; i++)
            if (!list[i]->dead && list[i]->caretvis && frame_active(list[i])) caret_dirty(list[i]);
    }
    if (cfg_saver && last_input && now - last_input > (long)cfg_saver_min * 60000L && !menu_active()) {
        saver_run();
        last_input = tick_ms();
        wm_repaint_all();
    }
}

static int pump_inner(EVENT *e)
{
    int got = in_poll(e);
    if (got) last_input = tick_ms();
    else if (!last_input) last_input = tick_ms();
    background();
    update_cursor();
    flush_dirty();
    return got;
}

int wm_pump_ev(EVENT *e)
{
    int r;
    wm_pumpdepth++;
    r = pump_inner(e);
    wm_pumpdepth--;
    return r;
}

/* ------------------------------------------------------------ direct drawing (Solitaire finale etc.) */
static WINDOW *dd_w;
static void (*dd_fn)(WINDOW *, void *);
static void *dd_ctx;
static RECT dd_cl, dd_r;

static void dd_paint(RECT *b)
{
    RECT c;
    if (!r_inter(&c, b, &dd_r)) return;
    g_tgt = NULL; g_ox = dd_cl.l; g_oy = dd_cl.t; g_clip = c;
    dd_fn(dd_w, dd_ctx);
}

int wm_unobscured(WINDOW *w)
{
    WINDOW *o;
    RECT t;
    int i;
    if (!w || w->dead || w->parent != desk || w->state == WST_MIN) return 0;
    for (o = w->next; o; o = o->next)
        if (!o->dead && o->state != WST_MIN && r_inter(&t, &o->r, &w->r)) return 0;
    for (i = 0; i < novl; i++) if (r_inter(&t, &ovl[i].r, &w->r)) return 0;
    if (drag_on) return 0;
    return 1;
}

int wm_direct(WINDOW *w, RECT *crect, void (*fn)(WINDOW *, void *), void *ctx)
{
    RECT s;
    if (!wm_unobscured(w)) return 0;
    flush_dirty();
    wm_client(w, &dd_cl);
    s = *crect;
    r_off(&s, dd_cl.l, dd_cl.t);
    if (!r_inter(&s, &s, &dd_cl)) return 1;
    dd_w = w; dd_fn = fn; dd_ctx = ctx; dd_r = s;
    g_readback = 1;
    g_compose(&s, dd_paint, overlay_band);
    g_readback = 0;
    return 1;
}

void wm_beep(void)
{
    if (!cfg_sound) return;
    sound(880);
    delay(60);
    nosound();
}

/* ------------------------------------------------------------ interactive tracking */
static void track_rect(WINDOW *w, int ht, int sx, int sy, int kb)
{
    RECT o = w->r, nr;
    EVENT e;
    NC n;
    int dx = 0, dy = 0, moved = 0, done = 0, cancel = 0, t, mx, my;
    if (w->state != WST_NORMAL) return;
    t = (w->style & WS_THICK) ? 4 : 3;
    nc_calc(w, &n);
    if (kb) {
        if (ht == HT_CAPTION) { sx = (o.l + o.r) / 2; sy = o.t + n.f + 9; }
        else { sx = o.r - 1; sy = o.b - 1; }
        in_warp(sx, sy);
        drag_r = o; drag_t = t; drag_on = 1; frame_dirty(&drag_r, t);
    }
    mx = sx; my = sy;
    while (!done) {
        if (!kb && !(ms_b & 1)) break;
        if (!wm_pump_ev(&e)) continue;
        if (e.type == EV_KEY) {
            if (e.key == K_ESC) { cancel = 1; break; }
            if (e.key == K_ENTER) break;
            if (e.key == K_LEFT) mx -= 8;
            else if (e.key == K_RIGHT) mx += 8;
            else if (e.key == K_UP) my -= 8;
            else if (e.key == K_DOWN) my += 8;
            else continue;
            in_warp(mx, my);
        } else if (e.type == EV_MOVE) { mx = e.x; my = e.y; }
        else if (e.type == EV_LUP) break;
        else if (e.type == EV_LDOWN) { if (kb) break; continue; }
        else continue;
        dx = mx - sx; dy = my - sy;
        nr = o;
        if (ht == HT_CAPTION) r_off(&nr, dx, dy);
        else {
            if (ht == HT_LEFT || ht == HT_TL || ht == HT_BL) nr.l = o.l + dx;
            if (ht == HT_RIGHT || ht == HT_TR || ht == HT_BR) nr.r = o.r + dx;
            if (ht == HT_TOP || ht == HT_TL || ht == HT_TR) nr.t = o.t + dy;
            if (ht == HT_BOTTOM || ht == HT_BL || ht == HT_BR) nr.b = o.b + dy;
            if (nr.r - nr.l < w->minw) { if (nr.l != o.l) nr.l = nr.r - w->minw; else nr.r = nr.l + w->minw; }
            if (nr.b - nr.t < w->minh) { if (nr.t != o.t) nr.t = nr.b - w->minh; else nr.b = nr.t + w->minh; }
        }
        if (drag_on && nr.l == drag_r.l && nr.t == drag_r.t && nr.r == drag_r.r && nr.b == drag_r.b) continue;
        if (drag_on) frame_dirty(&drag_r, t);
        drag_r = nr; drag_t = t; drag_on = 1;
        frame_dirty(&drag_r, t);
        moved = 1;
    }
    if (drag_on) { frame_dirty(&drag_r, t); drag_on = 0; }
    if (moved && !cancel && wm_isvalid(w))
        wm_setrect(w, drag_r.l, drag_r.t, drag_r.r - drag_r.l, drag_r.b - drag_r.t);
}

static void track_capbtn(WINDOW *w, int ht)
{
    NC n;
    RECT br;
    EVENT e;
    int in = 1, i;
    nc_calc(w, &n);
    br = (ht == HT_MIN) ? n.minb : n.maxb;
    press_w = w; press_ht = ht;
    wm_dirty(&br);
    while (ms_b & 1) {
        if (!wm_pump_ev(&e)) continue;
        if (e.type == EV_MOVE) {
            i = r_in(&br, e.x, e.y);
            if (i != in) { in = i; press_w = in ? w : NULL; wm_dirty(&br); }
        } else if (e.type == EV_LUP) break;
    }
    press_w = NULL;
    wm_dirty(&br);
    if (in && wm_isvalid(w)) {
        if (ht == HT_MIN) wm_minimize(w);
        else if (w->state == WST_MAX) wm_restore(w);
        else wm_maximize(w);
    }
}

static void track_icon(WINDOW *w, int x, int y, int dbl)
{
    EVENT e;
    int ox = w->iconx, oy = w->icony, moved = 0, dx, dy;
    if (dbl) { wm_restore(w); return; }
    while (ms_b & 1) {
        if (!wm_pump_ev(&e)) continue;
        if (e.type == EV_LUP) break;
        if (e.type != EV_MOVE) continue;
        dx = e.x - x; dy = e.y - y;
        if (!moved && abs(dx) + abs(dy) > 3) moved = 1;
        if (moved) {
            wm_invalidate(w);
            w->iconx = ox + dx; w->icony = oy + dy;
            wm_invalidate(w);
        }
    }
    if (!moved && wm_isvalid(w)) {
        /* a second click within the double-click time restores, otherwise show the system menu */
        long t0 = tick_ms();
        while (tick_ms() - t0 <= in_dblms) {
            if (!wm_pump_ev(&e)) continue;
            if (e.type == EV_LDOWN || e.type == EV_LDBL) {
                if (in_icon(w, e.x, e.y)) {
                    while (ms_b & 1) if (wm_pump_ev(&e) && e.type == EV_LUP) break;
                    if (wm_isvalid(w)) wm_restore(w);
                }
                return;
            }
            if (e.type == EV_KEY || e.type == EV_RDOWN) return;
        }
        if (wm_isvalid(w)) sysmenu(w, w->iconx - 4, w->icony);
    }
}

/* ------------------------------------------------------------ system menu */
static MENUITEM sys_items[] = {
    {"&Restore", SC_RESTORE, 0, NULL},
    {"&Move", SC_MOVE, 0, NULL},
    {"&Size", SC_SIZE, 0, NULL},
    {"Mi&nimize", SC_MIN, 0, NULL},
    {"Ma&ximize", SC_MAX, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Close\tAlt+F4", SC_CLOSE, 0, NULL},
    {"-", 0, 0, NULL},
    {"S&witch To...\tCtrl+Esc", SC_SWITCH, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM mdi_items[] = {
    {"&Restore", SC_RESTORE, 0, NULL},
    {"&Move", SC_MOVE, 0, NULL},
    {"&Size", SC_SIZE, 0, NULL},
    {"Mi&nimize", SC_MIN, 0, NULL},
    {"Ma&ximize", SC_MAX, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Close\tCtrl+F4", SC_CLOSE, 0, NULL},
    {"-", 0, 0, NULL},
    {"Nex&t\tCtrl+F6", SC_NEXT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM dlg_items[] = {
    {"&Move", SC_MOVE, 0, NULL},
    {"&Close\tAlt+F4", SC_CLOSE, 0, NULL},
    {NULL, 0, 0, NULL}
};

static void set_sysflags(MENUITEM *m, WINDOW *w)
{
    int i;
    for (i = 0; m[i].text; i++) {
        int g = 0;
        switch (m[i].id) {
        case SC_RESTORE: g = (w->state == WST_NORMAL); break;
        case SC_MOVE: g = (w->state != WST_NORMAL); break;
        case SC_SIZE: g = !(w->style & WS_THICK) || w->state != WST_NORMAL; break;
        case SC_MIN: g = !(w->style & WS_MINBOX) || w->state == WST_MIN; break;
        case SC_MAX: g = !(w->style & WS_MAXBOX) || w->state == WST_MAX; break;
        }
        m[i].flags = g ? MF_GRAYED : 0;
    }
}

static void mdi_next(WINDOW *p)
{
    WINDOW *c;
    if (!p || !p->first) return;
    c = p->first;
    while (c && c->dead) c = c->next;
    if (c && c != p->mdiact) {
        WINDOW *cur = p->mdiact;
        wm_activate(c);
        if (cur && !cur->dead) { unlink_w(cur); link_bottom(p, cur); wm_invalidate(cur); }
    }
}

int sysmenu(WINDOW *w, int x, int y)
{
    MENUITEM *m;
    int cmd;
    if (!w || w->dead) return 0;
    if (w->style & WS_MDICHILD) m = mdi_items;
    else if ((w->style & WS_DIALOG) && !(w->style & WS_THICK)) m = dlg_items;
    else m = sys_items;
    set_sysflags(m, w);
    cmd = menu_popup(w, m, x, y);
    if (!wm_isvalid(w)) return 0;
    switch (cmd) {
    case SC_RESTORE: wm_restore(w); break;
    case SC_MOVE: track_rect(w, HT_CAPTION, 0, 0, 1); break;
    case SC_SIZE: track_rect(w, HT_BR, 0, 0, 1); break;
    case SC_MIN: wm_minimize(w); break;
    case SC_MAX: wm_maximize(w); break;
    case SC_CLOSE: wm_send(w, WM_CLOSE, 0, 0); break;
    case SC_SWITCH: taskman(); break;
    case SC_NEXT: mdi_next(w->parent); break;
    }
    return cmd;
}

static void sysmenu_at(WINDOW *w)
{
    NC n;
    if (w->state == WST_MIN) { sysmenu(w, w->iconx - 4, w->icony); return; }
    nc_calc(w, &n);
    sysmenu(w, n.cap.l, n.cap.b + 1);
}

/* ------------------------------------------------------------ dispatch */
static void client_mouse(WINDOW *w, int msg, int x, int y)
{
    RECT cl;
    wm_client(w, &cl);
    wm_send(w, msg, x - cl.l, (long)(y - cl.t));
}

static void do_ldown(EVENT *e)
{
    WINDOW *w, *top, *m;
    int ht, cmd, idx, part, dbl = (e->type == EV_LDBL);
    RECT cl, bar;
    NC n;
    w = hit(e->x, e->y, &ht);
    if (w == desk) return;
    top = toplevel(w);
    if (top->disabled) {
        m = find_modal(top);
        if (m) wm_activate(m);
        wm_beep();
        return;
    }
    wm_activate(w);
    if (!wm_isvalid(w)) return;
    switch (ht) {
    case HT_CAPTION:
        if (dbl && (w->style & WS_MAXBOX)) { if (w->state == WST_MAX) wm_restore(w); else wm_maximize(w); }
        else track_rect(w, HT_CAPTION, e->x, e->y, 0);
        break;
    case HT_SYSMENU:
        if (dbl) wm_send(w, WM_CLOSE, 0, 0);
        else sysmenu_at(w);
        break;
    case HT_MIN: case HT_MAX:
        track_capbtn(w, ht);
        break;
    case HT_MENU:
        wm_nc_menu(w, &bar);
        idx = menu_barhit(w, &bar, e->x);
        if (idx >= 0) {
            cmd = menu_track(w, w->menu, idx, e->x, e->y, 0);
            if (cmd > 0 && wm_isvalid(w)) wm_send(w, WM_COMMAND, cmd, 0);
        }
        break;
    case HT_VSCROLL: case HT_HSCROLL:
        nc_calc(w, &n);
        if (ht == HT_VSCROLL) {
            part = sb_hit(n.vsr.b - n.vsr.t, 1, &w->vs, e->y - n.vsr.t);
            sb_press_w = w; sb_press_vert = 1;
            sb_track(w, n.vsr.l, n.vsr.t, n.vsr.b - n.vsr.t, 1, &w->vs, part, NULL);
        } else {
            part = sb_hit(n.hsr.r - n.hsr.l, 0, &w->hs, e->x - n.hsr.l);
            sb_press_w = w; sb_press_vert = 0;
            sb_track(w, n.hsr.l, n.hsr.t, n.hsr.r - n.hsr.l, 0, &w->hs, part, NULL);
        }
        sb_press_w = NULL; sb_press_vert = -1;
        break;
    case HT_LEFT: case HT_RIGHT: case HT_TOP: case HT_BOTTOM:
    case HT_TL: case HT_TR: case HT_BL: case HT_BR:
        track_rect(w, ht, e->x, e->y, 0);
        break;
    case HT_ICON:
        track_icon(w, e->x, e->y, dbl);
        break;
    case HT_CLIENT:
        wm_client(w, &cl);
        if (ctl_mouse(w, dbl ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, e->x - cl.l, e->y - cl.t)) break;
        if (!wm_isvalid(w)) break;
        capture = w;
        if (dbl) { if (!wm_send(w, WM_LBUTTONDBLCLK, e->x - cl.l, (long)(e->y - cl.t)) && wm_isvalid(w)) client_mouse(w, WM_LBUTTONDOWN, e->x, e->y); }
        else client_mouse(w, WM_LBUTTONDOWN, e->x, e->y);
        break;
    }
}

static void dialog_nav(WINDOW *w, int key, int shift)
{
    CONTROL *c, *f, *start, *def = NULL;
    int letter = 0;
    if (key == K_TAB || key == K_STAB) {
        f = w->focus;
        start = f;
        do {
            if (key == K_TAB) { f = f ? f->next : w->ctl; if (!f) f = w->ctl; }
            else {
                CONTROL *p = NULL, *q;
                for (q = w->ctl; q && q != f; q = q->next) p = q;
                if (!p) for (q = w->ctl; q; q = q->next) p = q;
                f = p;
            }
            if (!f) return;
            if (!(f->flags & (CF_DISABLED | CF_HIDDEN | CF_NOFOCUS)) && f->type != CT_LABEL && f->type != CT_GROUP &&
                f->type != CT_FRAME && f->type != CT_ICON &&
                (f->type != CT_RADIO || f->value || (f->flags & CF_GROUPSTART))) break;
        } while (f != start);
        if (f) ctl_focus(w, f);
        return;
    }
    for (c = w->ctl; c; c = c->next)
        if (c->type == CT_BUTTON && (c->flags & CF_DEFAULT) && !(c->flags & CF_DISABLED)) def = c;
    if (key == K_ENTER) {
        if (w->focus && w->focus->type == CT_BUTTON) def = w->focus;
        if (def) wm_send(w, WM_COMMAND, def->id, CN_CLICKED);
        else wm_send(w, WM_COMMAND, IDOK, CN_CLICKED);
        return;
    }
    if (key == K_ESC) { wm_send(w, WM_COMMAND, IDCANCEL, CN_CLICKED); return; }
    if (key >= K_EXT) letter = key_altletter(key);
    else if (key > ' ' && key < 127 && !(w->focus && w->focus->type == CT_EDIT)) letter = key;
    if (letter) {
        CONTROL *prev = NULL;
        for (c = w->ctl; c; c = c->next) {
            const char *a;
            if (c->flags & (CF_DISABLED | CF_HIDDEN) || !c->text) { prev = c; continue; }
            a = strchr(c->text, '&');
            if (a && a[1] && (a[1] & 0xDF) == (letter & 0xDF)) {
                if (c->type == CT_LABEL || c->type == CT_GROUP) { if (c->next) ctl_focus(w, c->next); }
                else {
                    ctl_focus(w, c);
                    if (c->type == CT_BUTTON) wm_send(w, WM_COMMAND, c->id, CN_CLICKED);
                    else if (c->type == CT_CHECK) { c->value = !c->value; ctl_invalidate(c); wm_send(w, WM_COMMAND, c->id, CN_CLICKED); }
                    else if (c->type == CT_RADIO) { ctl_setvalue(w, c->id, 1); wm_send(w, WM_COMMAND, c->id, CN_CLICKED); }
                }
                return;
            }
            prev = c;
        }
        (void)prev;
    }
    wm_send(w, WM_KEY, key, shift);
}

static void do_key(EVENT *e)
{
    WINDOW *w = active, *t, *o;
    int key = e->key, letter, idx, cmd;
    if (key == K_CTRLESC) { taskman(); return; }
    if (key == K_ALTTAB) {
        for (o = desk->first; o; o = o->next)
            if (!o->dead && o != active && !(o->style & WS_POPUP) && !o->modal && o->title[0]) {
                if (o->state == WST_MIN) wm_restore(o); else wm_activate(o);
                return;
            }
        return;
    }
    if (key == K_ALTESC) {
        if (w && w->parent == desk) {
            unlink_w(w); link_bottom(desk, w); wm_invalidate(w);
            o = next_active(w);
            if (o) wm_activate(o);
        }
        return;
    }
    if (!w) return;
    if (key == K_ALTF4) { wm_send(w, WM_CLOSE, 0, 0); return; }
    if (key == K_ALTSPC) { sysmenu_at(w); return; }
    if (key == K_ALTMINUS && w->mdiact) { sysmenu_at(w->mdiact); return; }
    if (key == K_CF4 && w->mdiact) { wm_send(w->mdiact, WM_CLOSE, 0, 0); return; }
    if (key == K_CF6 && (w->style & WS_MDIPARENT)) { mdi_next(w); return; }
    if (w->state == WST_MIN) {
        if (key == K_ENTER) wm_restore(w);
        return;
    }
    letter = key_altletter(key);
    if (letter && w->menu && !(w->style & WS_DIALOG)) {
        idx = menu_mnemonic(w->menu, letter);
        if (idx >= 0) {
            cmd = menu_track(w, w->menu, idx, 0, 0, 1);
            if (cmd > 0 && wm_isvalid(w)) wm_send(w, WM_COMMAND, cmd, 0);
            return;
        }
    }
    if (key == K_F10 && w->menu) {
        cmd = menu_track(w, w->menu, -1, 0, 0, 2);
        if (cmd > 0 && wm_isvalid(w)) wm_send(w, WM_COMMAND, cmd, 0);
        return;
    }
    t = w;
    if (ctl_key(t, key, e->shift)) return;
    if (!wm_isvalid(t)) return;
    if (t->style & WS_DIALOG) dialog_nav(t, key, e->shift);
    else wm_send(t, WM_KEY, key, e->shift);
}

static void dispatch(EVENT *e)
{
    WINDOW *w;
    int ht, cmd;
    RECT cl;
    switch (e->type) {
    case EV_MOVE:
        if (capture) {
            if (capture->dead) { capture = NULL; break; }
            client_mouse(capture, WM_MOUSEMOVE, e->x, e->y);
        } else {
            w = hit(e->x, e->y, &ht);
            if (ht == HT_CLIENT && !toplevel(w)->disabled) {
                wm_client(w, &cl);
                if (!ctl_mouse(w, WM_MOUSEMOVE, e->x - cl.l, e->y - cl.t)) client_mouse(w, WM_MOUSEMOVE, e->x, e->y);
            }
        }
        break;
    case EV_LDOWN: case EV_LDBL:
        do_ldown(e);
        break;
    case EV_LUP:
        if (capture) {
            w = capture;
            capture = NULL;
            if (!w->dead) client_mouse(w, WM_LBUTTONUP, e->x, e->y);
        }
        break;
    case EV_RDOWN: case EV_RUP:
        w = capture ? capture : hit(e->x, e->y, &ht);
        if (capture || ht == HT_CLIENT) {
            if (toplevel(w)->disabled) break;
            if (e->type == EV_RDOWN) { wm_activate(w); if (wm_isvalid(w)) capture = w; }
            else if (!(ms_b & 1)) capture = NULL;
            if (wm_isvalid(w)) client_mouse(w, e->type == EV_RDOWN ? WM_RBUTTONDOWN : WM_RBUTTONUP, e->x, e->y);
        } else if (ht == HT_CAPTION && e->type == EV_RUP && w != desk) {
            wm_activate(w);
            sysmenu(w, e->x, e->y);
        }
        break;
    case EV_KEY:
        do_key(e);
        break;
    case EV_ALTUP:
        w = active;
        if (!w) break;
        if (w->menu && w->state != WST_MIN && !(w->style & WS_DIALOG)) {
            cmd = menu_track(w, w->menu, -1, 0, 0, 2);
            if (cmd > 0 && wm_isvalid(w)) wm_send(w, WM_COMMAND, cmd, 0);
        } else sysmenu_at(w);
        break;
    }
}

void wm_pump(void)
{
    EVENT e;
    wm_pumpdepth++;
    if (wm_pumpdepth == 1) free_grave();
    if (pump_inner(&e)) dispatch(&e);
    wm_pumpdepth--;
}

/* ------------------------------------------------------------ init */
static long desk_proc(WINDOW *w, int msg, int a, long b)
{
    (void)w; (void)msg; (void)a; (void)b;
    return 0;
}

int wm_init(void)
{
    desk = (WINDOW *)calloc(1, sizeof(WINDOW));
    if (!desk) return 0;
    r_set(&desk->r, 0, 0, SCR_W, SCR_H);
    desk->proc = desk_proc;
    strcpy(desk->title, "Desktop");
    cur_init();
    cur_dx = ms_x; cur_dy = ms_y;
    wm_repaint_all();
    return 1;
}

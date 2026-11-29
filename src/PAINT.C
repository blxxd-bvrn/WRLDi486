/*
 * PAINT.C - Paint: a recreation of Windows 3.1 Paintbrush.
 * Toolbox, line widths and palette on the left/bottom, the canvas (a packed
 * 4bpp IMAGE) in a scrollable, zoomable view.  The shape engine lives in
 * PAINT2.C.
 */
#include "wrld.h"

/* PAINT2.C */
void pnt_pen_canvas(void);
void pnt_pen_view(int z, int ox, int oy, int vx, int vy);
void pnt_fill(int x, int y, int w, int h, int c);
void pnt_line(int x0, int y0, int x1, int y1, int lw, int c);
void pnt_shape(int kind, int x0, int y0, int x1, int y1, int lw, int lc, int fc);
void pnt_poly(int n, int *xy, int closed, int lw, int lc, int fc);
void pnt_bezier(int *p, int lw, int c);
void pnt_image(IMAGE *im, int cx, int cy);
void pnt_canvas(IMAGE *cv, BYTE far *buf, int vw, int vh, int grid);

#define SK_RECT  0
#define SK_ELL   1
#define SK_ROUND 2

#define T_SCISSORS 0
#define T_PICK     1
#define T_AIR      2
#define T_TEXT     3
#define T_CERASE   4
#define T_ERASE    5
#define T_ROLLER   6
#define T_BRUSH    7
#define T_CURVE    8
#define T_LINE     9
#define T_BOX      10
#define T_FBOX     11
#define T_RBOX     12
#define T_FRBOX    13
#define T_ELL      14
#define T_FELL     15
#define T_POLY     16
#define T_FPOLY    17
#define NTOOLS     18

#define OP_NONE    0
#define OP_MARQUEE 1
#define OP_MOVE    2
#define OP_FREE    3
#define OP_SHAPE   4
#define OP_CURVE   5
#define OP_POLY    6

#define TB_X  3
#define TB_Y  3
#define TB_CW 24
#define TB_CH 22
#define LW_Y  (TB_Y + 9 * TB_CH + 7)
#define LW_H  75
#define VX    60
#define VY    1
#define PALH  44
#define NWID  8
#define MAXPTS 64
#define TMAX  250

#define CM_NEW    101
#define CM_OPEN   102
#define CM_SAVE   103
#define CM_SAVEAS 104
#define CM_EXIT   105
#define CM_UNDO   201
#define CM_CUT    202
#define CM_COPY   203
#define CM_PASTE  204
#define CM_CLEAR  205
#define CM_ZIN    301
#define CM_ZOUT   302
#define CM_VIEWPIC 303
#define CM_GRID   304
#define CM_TREG   401
#define CM_TBOLD  402
#define CM_TITAL  403
#define CM_TUL    404
#define CM_FONTS  405
#define CM_FLIPH  501
#define CM_FLIPV  502
#define CM_INV    503
#define CM_ATTR   601
#define CM_ABOUT  701
#define ID_HS     901
#define ID_VS     902

typedef struct {
    IMAGE *cv, *undo, *flt, *timg;
    int undook, dirty;
    int sel, sx, sy, sw, sh;
    int tool, lwi, fg, bg;
    int z, grid, ox, oy;
    int drag, op;
    int x0, y0, x1, y1, lastx, lasty, mvx, mvy;
    int dcol, ocol;
    int pn, pts[MAXPTS * 2], ptool, pcol, pocol;
    int cph, cp[8], ccol;
    int txt, tx, ty, tlen, font;
    char tbuf[TMAX + 2];
    int hover, hx, hy;
    int spraying, tper;
    int pvok;
    RECT pv;
    int defw, defh;
    char path[100];
    BYTE far *rowbuf;
} PD;

static const int widths[NWID] = {1, 2, 3, 4, 5, 6, 8, 10};
static const BYTE palorder[16] = {0, 8, 4, 6, 2, 3, 1, 5, 15, 7, 12, 14, 10, 11, 9, 13};
static const unsigned glyphs[5][16] = {
    {0x0000, 0x1010, 0x1010, 0x0820, 0x0820, 0x0440, 0x0440, 0x0280, 0x0100, 0x0280, 0x0EE0, 0x1290, 0x2288, 0x2288, 0x1450, 0x0820},
    {0x0028, 0x0054, 0x0328, 0x0354, 0x0780, 0x0FC0, 0x0840, 0x0840, 0x0840, 0x0840, 0x0840, 0x0840, 0x0840, 0x0840, 0x0FC0, 0x0000},
    {0x0000, 0x7FF8, 0x400C, 0x400A, 0x7FFA, 0x0002, 0x01FE, 0x0100, 0x0100, 0x0380, 0x0380, 0x0380, 0x0380, 0x0380, 0x0380, 0x0000},
    {0x0000, 0x000C, 0x001C, 0x0038, 0x0070, 0x00E0, 0x01C0, 0x0380, 0x0600, 0x0E00, 0x1E00, 0x3E00, 0x3C00, 0x7000, 0x4000, 0x0000},
    {0x0000, 0x6000, 0x1000, 0x0800, 0x0800, 0x0400, 0x0400, 0x0200, 0x0100, 0x0080, 0x0040, 0x0040, 0x0020, 0x0020, 0x0010, 0x000C}
};
static const char filt[] = "Bitmap Files (*.BMP)|*.BMP|All Files (*.*)|*.*";
static const char apptitle[] = "Paint";

static MENUITEM m_file[] = {
    {"&New", CM_NEW, 0, NULL}, {"&Open...", CM_OPEN, 0, NULL}, {"&Save\tCtrl+S", CM_SAVE, 0, NULL},
    {"Save &As...", CM_SAVEAS, 0, NULL}, {"-", 0, 0, NULL}, {"E&xit", CM_EXIT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_edit[] = {
    {"&Undo\tCtrl+Z", CM_UNDO, 0, NULL}, {"-", 0, 0, NULL}, {"Cu&t\tCtrl+X", CM_CUT, 0, NULL},
    {"&Copy\tCtrl+C", CM_COPY, 0, NULL}, {"&Paste\tCtrl+V", CM_PASTE, 0, NULL},
    {"C&lear\tDel", CM_CLEAR, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_view[] = {
    {"Zoom &In\tCtrl+N", CM_ZIN, 0, NULL}, {"Zoom &Out\tCtrl+O", CM_ZOUT, 0, NULL},
    {"&View Picture\tCtrl+P", CM_VIEWPIC, 0, NULL}, {"-", 0, 0, NULL}, {"&Grid", CM_GRID, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_text[] = {
    {"&Regular", CM_TREG, 0, NULL}, {"&Bold", CM_TBOLD, 0, NULL}, {"&Italic", CM_TITAL, 0, NULL},
    {"&Underline", CM_TUL, 0, NULL}, {"-", 0, 0, NULL}, {"&Fonts...", CM_FONTS, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_pick[] = {
    {"Flip &Horizontal", CM_FLIPH, 0, NULL}, {"Flip &Vertical", CM_FLIPV, 0, NULL},
    {"&Inverse", CM_INV, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_opt[] = { {"&Image Attributes...", CM_ATTR, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_help[] = { {"&About Paint...", CM_ABOUT, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file}, {"&Edit", 0, 0, m_edit}, {"&View", 0, 0, m_view}, {"&Text", 0, 0, m_text},
    {"&Pick", 0, 0, m_pick}, {"&Options", 0, 0, m_opt}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL}
};

static PD *s_d;                     /* instance used by the stroke callbacks */

/* ------------------------------------------------------------ geometry */
static int lwidth(PD *d) { return widths[d->lwi]; }
static int ersize(PD *d) { return 2 * widths[d->lwi] + 6; }
static int airrad(PD *d) { return widths[d->lwi] + 5; }

static void view_size(WINDOW *w, int *vw, int *vh)
{
    *vw = wm_cw(w) - 17 - VX;
    *vh = wm_ch(w) - PALH - 17 - VY;
    if (*vw < 0) *vw = 0;
    if (*vh < 0) *vh = 0;
}

static int in_view(WINDOW *w, int x, int y)
{
    int vw, vh;
    view_size(w, &vw, &vh);
    return x >= VX && y >= VY && x < VX + vw && y < VY + vh;
}

static int s2c(int s, int v0, int o, int z)
{
    int d = s - v0;
    return o + (d >= 0 ? d / z : -((-d + z - 1) / z));
}

static int sstep(PD *d) { return d->z >= 8 ? 1 : 8 / d->z; }

static void inval_canvas(WINDOW *w, PD *d, int x, int y, int ww, int hh)
{
    RECT r, v;
    int vw, vh;
    long sx, sy, ex, ey;
    if (ww <= 0 || hh <= 0) return;
    view_size(w, &vw, &vh);
    sx = VX + (long)(x - d->ox) * d->z; sy = VY + (long)(y - d->oy) * d->z;
    ex = sx + (long)ww * d->z; ey = sy + (long)hh * d->z;
    if (sx < VX) sx = VX;
    if (sy < VY) sy = VY;
    if (ex > VX + vw) ex = VX + vw;
    if (ey > VY + vh) ey = VY + vh;
    if (sx >= ex || sy >= ey) return;
    r_set(&r, (int)sx, (int)sy, (int)(ex - sx), (int)(ey - sy));
    r_set(&v, VX, VY, vw, vh);
    if (r_inter(&r, &r, &v)) wm_invalrect(w, r.l, r.t, r.r - r.l, r.b - r.t);
}

static void inval_view(WINDOW *w)
{
    int vw, vh;
    view_size(w, &vw, &vh);
    wm_invalrect(w, VX, VY, vw, vh);
}

static void addr(RECT *r, int *any, int x0, int y0, int x1, int y1, int m)
{
    RECT n;
    int t;
    if (x0 > x1) { t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { t = y0; y0 = y1; y1 = t; }
    n.l = x0 - m; n.t = y0 - m; n.r = x1 + m + 1; n.b = y1 + m + 1;
    if (*any) r_union(r, r, &n); else *r = n;
    *any = 1;
}

/* bounding box (canvas coords) of everything drawn on top of the canvas */
static int ov_bbox(PD *d, RECT *r)
{
    int any = 0, i, m = lwidth(d) + 2;
    if (d->op == OP_SHAPE) addr(r, &any, d->x0, d->y0, d->x1, d->y1, m);
    if (d->op == OP_MARQUEE) addr(r, &any, d->x0, d->y0, d->x1, d->y1, 2);
    if (d->sel) addr(r, &any, d->sx, d->sy, d->sx + d->sw - 1, d->sy + d->sh - 1, 2);
    if (d->cph || d->op == OP_CURVE)
        for (i = 0; i < 4; i++) addr(r, &any, d->cp[i * 2], d->cp[i * 2 + 1], d->cp[i * 2], d->cp[i * 2 + 1], m);
    for (i = 0; i < d->pn; i++) addr(r, &any, d->pts[i * 2], d->pts[i * 2 + 1], d->pts[i * 2], d->pts[i * 2 + 1], m);
    if (d->txt) addr(r, &any, d->tx - 1, d->ty, d->tx + (d->timg ? d->timg->w : 2), d->ty + (d->timg ? d->timg->h : 2), 2);
    if (d->hover) {
        int es = ersize(d);
        addr(r, &any, d->hx - es / 2, d->hy - es / 2, d->hx - es / 2 + es - 1, d->hy - es / 2 + es - 1, 1);
    }
    return any;
}

static void refresh(WINDOW *w, PD *d)
{
    RECT n;
    int ok = ov_bbox(d, &n);
    if (d->pvok) inval_canvas(w, d, d->pv.l, d->pv.t, d->pv.r - d->pv.l, d->pv.b - d->pv.t);
    if (ok) inval_canvas(w, d, n.l, n.t, n.r - n.l, n.b - n.t);
    d->pv = n; d->pvok = ok;
}

static void set_timer(WINDOW *w, PD *d)
{
    int p = d->spraying ? 55 : d->hover ? 110 : 0;
    if (p != d->tper) { d->tper = p; wm_settimer(w, p); }
}

static void set_title(WINDOW *w, PD *d)
{
    char t[80];
    sprintf(t, "%s - %s", apptitle, d->path[0] ? path_file(d->path) : "(Untitled)");
    wm_settitle(w, t);
}

static void update_scroll(WINDOW *w, PD *d)
{
    CONTROL *h = ctl_find(w, ID_HS), *v = ctl_find(w, ID_VS);
    int vw, vh, mx, my, st = sstep(d);
    view_size(w, &vw, &vh);
    mx = d->cv->w - vw / d->z; if (mx < 0) mx = 0;
    my = d->cv->h - vh / d->z; if (my < 0) my = 0;
    if (d->ox > mx) d->ox = mx;
    if (d->oy > my) d->oy = my;
    if (d->ox < 0) d->ox = 0;
    if (d->oy < 0) d->oy = 0;
    if (h) {
        h->sb.min = 0; h->sb.max = (mx + st - 1) / st; h->sb.pos = (d->ox + st - 1) / st;
        h->sb.page = vw / d->z / st; if (h->sb.page < 1) h->sb.page = 1;
        ctl_invalidate(h);
    }
    if (v) {
        v->sb.min = 0; v->sb.max = (my + st - 1) / st; v->sb.pos = (d->oy + st - 1) / st;
        v->sb.page = vh / d->z / st; if (v->sb.page < 1) v->sb.page = 1;
        ctl_invalidate(v);
    }
}

static void layout(WINDOW *w, PD *d)
{
    CONTROL *h = ctl_find(w, ID_HS), *v = ctl_find(w, ID_VS);
    int cw = wm_cw(w), ch = wm_ch(w);
    if (h) r_set(&h->r, VX - 1, ch - PALH - 17, cw - VX - 15 > 50 ? cw - VX - 15 : 50, 17);
    if (v) r_set(&v->r, cw - 17, 0, 17, ch - PALH - 16 > 50 ? ch - PALH - 16 : 50);
    update_scroll(w, d);
    wm_invalidate(w);
}

/* ------------------------------------------------------------ text tool */
static int text_lines(PD *d, int *wmax)
{
    int i, s = 0, n = 1, lw;
    *wmax = 0;
    for (i = 0; i <= d->tlen; i++)
        if (i == d->tlen || d->tbuf[i] == '\n') {
            lw = t_widthn(d->font, d->tbuf + s, i - s);
            if (lw > *wmax) *wmax = lw;
            if (i < d->tlen) n++;
            s = i + 1;
        }
    return n;
}

static int text_render(PD *d)
{
    int th = t_height(d->font), wmax, n, i, s = 0, line = 0;
    GSTATE gs;
    if (d->timg) { img_free(d->timg); d->timg = NULL; }
    if (!d->tlen) return 1;
    n = text_lines(d, &wmax);
    if (wmax > 1200 || (long)n * th > 1200) return 0;
    d->timg = img_new(wmax + 8, n * th, 0, C_NONE);
    if (!d->timg) return 0;
    g_save(&gs);
    g_target(d->timg);
    for (i = 0; i <= d->tlen; i++)
        if (i == d->tlen || d->tbuf[i] == '\n') {
            g_textn(1, line * th, d->tbuf + s, i - s, d->font, d->fg);
            line++;
            s = i + 1;
        }
    g_restore(&gs);
    return 1;
}

static void text_caret(WINDOW *w, PD *d)
{
    int i, s = 0, n = 0, th, x, y, h, vw, vh;
    if (!d->txt) { wm_hidecaret(w); return; }
    th = t_height(d->font);
    for (i = 0; i < d->tlen; i++) if (d->tbuf[i] == '\n') { n++; s = i + 1; }
    view_size(w, &vw, &vh);
    x = VX + (d->tx + t_widthn(d->font, d->tbuf + s, d->tlen - s) - d->ox) * d->z;
    y = VY + (d->ty + n * th - d->oy) * d->z;
    h = th * d->z;
    if (x < VX || x >= VX + vw || y < VY || y + h > VY + vh) { wm_hidecaret(w); return; }
    wm_setcaret(w, x, y, h);
}

static void snapshot(PD *d)
{
    int y, n;
    if (!d->undo || d->undo->w != d->cv->w || d->undo->h != d->cv->h) { d->undook = 0; return; }
    n = (d->cv->w + 1) / 2;
    for (y = 0; y < d->cv->h; y++) memcpy(d->undo->row[y], d->cv->row[y], n);
    d->undook = 1;
}

static void text_discard(WINDOW *w, PD *d)
{
    if (!d->txt) return;
    d->txt = 0; d->tlen = 0;
    if (d->timg) { img_free(d->timg); d->timg = NULL; }
    wm_hidecaret(w);
    refresh(w, d);
}

static void text_commit(WINDOW *w, PD *d)
{
    GSTATE gs;
    if (!d->txt) return;
    if (d->timg) {
        snapshot(d);
        g_save(&gs);
        g_target(d->cv);
        g_image(d->timg, d->tx - 1, d->ty);
        g_restore(&gs);
        d->dirty = 1;
    }
    text_discard(w, d);
}

static void text_key(WINDOW *w, PD *d, int key)
{
    if (key == K_BS) {
        if (!d->tlen) return;
        d->tbuf[--d->tlen] = 0;
    } else {
        if (d->tlen >= TMAX) { wm_beep(); return; }
        d->tbuf[d->tlen++] = (char)(key == K_ENTER ? '\n' : key);
        d->tbuf[d->tlen] = 0;
    }
    if (!text_render(d)) {
        d->tbuf[--d->tlen] = 0;
        text_render(d);
        wm_beep();
    }
    refresh(w, d);
    text_caret(w, d);
}

/* ------------------------------------------------------------ selection */
static void float_commit(WINDOW *w, PD *d)
{
    GSTATE gs;
    if (d->flt) {
        g_save(&gs);
        g_target(d->cv);
        g_image(d->flt, d->sx, d->sy);
        g_restore(&gs);
        img_free(d->flt);
        d->flt = NULL;
        d->dirty = 1;
        inval_canvas(w, d, d->sx, d->sy, d->sw, d->sh);
    }
    if (d->sel) { d->sel = 0; refresh(w, d); }
}

static int lift(WINDOW *w, PD *d, int keep)
{
    GSTATE gs;
    snapshot(d);
    d->flt = img_copy(d->cv, d->sx, d->sy, d->sw, d->sh);
    if (!d->flt) { wm_beep(); return 0; }
    if (!keep) {
        g_save(&gs);
        g_target(d->cv);
        g_fill(d->sx, d->sy, d->sw, d->sh, d->bg);
        g_restore(&gs);
        d->dirty = 1;
    }
    (void)w;
    return 1;
}

static IMAGE *to_packed(IMAGE *s)
{
    IMAGE *n;
    int x, y, c;
    if (!s) return NULL;
    n = img_new(s->w, s->h, 1, C_WHITE);
    if (!n) return NULL;
    for (y = 0; y < s->h; y++)
        for (x = 0; x < s->w; x++) {
            c = img_get(s, x, y);
            if (c != C_NONE) img_set(n, x, y, c);
        }
    return n;
}

/* ------------------------------------------------------------ polygon / curve */
static void poly_finish(WINDOW *w, PD *d)
{
    int i, n = 0, lw = lwidth(d);
    GSTATE gs;
    if (!d->pn) return;
    for (i = 0; i < d->pn; i++) {
        if (n && d->pts[i * 2] == d->pts[n * 2 - 2] && d->pts[i * 2 + 1] == d->pts[n * 2 - 1]) continue;
        d->pts[n * 2] = d->pts[i * 2]; d->pts[n * 2 + 1] = d->pts[i * 2 + 1]; n++;
    }
    snapshot(d);
    g_save(&gs);
    g_target(d->cv);
    pnt_pen_canvas();
    if (d->ptool == T_FPOLY) pnt_poly(n, d->pts, 1, lw, d->pocol, d->pcol);
    else pnt_poly(n, d->pts, 1, lw, d->pcol, -1);
    g_restore(&gs);
    d->dirty = 1;
    refresh(w, d);
    d->pn = 0;
    refresh(w, d);
}

static void curve_commit(WINDOW *w, PD *d)
{
    GSTATE gs;
    if (!d->cph) return;
    snapshot(d);
    g_save(&gs);
    g_target(d->cv);
    pnt_pen_canvas();
    pnt_bezier(d->cp, lwidth(d), d->ccol);
    g_restore(&gs);
    d->dirty = 1;
    refresh(w, d);
    d->cph = 0;
    refresh(w, d);
}

static void cancel_op(WINDOW *w, PD *d)
{
    d->op = OP_NONE; d->drag = 0; d->pn = 0; d->cph = 0;
    if (d->spraying) { d->spraying = 0; set_timer(w, d); }
    refresh(w, d);
}

static void finish_pending(WINDOW *w, PD *d)
{
    if (d->drag) cancel_op(w, d);
    text_commit(w, d);
    float_commit(w, d);
    poly_finish(w, d);
    curve_commit(w, d);
}

/* ------------------------------------------------------------ canvas management */
static void free_undo(PD *d)
{
    if (d->undo) img_free(d->undo);
    d->undo = NULL;
    d->undook = 0;
}

/* farcoreleft() only counts the space above the highest block, so probe the heap instead */
static int reserve_ok(long n)
{
    void far *p = farmalloc(n);
    if (!p) return 0;
    farfree(p);
    return 1;
}

static void alloc_undo(PD *d)
{
    if (d->undo) return;
    d->undook = 0;
    d->undo = img_new(d->cv->w, d->cv->h, 1, C_WHITE);
    if (d->undo && !reserve_ok(36864L)) free_undo(d);
}

static void set_canvas(WINDOW *w, PD *d, IMAGE *im)
{
    if (d->flt) { img_free(d->flt); d->flt = NULL; }
    d->sel = 0; d->pn = 0; d->cph = 0; d->op = OP_NONE; d->drag = 0;
    text_discard(w, d);
    free_undo(d);
    if (d->cv) img_free(d->cv);
    d->cv = im;
    d->ox = d->oy = 0;
    d->pvok = 0;
    alloc_undo(d);
    update_scroll(w, d);
    inval_view(w);
}

static IMAGE *try_image(int iw, int ih)
{
    IMAGE *im = img_new(iw, ih, 1, C_WHITE);
    if (im && !reserve_ok(16384L)) { img_free(im); im = NULL; }
    return im;
}

static void no_memory(WINDOW *w)
{
    msgbox(w, "Not enough memory to complete this operation.\nClose one or more applications and try again.", apptitle, MB_OK | MB_ICONEXCLAM);
}

static int new_image(WINDOW *w, PD *d, int iw, int ih, int keep)
{
    IMAGE *im;
    GSTATE gs;
    free_undo(d);
    if ((im = try_image(iw, ih)) == NULL) {
        alloc_undo(d);
        no_memory(w);
        return 0;
    }
    if (keep) {
        g_save(&gs);
        g_target(im);
        g_image(d->cv, 0, 0);
        g_restore(&gs);
    }
    set_canvas(w, d, im);
    return 1;
}

static int load_file(WINDOW *w, PD *d, const char *p)
{
    IMAGE *im, *pk;
    char m[160];
    free_undo(d);
    wm_busy(1);
    im = img_load(p);
    if (im && !im->packed) { pk = to_packed(im); img_free(im); im = pk; }
    wm_busy(0);
    if (!im) {
        alloc_undo(d);
        sprintf(m, "Cannot open %s.\nThe file is not a supported bitmap, or there is not enough memory.", path_file(p));
        msgbox(w, m, apptitle, MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    set_canvas(w, d, im);
    str_ncpy(d->path, p, sizeof(d->path));
    str_upper(d->path);
    d->dirty = 0;
    set_title(w, d);
    return 1;
}

static int do_save(WINDOW *w, PD *d, int as)
{
    char p[100], m[160];
    int ok;
    finish_pending(w, d);
    str_ncpy(p, d->path, sizeof(p));
    if (as || !p[0]) {
        if (filedlg(w, "Save As", p, filt, 1) != IDOK) return 0;
    }
    wm_busy(1);
    ok = img_save(d->cv, p);
    wm_busy(0);
    if (!ok) {
        sprintf(m, "Cannot write to %s.\nMake sure the disk is not full or write-protected.", path_file(p));
        msgbox(w, m, apptitle, MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    str_ncpy(d->path, p, sizeof(d->path));
    d->dirty = 0;
    set_title(w, d);
    return 1;
}

static int ask_save(WINDOW *w, PD *d)
{
    int r;
    finish_pending(w, d);
    if (!d->dirty) return 1;
    r = msgbox(w, "Save current changes?", apptitle, MB_YESNOCANCEL | MB_ICONEXCLAM);
    if (r == IDYES) return do_save(w, d, 0);
    return r == IDNO;
}

/* ------------------------------------------------------------ image attributes dialog */
typedef struct { int w, h; } IATTR;

static long ia_proc(WINDOW *w, int msg, int a, long b)
{
    IATTR *ia = (IATTR *)w->data;
    int nw, nh;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        nw = atoi(ctl_gettext(w, 10));
        nh = atoi(ctl_gettext(w, 11));
        if (nw < 1 || nw > 1024 || nh < 1 || nh > 1024) {
            msgbox(w, "Please enter a width and height between 1 and 1024 pels.", "Image Attributes", MB_OK | MB_ICONEXCLAM);
            return 1;
        }
        ia->w = nw; ia->h = nh;
        dlg_end(w, IDOK);
        return 1;
    }
    if (msg == WM_COMMAND && a == 12 && b == CN_CLICKED) {
        ctl_settext(w, 10, "400");
        ctl_settext(w, 11, "300");
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void image_attr(WINDOW *w, PD *d)
{
    IATTR ia;
    WINDOW *dl;
    char b[8];
    ia.w = d->cv->w; ia.h = d->cv->h;
    dl = dlg_create(w, "Image Attributes", 300, 112, ia_proc, &ia);
    if (!dl) return;
    ctl_add(dl, CT_LABEL, 0, 14, 17, 64, 18, "&Width:", 0);
    sprintf(b, "%d", ia.w);
    ctl_add(dl, CT_EDIT, 10, 80, 14, 70, 24, b, 0);
    ctl_add(dl, CT_LABEL, 0, 158, 17, 40, 18, "pels", 0);
    ctl_add(dl, CT_LABEL, 0, 14, 51, 64, 18, "&Height:", 0);
    sprintf(b, "%d", ia.h);
    ctl_add(dl, CT_EDIT, 11, 80, 48, 70, 24, b, 0);
    ctl_add(dl, CT_LABEL, 0, 158, 51, 40, 18, "pels", 0);
    ctl_add(dl, CT_LABEL, 0, 14, 84, 190, 18, "Size of the drawing area.", 0);
    ctl_add(dl, CT_BUTTON, IDOK, 212, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(dl, CT_BUTTON, IDCANCEL, 212, 44, 76, 26, "Cancel", 0);
    ctl_add(dl, CT_BUTTON, 12, 212, 76, 76, 26, "&Default", 0);
    ctl_focus(dl, ctl_find(dl, 10));
    if (dlg_run(dl) != IDOK || !wm_isvalid(w)) return;
    if (ia.w == d->cv->w && ia.h == d->cv->h) return;
    finish_pending(w, d);
    if (new_image(w, d, ia.w, ia.h, 1)) {
        d->defw = ia.w; d->defh = ia.h;
        d->dirty = 1;
    }
}

/* ------------------------------------------------------------ painting */
static void rrect(int x, int y, int w, int h, int c, int fc)
{
    if (fc >= 0) { g_fill(x + 1, y + 1, w - 2, h - 2, fc); }
    g_hline(x + 2, y, w - 4, c); g_hline(x + 2, y + h - 1, w - 4, c);
    g_vline(x, y + 2, h - 4, c); g_vline(x + w - 1, y + 2, h - 4, c);
    g_pixel(x + 1, y + 1, c); g_pixel(x + w - 2, y + 1, c);
    g_pixel(x + 1, y + h - 2, c); g_pixel(x + w - 2, y + h - 2, c);
}

static void glyph_bits(int k, int x, int y, int c)
{
    int r;
    for (r = 0; r < 16; r++) g_bits(x, y + r, glyphs[k][r], 16, c);
}

static void draw_tool(PD *d, int t, int x, int y, int c, int fc, int bgc)
{
    int i, xy[10], tw;
    switch (t) {
    case T_SCISSORS: glyph_bits(0, x, y, c); break;
    case T_PICK:
        for (i = 0; i <= 12; i += 2) { g_pixel(x + 1 + i, y + 2, c); g_pixel(x + 1 + i, y + 12, c); }
        for (i = 2; i <= 8; i += 2) { g_pixel(x + 1, y + 2 + i, c); g_pixel(x + 13, y + 2 + i, c); }
        break;
    case T_AIR: glyph_bits(1, x, y, c); break;
    case T_TEXT:
        tw = t_width(FNT_SANS, "abc");
        g_text(x - 4 + (25 - tw) / 2, y + 1, "abc", FNT_SANS, c);
        break;
    case T_CERASE:
        g_rect(x + 2, y + 3, 12, 10, c);
        g_hline(x + 3, y + 13, 12, c); g_vline(x + 14, y + 4, 10, c);
        g_fill(x + 4, y + 5, 8, 6, d->fg);
        if (d->fg == bgc) g_rect(x + 4, y + 5, 8, 6, c);
        break;
    case T_ERASE:
        g_rect(x + 2, y + 3, 12, 10, c);
        g_hline(x + 3, y + 13, 12, c); g_vline(x + 14, y + 4, 10, c);
        break;
    case T_ROLLER: glyph_bits(2, x, y, c); break;
    case T_BRUSH: glyph_bits(3, x, y, c); break;
    case T_CURVE: glyph_bits(4, x, y, c); break;
    case T_LINE: g_line(x + 2, y + 13, x + 13, y + 2, c); break;
    case T_BOX: g_rect(x + 1, y + 3, 14, 10, c); break;
    case T_FBOX: g_fill(x + 2, y + 4, 12, 8, fc); g_rect(x + 1, y + 3, 14, 10, c); break;
    case T_RBOX: rrect(x + 1, y + 3, 14, 10, c, -1); break;
    case T_FRBOX: rrect(x + 1, y + 3, 14, 10, c, fc); break;
    case T_ELL: g_ellipse(x + 1, y + 3, 14, 10, c, 0); break;
    case T_FELL: g_ellipse(x + 1, y + 3, 14, 10, fc, 1); g_ellipse(x + 1, y + 3, 14, 10, c, 0); break;
    case T_POLY: case T_FPOLY:
        xy[0] = x + 2; xy[1] = y + 13; xy[2] = x + 4; xy[3] = y + 3; xy[4] = x + 8; xy[5] = y + 7;
        xy[6] = x + 13; xy[7] = y + 2; xy[8] = x + 12; xy[9] = y + 13;
        if (t == T_FPOLY) g_polygon(5, xy, fc, 1);
        g_polygon(5, xy, c, 0);
        break;
    }
}

static void paint_tools(PD *d)
{
    int i, x, y, s;
    if (!g_visible(TB_X, TB_Y, 2 * TB_CW + 1, 9 * TB_CH + 1)) return;
    for (i = 0; i < NTOOLS; i++) {
        x = TB_X + (i & 1) * TB_CW;
        y = TB_Y + (i >> 1) * TB_CH;
        s = (i == d->tool);
        g_rect(x, y, TB_CW + 1, TB_CH + 1, C_BLACK);
        g_fill(x + 1, y + 1, TB_CW - 1, TB_CH - 1, s ? C_BLACK : C_WHITE);
        draw_tool(d, i, x + 4, y + 3, s ? C_WHITE : C_BLACK, s ? C_SILVER : C_GRAY, s ? C_BLACK : C_WHITE);
    }
}

static void paint_widths(PD *d)
{
    int i, yy, k, cy;
    if (!g_visible(TB_X, LW_Y, 2 * TB_CW + 1, LW_H)) return;
    g_rect(TB_X, LW_Y, 2 * TB_CW + 1, LW_H, C_BLACK);
    g_fill(TB_X + 1, LW_Y + 1, 2 * TB_CW - 1, LW_H - 2, C_WHITE);
    yy = LW_Y + 2;
    for (i = 0; i < NWID; i++) {
        g_fill(TB_X + 14, yy + 2, 31, widths[i], C_BLACK);
        if (i == d->lwi) {
            cy = yy + 2 + widths[i] / 2;
            for (k = 0; k < 4; k++) g_vline(TB_X + 4 + k, cy - 3 + k, 7 - 2 * k, C_BLACK);
        }
        yy += widths[i] + 4;
    }
}

static void paint_palette(WINDOW *w, PD *d)
{
    int i, x, y, y0 = wm_ch(w) - PALH;
    if (!g_visible(0, y0, wm_cw(w), PALH)) return;
    g_rect(TB_X, y0 + 4, 2 * TB_CW + 1, 37, C_BLACK);
    g_fill(TB_X + 1, y0 + 5, 2 * TB_CW - 1, 35, d->bg);
    g_rect(TB_X + 12, y0 + 13, 25, 19, C_BLACK);
    g_fill(TB_X + 13, y0 + 14, 23, 17, d->fg);
    for (i = 0; i < 16; i++) {
        x = VX - 1 + (i % 8) * 22;
        y = y0 + 4 + (i / 8) * 18;
        g_rect(x, y, 23, 19, C_BLACK);
        g_fill(x + 1, y + 1, 21, 17, palorder[i]);
    }
}

static void preview_shape(PD *d)
{
    int lw = lwidth(d), c = d->dcol, o = d->ocol;
    switch (d->tool) {
    case T_LINE: pnt_line(d->x0, d->y0, d->x1, d->y1, lw, c); break;
    case T_BOX: pnt_shape(SK_RECT, d->x0, d->y0, d->x1, d->y1, lw, c, -1); break;
    case T_FBOX: pnt_shape(SK_RECT, d->x0, d->y0, d->x1, d->y1, lw, o, c); break;
    case T_RBOX: pnt_shape(SK_ROUND, d->x0, d->y0, d->x1, d->y1, lw, c, -1); break;
    case T_FRBOX: pnt_shape(SK_ROUND, d->x0, d->y0, d->x1, d->y1, lw, o, c); break;
    case T_ELL: pnt_shape(SK_ELL, d->x0, d->y0, d->x1, d->y1, lw, c, -1); break;
    case T_FELL: pnt_shape(SK_ELL, d->x0, d->y0, d->x1, d->y1, lw, o, c); break;
    }
}

static void xor_rect(int x, int y, int w, int h)
{
    if (w < 2 || h < 2) { g_invert(x, y, w, h); return; }
    g_invert(x, y, w, 1);
    g_invert(x, y + h - 1, w, 1);
    g_invert(x, y + 1, 1, h - 2);
    g_invert(x + w - 1, y + 1, 1, h - 2);
}

static void paint_view(WINDOW *w, PD *d)
{
    GSTATE gs;
    int vw, vh, ex, ey, z = d->z, x0, y0, x1, y1, es;
    view_size(w, &vw, &vh);
    g_vline(VX - 1, 0, VY + vh, C_BLACK);
    g_hline(VX - 1, 0, vw + 1, C_BLACK);
    if (!vw || !vh || !g_visible(VX, VY, vw, vh)) return;
    g_save(&gs);
    g_cliprel(VX, VY, vw, vh);
    ex = (d->cv->w - d->ox) * z;
    ey = (d->cv->h - d->oy) * z;
    if (ex < vw) g_fill(VX + ex, VY, vw - ex, vh, SYSC(SC_BTNSHADOW));
    if (ey < vh) g_fill(VX, VY + ey, ex < vw ? ex : vw, vh - ey, SYSC(SC_BTNSHADOW));
    pnt_pen_view(z, d->ox, d->oy, VX, VY);
    pnt_canvas(d->cv, d->rowbuf, vw, vh, d->grid && z >= 4);
    if (d->flt) pnt_image(d->flt, d->sx, d->sy);
    if (d->txt && d->timg) pnt_image(d->timg, d->tx - 1, d->ty);
    if (d->op == OP_SHAPE) preview_shape(d);
    if (d->cph || d->op == OP_CURVE) pnt_bezier(d->cp, lwidth(d), d->ccol);
    if (d->pn) pnt_poly(d->pn, d->pts, 0, lwidth(d), d->pcol, -1);
    if (d->sel || d->op == OP_MARQUEE) {
        if (d->op == OP_MARQUEE) {
            x0 = d->x0 < d->x1 ? d->x0 : d->x1; x1 = d->x0 < d->x1 ? d->x1 : d->x0;
            y0 = d->y0 < d->y1 ? d->y0 : d->y1; y1 = d->y0 < d->y1 ? d->y1 : d->y0;
        } else { x0 = d->sx; y0 = d->sy; x1 = d->sx + d->sw - 1; y1 = d->sy + d->sh - 1; }
        {
            RECT mr, vr;
            r_set(&mr, VX + (x0 - d->ox) * z - 1, VY + (y0 - d->oy) * z - 1, (x1 - x0 + 1) * z + 2, (y1 - y0 + 1) * z + 2);
            r_set(&vr, VX, VY, vw, vh);
            /* keep the frame visible when the selection touches the edge of the view */
            if (r_inter(&mr, &mr, &vr)) g_focusrect(mr.l, mr.t, mr.r - mr.l, mr.b - mr.t);
        }
    }
    if (d->hover) {
        es = ersize(d);
        xor_rect(VX + (d->hx - es / 2 - d->ox) * z, VY + (d->hy - es / 2 - d->oy) * z, es * z, es * z);
    }
    g_restore(&gs);
}

/* ------------------------------------------------------------ freehand tools (draw straight into the canvas) */
static void st_brush(int x, int y)
{
    int lw = widths[s_d->lwi];
    g_fill(x - lw / 2, y - lw / 2, lw, lw, s_d->dcol);
}

static void st_erase(int x, int y)
{
    int es = ersize(s_d);
    g_fill(x - es / 2, y - es / 2, es, es, s_d->bg);
}

static void st_cerase(int x, int y)
{
    int es = ersize(s_d), i, j, x0 = x - es / 2, y0 = y - es / 2;
    IMAGE *cv = s_d->cv;
    for (j = 0; j < es; j++)
        for (i = 0; i < es; i++)
            if (img_get(cv, x0 + i, y0 + j) == s_d->fg) img_set(cv, x0 + i, y0 + j, s_d->bg);
}

static void stroke(WINDOW *w, PD *d, int x0, int y0, int x1, int y1)
{
    GSTATE gs;
    int m = d->tool == T_BRUSH ? lwidth(d) : ersize(d);
    void (*fn)(int, int) = d->tool == T_BRUSH ? st_brush : d->tool == T_ERASE ? st_erase : st_cerase;
    s_d = d;
    g_save(&gs);
    g_target(d->cv);
    shape_line(x0, y0, x1, y1, fn);
    g_restore(&gs);
    d->dirty = 1;
    inval_canvas(w, d, (x0 < x1 ? x0 : x1) - m, (y0 < y1 ? y0 : y1) - m, abs(x1 - x0) + 2 * m + 1, abs(y1 - y0) + 2 * m + 1);
}

static void spray(WINDOW *w, PD *d, int x, int y)
{
    int r = airrad(d), n = 4 + lwidth(d), k, dx, dy;
    for (k = 0; k < n; k++) {
        dx = rand() % (2 * r + 1) - r;
        dy = rand() % (2 * r + 1) - r;
        if (dx * dx + dy * dy <= r * r) img_set(d->cv, x + dx, y + dy, d->dcol);
    }
    d->dirty = 1;
    inval_canvas(w, d, x - r, y - r, 2 * r + 1, 2 * r + 1);
}

/* ------------------------------------------------------------ commands */
static void select_tool(WINDOW *w, PD *d, int t)
{
    if (t == d->tool) return;
    finish_pending(w, d);
    d->tool = t;
    if (d->hover && t != T_ERASE && t != T_CERASE) { d->hover = 0; refresh(w, d); set_timer(w, d); }
    wm_invalrect(w, TB_X, TB_Y, 2 * TB_CW + 1, 9 * TB_CH + 1);
}

static void set_zoom(WINDOW *w, PD *d, int nz)
{
    int vw, vh, cx, cy;
    if (nz < 1 || nz > 8 || nz == d->z) return;
    if (d->drag) cancel_op(w, d);
    view_size(w, &vw, &vh);
    cx = d->ox + vw / (2 * d->z);
    cy = d->oy + vh / (2 * d->z);
    d->z = nz;
    d->ox = cx - vw / (2 * nz);
    d->oy = cy - vh / (2 * nz);
    d->hover = 0;
    update_scroll(w, d);
    inval_view(w);
    text_caret(w, d);
}

static void scroll_to(WINDOW *w, PD *d, int nx, int ny)
{
    int ox = d->ox, oy = d->oy;
    d->ox = nx; d->oy = ny;
    update_scroll(w, d);
    if (d->ox != ox || d->oy != oy) { inval_view(w); text_caret(w, d); }
}

static void copy_sel(PD *d)
{
    IMAGE *c;
    if (!d->sel) return;
    if (d->flt) c = img_copy(d->flt, 0, 0, d->flt->w, d->flt->h);
    else c = img_copy(d->cv, d->sx, d->sy, d->sw, d->sh);
    if (c) clip_setimage(c); else wm_beep();
}

static void clear_sel(WINDOW *w, PD *d)
{
    GSTATE gs;
    if (!d->sel) return;
    if (d->flt) { img_free(d->flt); d->flt = NULL; }
    else {
        snapshot(d);
        g_save(&gs);
        g_target(d->cv);
        g_fill(d->sx, d->sy, d->sw, d->sh, d->bg);
        g_restore(&gs);
    }
    d->dirty = 1;
    inval_canvas(w, d, d->sx, d->sy, d->sw, d->sh);
    d->sel = 0;
    refresh(w, d);
}

static void paste(WINDOW *w, PD *d)
{
    IMAGE *c = clip_getimage(), *n;
    if (!c) return;
    finish_pending(w, d);
    n = to_packed(c);
    if (!n) { no_memory(w); return; }
    snapshot(d);
    d->flt = n;
    d->sx = d->ox; d->sy = d->oy; d->sw = n->w; d->sh = n->h;
    d->sel = 1;
    if (d->tool != T_PICK && d->tool != T_SCISSORS) {
        d->tool = T_PICK;
        wm_invalrect(w, TB_X, TB_Y, 2 * TB_CW + 1, 9 * TB_CH + 1);
    }
    refresh(w, d);
}

static void sel_op(WINDOW *w, PD *d, int op)
{
    IMAGE *im;
    int x, y, ww, hh, i, j, a, b;
    if (!d->sel) return;
    if (d->flt) { im = d->flt; x = y = 0; ww = im->w; hh = im->h; }
    else { snapshot(d); im = d->cv; x = d->sx; y = d->sy; ww = d->sw; hh = d->sh; }
    wm_busy(1);
    for (j = 0; j < hh; j++) {
        if (op == CM_FLIPH) {
            for (i = 0; i < ww / 2; i++) {
                a = img_get(im, x + i, y + j); b = img_get(im, x + ww - 1 - i, y + j);
                img_set(im, x + i, y + j, b); img_set(im, x + ww - 1 - i, y + j, a);
            }
        } else if (op == CM_FLIPV) {
            if (j >= hh / 2) break;
            for (i = 0; i < ww; i++) {
                a = img_get(im, x + i, y + j); b = img_get(im, x + i, y + hh - 1 - j);
                img_set(im, x + i, y + j, b); img_set(im, x + i, y + hh - 1 - j, a);
            }
        } else {
            for (i = 0; i < ww; i++) img_set(im, x + i, y + j, img_get(im, x + i, y + j) ^ 15);
        }
    }
    wm_busy(0);
    d->dirty = 1;
    inval_canvas(w, d, d->sx, d->sy, d->sw, d->sh);
}

static void do_undo(WINDOW *w, PD *d)
{
    IMAGE *t;
    if (d->drag) { cancel_op(w, d); return; }
    if (d->txt) { text_discard(w, d); return; }
    if (d->pn || d->cph) { d->pn = 0; d->cph = 0; refresh(w, d); return; }
    if (d->flt) { img_free(d->flt); d->flt = NULL; }
    d->sel = 0;
    refresh(w, d);
    if (!d->undook || !d->undo) return;
    t = d->cv; d->cv = d->undo; d->undo = t;
    d->dirty = 1;
    inval_view(w);
}

static void fill_all(WINDOW *w, PD *d, int replace)
{
    int x, y;
    finish_pending(w, d);
    snapshot(d);
    wm_busy(1);
    for (y = 0; y < d->cv->h; y++)
        for (x = 0; x < d->cv->w; x++)
            if (!replace || img_get(d->cv, x, y) == d->fg) img_set(d->cv, x, y, d->bg);
    wm_busy(0);
    d->dirty = 1;
    inval_view(w);
}

static void vp_paint(void *ctx)
{
    PD *d = (PD *)ctx;
    g_fill(0, 0, SCR_W, SCR_H, C_BLACK);
    g_image(d->cv, 0, 0);
}

static void view_picture(WINDOW *w, PD *d)
{
    RECT r;
    EVENT e;
    finish_pending(w, d);
    r_set(&r, 0, 0, SCR_W, SCR_H);
    wm_hide_cursor(1);
    wm_overlay(&r, vp_paint, d);
    for (;;) {
        if (wm_quit || !wm_isvalid(w)) break;
        if (!wm_pump_ev(&e)) continue;
        if (e.type == EV_KEY || e.type == EV_LDOWN || e.type == EV_RDOWN || e.type == EV_LDBL || e.type == EV_ALTUP) break;
    }
    wm_overlay(NULL, NULL, d);
    wm_hide_cursor(0);
}

static void set_colour(WINDOW *w, PD *d, int c, int back)
{
    if (back) d->bg = c; else d->fg = c;
    wm_invalrect(w, 0, wm_ch(w) - PALH, VX, PALH);
    wm_invalrect(w, TB_X, TB_Y + 2 * TB_CH, 2 * TB_CW + 1, TB_CH + 1);
    if (d->txt && !back) { text_render(d); refresh(w, d); }
}

static void command(WINDOW *w, PD *d, int id)
{
    char p[100];
    int f;
    if (d->drag) cancel_op(w, d);
    switch (id) {
    case CM_NEW:
        if (!ask_save(w, d)) return;
        if (new_image(w, d, d->defw, d->defh, 0)) { d->path[0] = 0; d->dirty = 0; set_title(w, d); }
        break;
    case CM_OPEN:
        if (!ask_save(w, d)) return;
        str_ncpy(p, d->path, sizeof(p));
        if (p[0]) *(char *)path_file(p) = 0;
        if (p[0]) strcat(p, "*.BMP");
        if (filedlg(w, "Open", p, filt, 0) == IDOK && wm_isvalid(w)) load_file(w, d, p);
        break;
    case CM_SAVE: do_save(w, d, 0); break;
    case CM_SAVEAS: do_save(w, d, 1); break;
    case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); break;
    case CM_UNDO: do_undo(w, d); break;
    case CM_CUT: if (d->sel) { copy_sel(d); clear_sel(w, d); } break;
    case CM_COPY: copy_sel(d); break;
    case CM_PASTE: paste(w, d); break;
    case CM_CLEAR: clear_sel(w, d); break;
    case CM_ZIN: set_zoom(w, d, d->z * 2); break;
    case CM_ZOUT: set_zoom(w, d, d->z / 2); break;
    case CM_VIEWPIC: view_picture(w, d); break;
    case CM_GRID: d->grid = !d->grid; if (d->z >= 4) inval_view(w); break;
    case CM_TREG: case CM_TBOLD: case CM_TITAL: case CM_TUL: case CM_FONTS:
        f = d->font;
        if (id == CM_TREG) f &= ~(FS_BOLD | FS_ITALIC | FS_ULINE);
        else if (id == CM_TBOLD) f ^= FS_BOLD;
        else if (id == CM_TITAL) { if (!font_stroked(f)) f ^= FS_ITALIC; }
        else if (id == CM_TUL) f ^= FS_ULINE;
        else if (fontdlg(w, &f) != IDOK || !wm_isvalid(w)) return;
        d->font = f;
        ini_setint(cfg, "Paint", "Font", d->font);
        if (d->txt) {
            if (!text_render(d)) { wm_beep(); }
            refresh(w, d);
            text_caret(w, d);
        }
        break;
    case CM_FLIPH: case CM_FLIPV: case CM_INV: sel_op(w, d, id); break;
    case CM_ATTR: image_attr(w, d); break;
    case CM_ABOUT: aboutbox(w, apptitle, "Paintbrush for WRLDi486.\nDraw with the mouse; the right button uses the background colour.", w->icon); break;
    }
}

static void init_menu(PD *d)
{
    int s = d->sel != 0, st = d->font & (FS_BOLD | FS_ITALIC | FS_ULINE);
    menu_gray(m_bar, CM_UNDO, !(d->txt || d->pn || d->cph || d->flt || (d->undook && d->undo)));
    menu_gray(m_bar, CM_CUT, !s);
    menu_gray(m_bar, CM_COPY, !s);
    menu_gray(m_bar, CM_CLEAR, !s);
    menu_gray(m_bar, CM_PASTE, clip_getimage() == NULL);
    menu_gray(m_bar, CM_ZIN, d->z >= 8);
    menu_gray(m_bar, CM_ZOUT, d->z <= 1);
    menu_check(m_bar, CM_GRID, d->grid);
    menu_check(m_bar, CM_TREG, st == 0);
    menu_check(m_bar, CM_TBOLD, (st & FS_BOLD) != 0);
    menu_check(m_bar, CM_TITAL, (st & FS_ITALIC) != 0);
    menu_check(m_bar, CM_TUL, (st & FS_ULINE) != 0);
    menu_gray(m_bar, CM_TITAL, font_stroked(d->font));
    menu_gray(m_bar, CM_FLIPH, !s);
    menu_gray(m_bar, CM_FLIPV, !s);
    menu_gray(m_bar, CM_INV, !s);
}

/* ------------------------------------------------------------ mouse */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void constrain(PD *d, int *x, int *y)
{
    int dx = *x - d->x0, dy = *y - d->y0, m;
    if (!(kb_shift & KS_SHIFT)) return;
    if (d->tool == T_LINE) {
        if (abs(dx) > 2 * abs(dy)) *y = d->y0;
        else if (abs(dy) > 2 * abs(dx)) *x = d->x0;
        else { m = abs(dx) < abs(dy) ? abs(dx) : abs(dy); *x = d->x0 + (dx < 0 ? -m : m); *y = d->y0 + (dy < 0 ? -m : m); }
        return;
    }
    m = abs(dx) < abs(dy) ? abs(dx) : abs(dy);
    *x = d->x0 + (dx < 0 ? -m : m);
    *y = d->y0 + (dy < 0 ? -m : m);
}

static void view_down(WINDOW *w, PD *d, int cx, int cy, int btn)
{
    int t = d->tool, tol;
    GSTATE gs;
    d->dcol = btn == 1 ? d->fg : d->bg;
    d->ocol = btn == 1 ? d->bg : d->fg;
    if (t != T_TEXT) text_commit(w, d);
    if (t != T_PICK && t != T_SCISSORS) float_commit(w, d);
    switch (t) {
    case T_SCISSORS: case T_PICK:
        if (d->sel && cx >= d->sx && cy >= d->sy && cx < d->sx + d->sw && cy < d->sy + d->sh) {
            if (!d->flt && !lift(w, d, (kb_shift & KS_CTRL) != 0)) return;
            d->op = OP_MOVE; d->mvx = cx - d->sx; d->mvy = cy - d->sy;
        } else {
            float_commit(w, d);
            d->op = OP_MARQUEE;
            d->x0 = d->x1 = clampi(cx, 0, d->cv->w - 1);
            d->y0 = d->y1 = clampi(cy, 0, d->cv->h - 1);
        }
        break;
    case T_AIR:
        snapshot(d);
        d->op = OP_FREE; d->lastx = cx; d->lasty = cy;
        d->spraying = 1;
        spray(w, d, cx, cy);
        set_timer(w, d);
        break;
    case T_TEXT:
        text_commit(w, d);
        if (cx < 0 || cy < 0 || cx >= d->cv->w || cy >= d->cv->h) return;
        d->txt = 1; d->tx = cx; d->ty = cy; d->tlen = 0; d->tbuf[0] = 0;
        refresh(w, d);
        text_caret(w, d);
        return;
    case T_CERASE: case T_ERASE: case T_BRUSH:
        snapshot(d);
        d->op = OP_FREE; d->lastx = cx; d->lasty = cy;
        stroke(w, d, cx, cy, cx, cy);
        break;
    case T_ROLLER:
        if (cx < 0 || cy < 0 || cx >= d->cv->w || cy >= d->cv->h) return;
        if (img_get(d->cv, cx, cy) == d->dcol) return;
        snapshot(d);
        wm_busy(1);
        g_save(&gs);
        g_target(d->cv);
        g_floodfill(cx, cy, d->dcol);
        g_restore(&gs);
        wm_busy(0);
        d->dirty = 1;
        inval_view(w);
        return;
    case T_CURVE:
        if (btn == 2 && d->cph) { d->cph = 0; refresh(w, d); return; }
        if (!d->cph) {
            int i;
            for (i = 0; i < 4; i++) { d->cp[i * 2] = cx; d->cp[i * 2 + 1] = cy; }
            d->ccol = d->dcol;
        } else if (d->cph == 1) { d->cp[2] = d->cp[4] = cx; d->cp[3] = d->cp[5] = cy; }
        else { d->cp[4] = cx; d->cp[5] = cy; }
        d->op = OP_CURVE;
        break;
    case T_POLY: case T_FPOLY:
        tol = (3 + d->z - 1) / d->z;
        if (!d->pn) {
            d->pts[0] = d->pts[2] = cx; d->pts[1] = d->pts[3] = cy;
            d->pn = 2; d->ptool = t; d->pcol = d->dcol; d->pocol = d->ocol;
        } else if (d->pn >= 3 && abs(cx - d->pts[0]) <= tol && abs(cy - d->pts[1]) <= tol) {
            poly_finish(w, d);
            return;
        } else if (d->pn < MAXPTS) {
            d->pts[d->pn * 2] = cx; d->pts[d->pn * 2 + 1] = cy; d->pn++;
        }
        d->op = OP_POLY;
        break;
    default:
        d->op = OP_SHAPE;
        d->x0 = d->x1 = cx; d->y0 = d->y1 = cy;
        break;
    }
    if (d->op != OP_NONE) d->drag = btn;
    refresh(w, d);
}

static void view_move(WINDOW *w, PD *d, int cx, int cy)
{
    switch (d->op) {
    case OP_MARQUEE:
        d->x1 = clampi(cx, 0, d->cv->w - 1);
        d->y1 = clampi(cy, 0, d->cv->h - 1);
        break;
    case OP_MOVE:
        if (d->sx == cx - d->mvx && d->sy == cy - d->mvy) return;
        d->sx = cx - d->mvx; d->sy = cy - d->mvy;
        break;
    case OP_FREE:
        if (cx == d->lastx && cy == d->lasty) return;
        if (d->tool == T_AIR) spray(w, d, cx, cy);
        else stroke(w, d, d->lastx, d->lasty, cx, cy);
        d->lastx = cx; d->lasty = cy;
        return;
    case OP_SHAPE:
        constrain(d, &cx, &cy);
        if (cx == d->x1 && cy == d->y1) return;
        d->x1 = cx; d->y1 = cy;
        break;
    case OP_CURVE:
        if (!d->cph) { d->cp[6] = cx; d->cp[7] = cy; d->cp[2] = d->cp[0]; d->cp[3] = d->cp[1]; d->cp[4] = cx; d->cp[5] = cy; }
        else if (d->cph == 1) { d->cp[2] = d->cp[4] = cx; d->cp[3] = d->cp[5] = cy; }
        else { d->cp[4] = cx; d->cp[5] = cy; }
        break;
    case OP_POLY:
        d->pts[d->pn * 2 - 2] = cx; d->pts[d->pn * 2 - 1] = cy;
        break;
    default: return;
    }
    refresh(w, d);
}

static void view_up(WINDOW *w, PD *d)
{
    GSTATE gs;
    int t;
    switch (d->op) {
    case OP_MARQUEE:
        if (d->x0 > d->x1) { t = d->x0; d->x0 = d->x1; d->x1 = t; }
        if (d->y0 > d->y1) { t = d->y0; d->y0 = d->y1; d->y1 = t; }
        d->sel = (d->x1 > d->x0 || d->y1 > d->y0);
        d->sx = d->x0; d->sy = d->y0; d->sw = d->x1 - d->x0 + 1; d->sh = d->y1 - d->y0 + 1;
        break;
    case OP_FREE:
        if (d->spraying) { d->spraying = 0; set_timer(w, d); }
        break;
    case OP_SHAPE:
        snapshot(d);
        g_save(&gs);
        g_target(d->cv);
        pnt_pen_canvas();
        preview_shape(d);
        g_restore(&gs);
        d->dirty = 1;
        break;
    case OP_CURVE:
        if (!d->cph) d->cph = (d->cp[0] != d->cp[6] || d->cp[1] != d->cp[7]) ? 1 : 0;
        else if (d->cph == 1) d->cph = 2;
        else {
            d->op = OP_NONE;
            curve_commit(w, d);
        }
        break;
    }
    d->op = OP_NONE;
    d->drag = 0;
    refresh(w, d);
}

static void ui_down(WINDOW *w, PD *d, int x, int y, int btn, int dbl)
{
    int i, yy, y0 = wm_ch(w) - PALH;
    if (x >= TB_X && x <= TB_X + 2 * TB_CW && y >= TB_Y && y <= TB_Y + 9 * TB_CH) {
        if (btn != 1) return;
        i = ((y - TB_Y) / TB_CH) * 2 + ((x - TB_X) / TB_CW > 1 ? 1 : (x - TB_X) / TB_CW);
        if (i < 0 || i >= NTOOLS) return;
        if (dbl && i == d->tool) {
            if (i == T_ERASE) fill_all(w, d, 0);
            else if (i == T_CERASE) fill_all(w, d, 1);
            return;
        }
        select_tool(w, d, i);
        return;
    }
    if (x >= TB_X && x <= TB_X + 2 * TB_CW && y >= LW_Y && y < LW_Y + LW_H) {
        if (btn != 1) return;
        yy = LW_Y + 2;
        for (i = 0; i < NWID; i++) {
            if (y < yy + widths[i] + 4 || i == NWID - 1) {
                if (i != d->lwi) {
                    d->lwi = i;
                    wm_invalrect(w, TB_X, LW_Y, 2 * TB_CW + 1, LW_H);
                    refresh(w, d);
                }
                return;
            }
            yy += widths[i] + 4;
        }
        return;
    }
    if (y >= y0 + 4 && y < y0 + 41) {
        for (i = 0; i < 16; i++) {
            int px = VX - 1 + (i % 8) * 22, py = y0 + 4 + (i / 8) * 18;
            if (x >= px && x < px + 23 && y >= py && y < py + 19) { set_colour(w, d, palorder[i], btn == 2); return; }
        }
    }
}

static void update_hover(WINDOW *w, PD *d, int x, int y)
{
    int on = (d->tool == T_ERASE || d->tool == T_CERASE) && in_view(w, x, y) && active == w;
    int cx = s2c(x, VX, d->ox, d->z), cy = s2c(y, VY, d->oy, d->z);
    if (on == d->hover && (!on || (cx == d->hx && cy == d->hy))) return;
    d->hover = on; d->hx = cx; d->hy = cy;
    refresh(w, d);
    set_timer(w, d);
}

static void update_cursor(WINDOW *w, PD *d, int x, int y)
{
    int c = CUR_ARROW, cx, cy;
    if (in_view(w, x, y) || d->drag) {
        c = d->tool == T_TEXT ? CUR_IBEAM : CUR_CROSS;
        cx = s2c(x, VX, d->ox, d->z); cy = s2c(y, VY, d->oy, d->z);
        if ((d->tool == T_PICK || d->tool == T_SCISSORS) && (d->op == OP_MOVE ||
            (d->sel && !d->drag && cx >= d->sx && cy >= d->sy && cx < d->sx + d->sw && cy < d->sy + d->sh))) c = CUR_MOVE;
    }
    w->cursor = c;
}

static void mouse_down(WINDOW *w, PD *d, int x, int y, int btn, int dbl)
{
    if (d->drag) return;
    if (in_view(w, x, y)) view_down(w, d, s2c(x, VX, d->ox, d->z), s2c(y, VY, d->oy, d->z), btn);
    else ui_down(w, d, x, y, btn, dbl);
    update_cursor(w, d, x, y);
}

/* ------------------------------------------------------------ window procedure */
static long paint_proc(WINDOW *w, int msg, int a, long b)
{
    PD *d = (PD *)w->data;
    int x = a, y = (int)b, vw, vh;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("PAINT");
        w->minw = 300;
        w->minh = 2 * M_FRAME + M_CAPTION + LW_Y + LW_H + PALH + 6;
        ctl_add(w, CT_HSCROLL, ID_HS, 0, 0, 100, 17, "", CF_NOFOCUS);
        ctl_add(w, CT_VSCROLL, ID_VS, 0, 0, 17, 100, "", CF_NOFOCUS);
        layout(w, d);
        set_title(w, d);
        return 0;
    case WM_SIZE:
        if (wm_cw(w) > 0) layout(w, d);
        text_caret(w, d);
        return 0;
    case WM_PAINT:
        paint_tools(d);
        paint_widths(d);
        paint_palette(w, d);
        paint_view(w, d);
        g_fill(wm_cw(w) - 16, wm_ch(w) - PALH - 16, 16, 16, SYSC(SC_BTNFACE));
        return 1;
    case WM_LBUTTONDOWN:
        mouse_down(w, d, x, y, 1, 0);
        return 1;
    case WM_LBUTTONDBLCLK:
        if (d->drag) return 1;
        if (in_view(w, x, y)) {
            if ((d->tool == T_POLY || d->tool == T_FPOLY) && d->pn) { poly_finish(w, d); return 1; }
            return 0;
        }
        mouse_down(w, d, x, y, 1, 1);
        return 1;
    case WM_RBUTTONDOWN:
        if (d->drag) return 1;
        wm_capture(w);
        mouse_down(w, d, x, y, 2, 0);
        if (!d->drag) wm_capture(NULL);
        return 1;
    case WM_MOUSEMOVE:
        if (d->drag && !(ms_b & (d->drag == 1 ? 1 : 2))) { view_up(w, d); if (d->drag == 0) wm_capture(NULL); }
        if (d->drag) view_move(w, d, s2c(x, VX, d->ox, d->z), s2c(y, VY, d->oy, d->z));
        update_hover(w, d, x, y);
        update_cursor(w, d, x, y);
        return 1;
    case WM_LBUTTONUP:
        if (d->drag == 1) view_up(w, d);
        update_cursor(w, d, x, y);
        return 1;
    case WM_RBUTTONUP:
        if (d->drag == 2) { view_up(w, d); wm_capture(NULL); }
        update_cursor(w, d, x, y);
        return 1;
    case WM_TIMER:
        if (d->spraying && d->drag) spray(w, d, d->lastx, d->lasty);
        if (d->hover) {
            RECT cl;
            wm_client(w, &cl);
            if (!in_view(w, ms_x - cl.l, ms_y - cl.t) || active != w) { d->hover = 0; refresh(w, d); set_timer(w, d); }
        }
        return 1;
    case WM_KEY:
        if (d->drag) { if (a == K_ESC) cancel_op(w, d); return 1; }
        if (d->txt && ((a >= 32 && a < 256 && a != 127) || a == K_BS || a == K_ENTER)) { text_key(w, d, a); return 1; }
        view_size(w, &vw, &vh);
        switch (a) {
        case 26: command(w, d, CM_UNDO); return 1;
        case 24: command(w, d, CM_CUT); return 1;
        case 3: command(w, d, CM_COPY); return 1;
        case 22: command(w, d, CM_PASTE); return 1;
        case 19: command(w, d, CM_SAVE); return 1;
        case 14: command(w, d, CM_ZIN); return 1;
        case 15: command(w, d, CM_ZOUT); return 1;
        case 16: command(w, d, CM_VIEWPIC); return 1;
        case K_DEL: command(w, d, CM_CLEAR); return 1;
        case K_ESC:
            if (d->txt) text_commit(w, d);
            else if (d->pn || d->cph) { d->pn = 0; d->cph = 0; refresh(w, d); }
            else float_commit(w, d);
            return 1;
        case K_LEFT: scroll_to(w, d, d->ox - sstep(d), d->oy); return 1;
        case K_RIGHT: scroll_to(w, d, d->ox + sstep(d), d->oy); return 1;
        case K_UP: scroll_to(w, d, d->ox, d->oy - sstep(d)); return 1;
        case K_DOWN: scroll_to(w, d, d->ox, d->oy + sstep(d)); return 1;
        case K_PGUP: scroll_to(w, d, d->ox, d->oy - vh / d->z); return 1;
        case K_PGDN: scroll_to(w, d, d->ox, d->oy + vh / d->z); return 1;
        case K_HOME: scroll_to(w, d, 0, 0); return 1;
        case K_END: scroll_to(w, d, d->cv->w, d->cv->h); return 1;
        }
        return 0;
    case WM_COMMAND:
        if (a == ID_HS || a == ID_VS) {
            CONTROL *c = ctl_find(w, a);
            int mx, st = sstep(d);
            if (!c || b != CN_CHANGE) return 1;
            view_size(w, &vw, &vh);
            if (a == ID_HS) {
                mx = d->cv->w - vw / d->z; if (mx < 0) mx = 0;
                d->ox = c->sb.pos * st; if (d->ox > mx) d->ox = mx;
            } else {
                mx = d->cv->h - vh / d->z; if (mx < 0) mx = 0;
                d->oy = c->sb.pos * st; if (d->oy > mx) d->oy = mx;
            }
            inval_view(w);
            text_caret(w, d);
            return 1;
        }
        command(w, d, a);
        return 1;
    case WM_INITMENU:
        init_menu(d);
        return 0;
    case WM_ACTIVATE:
        if (!a && d->hover) { d->hover = 0; refresh(w, d); set_timer(w, d); }
        return 0;
    case WM_SETTINGS:
        wm_invalidate(w);
        return 0;
    case WM_CLOSE:
        if (ask_save(w, d)) wm_destroy(w);
        return 1;
    case WM_QUERYEND:
        if (!ask_save(w, d)) return 0;
        d->dirty = 0;
        return 1;
    case WM_SAVESTATE:
        if (d->path[0]) {
            char far *buf = (char far *)MK_FP((unsigned)((unsigned long)b >> 16), (unsigned)b);
            str_ncpy(buf, d->path, 128);
        }
        return 1;
    case WM_DESTROY:
        wm_settimer(w, 0);
        if (d) {
            if (d->cv) img_free(d->cv);
            if (d->undo) img_free(d->undo);
            if (d->flt) img_free(d->flt);
            if (d->timg) img_free(d->timg);
            if (d->rowbuf) farfree(d->rowbuf);
            free(d);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *paint_main(const char *args)
{
    PD *d;
    WINDOW *w;
    char p[100];
    int i, n;
    d = (PD *)calloc(1, sizeof(PD));
    if (d) d->rowbuf = (BYTE far *)farmalloc(648L);
    if (d && d->rowbuf) d->cv = try_image(400, 300);
    if (!d || !d->rowbuf || !d->cv) {
        if (d) { if (d->rowbuf) farfree(d->rowbuf); free(d); }
        msgbox(active, "Not enough memory to run Paint.", apptitle, MB_OK | MB_ICONSTOP);
        return NULL;
    }
    d->tool = T_BRUSH; d->lwi = 2; d->fg = C_BLACK; d->bg = C_WHITE;
    d->z = 1; d->grid = 1;
    d->defw = 400; d->defh = 300;
    d->font = ini_getint(cfg, "Paint", "Font", FNT_SYSTEM);
    if ((d->font & 31) >= FNT_COUNT) d->font = FNT_SYSTEM;
    srand((unsigned)tick_ms());
    alloc_undo(d);
    w = wm_create("Paint", CW_DEFAULT, CW_DEFAULT, 500, 410, WS_OVERLAPPED, paint_proc, d, NULL);
    if (!w) {
        img_free(d->cv);
        if (d->undo) img_free(d->undo);
        farfree(d->rowbuf);
        free(d);
        return NULL;
    }
    p[0] = 0;
    if (args) {
        while (*args == ' ' || *args == '"') args++;
        str_ncpy(p, args, sizeof(p));
        n = strlen(p);
        while (n > 0 && (p[n - 1] == ' ' || p[n - 1] == '"' || p[n - 1] == '\r' || p[n - 1] == '\n')) p[--n] = 0;
        for (i = 0; p[i]; i++) if (p[i] == ' ') { p[i] = 0; break; }
    }
    if (p[0]) load_file(w, d, p);
    return w;
}

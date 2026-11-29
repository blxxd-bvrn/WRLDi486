/* CLOCK.C - Clock (analog / digital, like Windows 3.1 CLOCK.EXE) */
#include "wrld.h"
#include <math.h>

#define CM_ANALOG  101
#define CM_DIGITAL 102
#define CM_FONT    103
#define CM_NOTITLE 104
#define CM_SECONDS 105
#define CM_DATE    106
#define CM_ABOUT   107

typedef struct {
    int mode;                       /* 0 analog, 1 digital */
    int font;                       /* digital font (FONT() value) */
    int notitle, secs, date;
    int h, m, s;                    /* currently displayed time */
    int dd, mm, yy;                 /* currently displayed date */
    IMAGE *cache;                   /* bitmap-font digital text */
    char cstr[24];
    int cfont, ccol;
    int drag, dx, dy;
    int inmenu;
} CLK;

static MENUITEM m_set[] = {
    {"&Analog", CM_ANALOG, 0, NULL},
    {"&Digital", CM_DIGITAL, 0, NULL},
    {"-", 0, 0, NULL},
    {"Set &Font...", CM_FONT, 0, NULL},
    {"-", 0, 0, NULL},
    {"&No Title", CM_NOTITLE, 0, NULL},
    {"&Seconds", CM_SECONDS, 0, NULL},
    {"D&ate", CM_DATE, 0, NULL},
    {"-", 0, 0, NULL},
    {"A&bout Clock...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&Settings", 0, 0, m_set},
    {NULL, 0, 0, NULL}
};

static int sintab[60];
static int sininit;

static void init_sin(void)
{
    int i;
    if (sininit) return;
    for (i = 0; i < 60; i++) sintab[i] = (int)floor(sin(i * 3.14159265358979 / 30.0) * 1024.0 + 0.5);
    sininit = 1;
}

static int sn(int p) { return sintab[((p % 60) + 60) % 60]; }
static int cs(int p) { return sintab[((p + 15) % 60 + 60) % 60]; }

static void cpt(int cx, int cy, int r, int p, int *x, int *y)
{
    *x = cx + (int)((long)r * sn(p) / 1024L);
    *y = cy - (int)((long)r * cs(p) / 1024L);
}

/* ------------------------------------------------------------ geometry */
static void face_geom(WINDOW *w, int *cx, int *cy, int *r)
{
    int cw = wm_cw(w), ch = wm_ch(w), m = cw < ch ? cw : ch;
    *cx = cw / 2;
    *cy = ch / 2;
    *r = m / 2 - 3;
    if (*r < 8) *r = 8;
}

static void hand_poly(int cx, int cy, int r, int p, int lenp, int widp, int *xy)
{
    int L = (int)((long)r * lenp / 100), W = (int)((long)r * widp / 100), B = r / 10;
    int bx, by, px, py;
    if (W < 2) W = 2;
    cpt(cx, cy, L, p, &xy[0], &xy[1]);
    cpt(cx, cy, L / 5, p, &bx, &by);
    px = (int)((long)W * cs(p) / 1024L);       /* perpendicular (clockwise) */
    py = (int)((long)W * sn(p) / 1024L);
    xy[2] = bx + px; xy[3] = by + py;
    cpt(cx, cy, B, p + 30, &xy[4], &xy[5]);
    xy[6] = bx - px; xy[7] = by - py;
}

static void poly_bounds(int *xy, int n, RECT *r)
{
    int i;
    r->l = r->r = xy[0]; r->t = r->b = xy[1];
    for (i = 1; i < n; i++) {
        if (xy[i * 2] < r->l) r->l = xy[i * 2];
        if (xy[i * 2] > r->r) r->r = xy[i * 2];
        if (xy[i * 2 + 1] < r->t) r->t = xy[i * 2 + 1];
        if (xy[i * 2 + 1] > r->b) r->b = xy[i * 2 + 1];
    }
    r->l -= 2; r->t -= 2; r->r += 3; r->b += 3;
}

static void sec_rect(WINDOW *w, int s, RECT *rc)
{
    int cx, cy, r, xy[4];
    face_geom(w, &cx, &cy, &r);
    xy[0] = cx; xy[1] = cy;
    cpt(cx, cy, r * 88 / 100, s, &xy[2], &xy[3]);
    poly_bounds(xy, 2, rc);
}

/* ------------------------------------------------------------ analog painting */
static void paint_hand(int cx, int cy, int r, int p, int lenp, int widp)
{
    int xy[8];
    hand_poly(cx, cy, r, p, lenp, widp, xy);
    g_polygon(4, xy, C_TEAL, 1);
    g_polygon(4, xy, SYSC(SC_WINDOWTEXT), 0);
}

static void paint_analog(WINDOW *w, CLK *c)
{
    int cx, cy, r, i, x, y, sz, ds, hp, x2, y2;
    face_geom(w, &cx, &cy, &r);
    ds = r / 60 + 1;
    sz = r / 14 + 2;
    for (i = 0; i < 60; i++) {
        cpt(cx, cy, r - sz / 2 - 1, i, &x, &y);
        if (i % 5 == 0) {
            if (!g_visible(x - sz / 2, y - sz / 2, sz, sz)) continue;
            g_fill(x - sz / 2, y - sz / 2, sz, sz, C_TEAL);
            g_hline(x - sz / 2, y - sz / 2, sz, C_CYAN);
            g_vline(x - sz / 2, y - sz / 2, sz, C_CYAN);
            g_hline(x - sz / 2, y - sz / 2 + sz - 1, sz, C_BLACK);
            g_vline(x - sz / 2 + sz - 1, y - sz / 2, sz, C_BLACK);
        } else if (g_visible(x - 1, y - 1, ds + 1, ds + 1)) g_fill(x - ds / 2, y - ds / 2, ds, ds, SYSC(SC_WINDOWTEXT));
    }
    hp = (c->h % 12) * 5 + c->m / 12;
    if (!g_visible(cx - r, cy - r, 2 * r + 1, 2 * r + 1)) return;
    paint_hand(cx, cy, r, hp, 52, 10);
    paint_hand(cx, cy, r, c->m, 80, 8);
    if (c->secs) {
        cpt(cx, cy, r * 88 / 100, c->s, &x2, &y2);
        g_line(cx, cy, x2, y2, SYSC(SC_WINDOWTEXT));
    }
}

/* ------------------------------------------------------------ digital */
static void time_str(CLK *c, char *b)
{
    int h = c->h % 12;
    if (!h) h = 12;
    if (c->secs) sprintf(b, "%d:%02d:%02d %s", h, c->m, c->s, c->h < 12 ? "AM" : "PM");
    else sprintf(b, "%d:%02d %s", h, c->m, c->h < 12 ? "AM" : "PM");
}

static void date_str(CLK *c, char *b)
{
    sprintf(b, "%d/%d/%02d", c->mm, c->dd, c->yy % 100);
}

/* text rectangle of the digital time, and the font size to use */
static int digital_layout(WINDOW *w, CLK *c, const char *s, RECT *tr, int *font)
{
    int cw = wm_cw(w), ch = wm_ch(w), id = c->font & 31, st = c->font & FS_BOLD, sz, tw, th, avh;
    long w100;
    avh = c->date ? ch * 3 / 5 : ch * 4 / 5;
    if (font_stroked(id)) {
        w100 = t_width(FONT(id, 100, st), s);
        if (w100 <= 0) w100 = 1;
        sz = (int)((long)(cw - 12) * 100L / w100);
        if (sz > avh - 4) sz = avh - 4;
        if (sz > 250) sz = 250;
        if (sz < 8) sz = 8;
        *font = FONT(id, sz, st);
        tw = t_width(*font, s);
        th = t_height(*font);
    } else {
        int bw = t_width(id | st, s), bh = t_height(id | st);
        long k1, k2;
        if (bw < 1) bw = 1;
        k1 = (long)(cw - 12) * 256L / bw;
        k2 = (long)avh * 256L / bh;
        if (k2 < k1) k1 = k2;
        if (k1 < 256) k1 = 256;
        tw = (int)(bw * k1 / 256L);
        th = (int)(bh * k1 / 256L);
        *font = id | st;
    }
    tr->l = (cw - tw) / 2;
    tr->t = c->date ? (ch * 3 / 5 - th) / 2 + 2 : (ch - th) / 2;
    if (tr->t < 0) tr->t = 0;
    tr->r = tr->l + tw;
    tr->b = tr->t + th;
    return 1;
}

static void digital_inval(WINDOW *w, CLK *c)
{
    char s[24];
    RECT tr;
    int f;
    time_str(c, s);
    digital_layout(w, c, s, &tr, &f);
    wm_invalrect(w, 0, tr.t - 2, wm_cw(w), tr.b - tr.t + 6);
}

static void thick_text(int x, int y, const char *s, int f, int col)
{
    int t = ((f >> 8) & 0xFF) / 22 + 1, i, j;
    if (t > 5) t = 5;
    for (j = 0; j < t; j++)
        for (i = 0; i < t; i++) g_text(x + i, y + j, s, f, col);
}

static void paint_digital(WINDOW *w, CLK *c)
{
    char s[24];
    RECT tr;
    int f, i, col = SYSC(SC_WINDOWTEXT);
    time_str(c, s);
    digital_layout(w, c, s, &tr, &f);
    if (g_visible(tr.l - 2, tr.t - 2, tr.r - tr.l + 12, tr.b - tr.t + 6)) {
        if (font_stroked(f)) thick_text(tr.l, tr.t, s, f, col);
        else {
            if (!c->cache || strcmp(c->cstr, s) || c->cfont != f || c->ccol != col) {
                GSTATE gs;
                int bw = t_width(f, s), bh = t_height(f);
                if (c->cache) img_free(c->cache);
                c->cache = img_new(bw + 1, bh, 0, C_NONE);
                if (c->cache) {
                    g_save(&gs);
                    g_target(c->cache);
                    g_text(0, 0, s, f, col);
                    g_restore(&gs);
                }
                strcpy(c->cstr, s);
                c->cfont = f; c->ccol = col;
            }
            if (c->cache) g_imagescaled(c->cache, tr.l, tr.t, tr.r - tr.l, tr.b - tr.t);
        }
    }
    if (c->date) {
        int df = FONT(font_stroked(c->font) ? (c->font & 31) : FNT_SANSSERIF, 0, 0), sz, ch = wm_ch(w), cw = wm_cw(w);
        char d[24];
        date_str(c, d);
        sz = ch / 6;
        if (sz > 60) sz = 60;
        if (sz < 10) sz = 10;
        df = FONT(df & 31, sz, 0);
        i = t_width(df, d);
        if (i > cw - 8 && i > 0) { sz = (int)((long)sz * (cw - 8) / i); if (sz < 8) sz = 8; df = FONT(df & 31, sz, 0); i = t_width(df, d); }
        thick_text((cw - i) / 2, ch * 3 / 5 + (ch * 2 / 5 - t_height(df)) / 2, d, df, col);
    }
}

/* ------------------------------------------------------------ state */
static void set_title(WINDOW *w, CLK *c)
{
    char t[40], d[20];
    if (c->date && c->mode == 0) {
        date_str(c, d);
        sprintf(t, "Clock - %s", d);
        wm_settitle(w, t);
    } else wm_settitle(w, "Clock");
}

static void save_cfg(CLK *c)
{
    ini_setint(cfg, "Clock", "Mode", c->mode);
    ini_setint(cfg, "Clock", "Font", c->font);
    ini_setint(cfg, "Clock", "Seconds", c->secs);
    ini_setint(cfg, "Clock", "Date", c->date);
    ini_setint(cfg, "Clock", "NoTitle", c->notitle);
}

static void set_notitle(WINDOW *w, CLK *c, int on)
{
    wm_invalidate(w);
    c->notitle = on;
    if (on) { w->style &= ~WS_CAPTION; w->menu = NULL; }
    else { w->style |= WS_CAPTION; w->menu = m_bar; }
    wm_invalidate(w);
    if (w->cursor) w->cursor = CUR_ARROW;
}

static void read_time(CLK *c)
{
    struct time t;
    struct date d;
    gettime(&t);
    getdate(&d);
    c->h = t.ti_hour; c->m = t.ti_min; c->s = t.ti_sec;
    c->dd = d.da_day; c->mm = d.da_mon; c->yy = d.da_year;
}

static void tick(WINDOW *w, CLK *c)
{
    CLK o = *c;
    RECT a, b;
    read_time(c);
    if (o.h == c->h && o.m == c->m && o.s == c->s) return;
    if (o.dd != c->dd || o.mm != c->mm || o.yy != c->yy) {
        set_title(w, c);
        if (w->state != WST_MIN) wm_invalidate(w);
    }
    if (w->state == WST_MIN) {
        if (c->secs || o.m != c->m || o.h != c->h) wm_invalidate(w);
        return;
    }
    if (c->mode == 0) {
        if (o.m != c->m || o.h != c->h) {
            int cx, cy, r;
            face_geom(w, &cx, &cy, &r);
            wm_invalrect(w, cx - r, cy - r, 2 * r + 2, 2 * r + 2);
        } else if (c->secs) {
            sec_rect(w, o.s, &a);
            sec_rect(w, c->s, &b);
            wm_invalrect(w, a.l, a.t, a.r - a.l, a.b - a.t);
            wm_invalrect(w, b.l, b.t, b.r - b.l, b.b - b.t);
        }
    } else if (c->secs || o.m != c->m || o.h != c->h) digital_inval(w, c);
}

static void paint_icon(CLK *c)
{
    int i, x, y, hp, cx = 16, cy = 16;
    g_ellipse(0, 0, 32, 32, C_WHITE, 1);
    g_ellipse(0, 0, 32, 32, C_BLACK, 0);
    for (i = 0; i < 60; i += 5) {
        cpt(cx, cy, 13, i, &x, &y);
        g_fill(x - (i % 15 == 0), y - (i % 15 == 0), 1 + (i % 15 == 0), 1 + (i % 15 == 0), C_TEAL);
        if (i % 15) g_pixel(x, y, C_BLACK);
    }
    hp = (c->h % 12) * 5 + c->m / 12;
    cpt(cx, cy, 7, hp, &x, &y);
    g_thickline(cx, cy, x, y, C_TEAL, 2);
    cpt(cx, cy, 11, c->m, &x, &y);
    g_line(cx, cy, x, y, C_BLACK);
    if (c->secs) {
        cpt(cx, cy, 12, c->s, &x, &y);
        g_line(cx, cy, x, y, C_RED);
    }
    g_pixel(cx, cy, C_BLACK);
}

static long proc(WINDOW *w, int msg, int a, long b)
{
    CLK *c = (CLK *)w->data;
    int f;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("CLOCK");
        w->bg = BG_NONE;
        return 0;
    case WM_PAINT:
        g_fill(0, 0, wm_cw(w), wm_ch(w), SYSC(SC_WINDOW));
        if (c->mode == 0) paint_analog(w, c); else paint_digital(w, c);
        return 1;
    case WM_PAINTICON:
        paint_icon(c);
        return 1;
    case WM_TIMER:
        tick(w, c);
        return 1;
    case WM_SIZE:
        wm_invalidate(w);
        return 0;
    case WM_SETTINGS:
        wm_invalidate(w);
        return 0;
    case WM_INITMENU:
        menu_check(m_bar, CM_ANALOG, c->mode == 0);
        menu_check(m_bar, CM_DIGITAL, c->mode == 1);
        menu_check(m_bar, CM_SECONDS, c->secs);
        menu_check(m_bar, CM_DATE, c->date);
        menu_check(m_bar, CM_NOTITLE, c->notitle);
        menu_gray(m_bar, CM_FONT, c->mode == 0);
        return 0;
    case WM_COMMAND:
        switch (a) {
        case CM_ANALOG: case CM_DIGITAL:
            c->mode = (a == CM_DIGITAL);
            set_title(w, c);
            wm_invalidate(w);
            break;
        case CM_FONT:
            f = c->font;
            if (fontdlg(w, &f) == IDOK && wm_isvalid(w)) {
                c->font = f & (31 | FS_BOLD);
                wm_invalidate(w);
            }
            break;
        case CM_NOTITLE: set_notitle(w, c, !c->notitle); break;
        case CM_SECONDS: c->secs = !c->secs; wm_invalidate(w); break;
        case CM_DATE: c->date = !c->date; set_title(w, c); wm_invalidate(w); break;
        case CM_ABOUT:
            aboutbox(w, "Clock", "Analog and digital clock.\nDouble-click the clock to show or hide the title bar.", w->icon);
            break;
        default: return 0;
        }
        if (wm_isvalid(w)) save_cfg(c);
        return 1;
    case WM_LBUTTONDBLCLK:
        set_notitle(w, c, !c->notitle);
        save_cfg(c);
        c->drag = 0;
        return 1;
    case WM_LBUTTONDOWN:
        if (c->notitle && w->state == WST_NORMAL) {
            c->drag = 1;
            c->dx = ms_x - w->r.l;
            c->dy = ms_y - w->r.t;
        }
        return 1;
    case WM_MOUSEMOVE:
        if (c->drag && (ms_b & 1)) {
            int nx = ms_x - c->dx, ny = ms_y - c->dy;
            if (nx != w->r.l || ny != w->r.t) wm_setrect(w, nx, ny, w->r.r - w->r.l, w->r.b - w->r.t);
        } else c->drag = 0;
        return 1;
    case WM_LBUTTONUP:
        c->drag = 0;
        return 1;
    case WM_KEY:
        if (c->notitle && a == K_ESC) { set_notitle(w, c, 0); save_cfg(c); return 1; }
        return 0;
    case WM_DESTROY:
        if (c) {
            if (c->cache) img_free(c->cache);
            free(c);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *clock_main(const char *args)
{
    CLK *c;
    WINDOW *w;
    (void)args;
    init_sin();
    c = (CLK *)calloc(1, sizeof(CLK));
    if (!c) { msgbox(active, "Not enough memory to run Clock.", "Clock", MB_OK | MB_ICONSTOP); return NULL; }
    c->mode = ini_getint(cfg, "Clock", "Mode", 0) ? 1 : 0;
    c->font = ini_getint(cfg, "Clock", "Font", FNT_SANSSERIF | FS_BOLD) & (31 | FS_BOLD);
    if ((c->font & 31) >= FNT_COUNT) c->font = FNT_SANSSERIF;
    c->secs = ini_getint(cfg, "Clock", "Seconds", 1) ? 1 : 0;
    c->date = ini_getint(cfg, "Clock", "Date", 1) ? 1 : 0;
    read_time(c);
    w = wm_create("Clock", CW_DEFAULT, CW_DEFAULT, 210, 236, WS_OVERLAPPED, proc, c, NULL);
    if (!w) { free(c); return NULL; }
    w->minw = 120;
    set_title(w, c);
    if (ini_getint(cfg, "Clock", "NoTitle", 0)) set_notitle(w, c, 1);
    wm_settimer(w, 250);
    return w;
}

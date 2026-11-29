/* CHARMAP.C - Character Map (like Windows 3.1 CHARMAP.EXE) */
#include "wrld.h"

#define GX 8
#define GY 40
#define CW 15
#define CH 20
#define GW (32 * CW + 1)
#define GH (8 * CH + 1)
#define MAGW 44
#define MAGH 48
#define CLW 583
#define CLH 238

#define ID_FONT   10
#define ID_EDIT   11
#define ID_CLOSE  12
#define ID_SELECT 13
#define ID_COPY   14
#define ID_GRID   15

typedef struct {
    int font, sel, pressed;
    IMAGE *mag;
} CM;

static int grid_font(int id) { return font_stroked(id) ? FONT(id, 14, 0) : id; }

static void cell_xy(int c, int *x, int *y)
{
    *x = GX + (c & 31) * CW;
    *y = GY + (c >> 5) * CH;
}

static void mag_xy(int c, int *x, int *y)
{
    cell_xy(c, x, y);
    *x += CW / 2 - MAGW / 2;
    *y += CH / 2 - MAGH / 2;
    if (*x < GX) *x = GX;
    if (*x > GX + GW - MAGW) *x = GX + GW - MAGW;
    if (*y < GY) *y = GY;
    if (*y > GY + GH - MAGH) *y = GY + GH - MAGH;
}

static void render_mag(CM *d)
{
    GSTATE gs;
    IMAGE *tmp;
    int f, cw, ch, s, sy, iw = MAGW - 4, ih = MAGH - 4;
    if (!d->mag) return;
    g_save(&gs);
    g_target(d->mag);
    g_fill(0, 0, iw, ih, C_WHITE);
    if (font_stroked(d->font)) {
        f = FONT(d->font, 30, 0);
        cw = t_charw(f, d->sel);
        g_char((iw - cw) / 2, (ih - t_height(f)) / 2, d->sel, f, C_BLACK);
    } else {
        f = d->font;
        cw = t_charw(f, d->sel);
        ch = t_height(f);
        if (cw < 1) cw = 1;
        s = iw / cw;
        sy = ih / ch;
        if (sy < s) s = sy;
        if (s > 4) s = 4;
        if (s < 1) s = 1;
        tmp = img_new(cw, ch, 0, C_WHITE);
        if (tmp) {
            g_target(tmp);
            g_char(0, 0, d->sel, f, C_BLACK);
            g_target(d->mag);
            g_imagescaled(tmp, (iw - cw * s) / 2, (ih - ch * s) / 2, cw * s, ch * s);
            img_free(tmp);
        }
    }
    g_restore(&gs);
}

static void inval_sel(WINDOW *w, CM *d)
{
    int x, y;
    cell_xy(d->sel, &x, &y);
    wm_invalrect(w, x - 2, y - 2, CW + 5, CH + 5);
    if (d->pressed) {
        mag_xy(d->sel, &x, &y);
        wm_invalrect(w, x, y, MAGW, MAGH);
    }
    wm_invalrect(w, GX, GY + GH + 6, CLW - 2 * GX, 24);
}

static void set_sel(WINDOW *w, CM *d, int c)
{
    if (c < 0) c = 0;
    if (c > 255) c = 255;
    if (c == d->sel) return;
    inval_sel(w, d);
    d->sel = c;
    render_mag(d);
    inval_sel(w, d);
}

static void set_pressed(WINDOW *w, CM *d, int p)
{
    if (p == d->pressed) return;
    if (d->pressed) inval_sel(w, d);
    d->pressed = p;
    if (p) inval_sel(w, d);
}

static void append(WINDOW *w, CM *d)
{
    char buf[260];
    char *t = ctl_gettext(w, ID_EDIT);
    CONTROL *c;
    int n = strlen(t);
    if (d->sel == 0 || n >= 255) { wm_beep(); return; }
    strcpy(buf, t);
    buf[n] = (char)d->sel;
    buf[n + 1] = 0;
    ctl_settext(w, ID_EDIT, buf);
    c = ctl_find(w, ID_EDIT);
    if (c && w->focus == c) ctl_focus(w, c);
}

static void copy_text(WINDOW *w, CM *d)
{
    char *t = ctl_gettext(w, ID_EDIT);
    char ch[2];
    if (t[0]) clip_settext(t, strlen(t));
    else if (d->sel) { ch[0] = (char)d->sel; ch[1] = 0; clip_settext(ch, 1); }
    else wm_beep();
}

static int focusable(CONTROL *c)
{
    if (c->flags & (CF_DISABLED | CF_HIDDEN | CF_NOFOCUS)) return 0;
    return c->type == CT_BUTTON || c->type == CT_EDIT || c->type == CT_COMBO || c->type == CT_USER;
}

static void next_focus(WINDOW *w, int back)
{
    CONTROL *c, *list[16];
    int n = 0, i, cur = -1;
    for (c = w->ctl; c && n < 16; c = c->next)
        if (focusable(c)) { if (c == w->focus) cur = n; list[n++] = c; }
    if (!n) return;
    if (cur < 0) i = 0;
    else i = back ? (cur + n - 1) % n : (cur + 1) % n;
    ctl_focus(w, list[i]);
}

static void paint_grid(WINDOW *w, CM *d)
{
    GSTATE gs;
    int i, x, y, f = grid_font(d->font), cw, th = t_height(f), foc;
    CONTROL *g = ctl_find(w, ID_GRID);
    foc = g && w->focus == g && active == w;
    g_rect(GX, GY, GW, GH, C_BLACK);
    for (i = 1; i < 32; i++) g_vline(GX + i * CW, GY, GH, C_BLACK);
    for (i = 1; i < 8; i++) g_hline(GX, GY + i * CH, GW, C_BLACK);
    for (i = 0; i < 256; i++) {
        cell_xy(i, &x, &y);
        if (!g_visible(x + 1, y + 1, CW - 1, CH - 1)) continue;
        g_save(&gs);
        g_cliprel(x + 1, y + 1, CW - 1, CH - 1);
        cw = t_charw(f, i);
        g_char(x + 1 + (CW - 1 - cw) / 2, y + 1 + (CH - 1 - th) / 2, i, f, C_BLACK);
        g_restore(&gs);
    }
    cell_xy(d->sel, &x, &y);
    g_rect(x - 1, y - 1, CW + 3, CH + 3, C_BLACK);
    g_rect(x, y, CW + 1, CH + 1, C_BLACK);
    if (foc && !d->pressed) g_focusrect(x + 2, y + 2, CW - 3, CH - 3);
    if (d->pressed && d->mag) {
        mag_xy(d->sel, &x, &y);
        g_rect(x, y, MAGW, MAGH, C_BLACK);
        g_rect(x + 1, y + 1, MAGW - 2, MAGH - 2, C_BLACK);
        g_image(d->mag, x + 2, y + 2);
    }
}

static void paint_status(CM *d)
{
    char s[40], r[40];
    int c = d->sel, y = GY + GH + 8;
    g_hline(GX, y, CLW - 2 * GX, SYSC(SC_BTNSHADOW));
    g_vline(GX, y, 22, SYSC(SC_BTNSHADOW));
    g_hline(GX, y + 21, CLW - 2 * GX, SYSC(SC_BTNHIGHLIGHT));
    g_vline(CLW - GX - 1, y, 22, SYSC(SC_BTNHIGHLIGHT));
    if (c == ' ') strcpy(s, "Keystroke: Spacebar");
    else if (c >= 'A' && c <= 'Z') sprintf(s, "Keystroke: Shift+%c", c);
    else if (c >= 'a' && c <= 'z') sprintf(s, "Keystroke: %c", c - 32);
    else if (c > ' ' && c < 127) sprintf(s, "Keystroke: %c", c);
    else sprintf(s, "Keystroke: Alt+0%03d", c);
    g_text(GX + 6, y + 3, s, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
    sprintf(r, "Character code: %d (%02Xh)", c, c);
    g_text(CLW - GX - 8 - t_width(FNT_SYSTEM, r), y + 3, r, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
}

static int grid_hit(int x, int y)
{
    int cx, cy;
    if (x < GX || y < GY || x >= GX + GW - 1 || y >= GY + GH - 1) return -1;
    cx = (x - GX) / CW; cy = (y - GY) / CH;
    return cy * 32 + cx;
}

static int clamp_hit(int x, int y)
{
    int cx, cy;
    cx = (x - GX) / CW; cy = (y - GY) / CH;
    if (x < GX) cx = 0;
    if (y < GY) cy = 0;
    if (cx > 31) cx = 31;
    if (cy > 7) cy = 7;
    return cy * 32 + cx;
}

static long charmap_proc(WINDOW *w, int msg, int a, long b)
{
    CM *d = (CM *)w->data;
    CONTROL *c;
    int i, lt;
    switch (msg) {
    case WM_CREATE:
        w->icon = icon_get("CHARMAP");
        w->bg = BG_WINDOW;
        ctl_add(w, CT_LABEL, 0, GX, 10, 40, 18, "&Font:", 0);
        ctl_add(w, CT_COMBO, ID_FONT, 50, 7, 150, 24, "", 0);
        ctl_add(w, CT_LABEL, 0, 212, 10, 140, 18, "Ch&aracters to Copy:", 0);
        lt = 212 + t_width_amp(FNT_SYSTEM, "Ch&aracters to Copy:") + 6;
        ctl_add(w, CT_EDIT, ID_EDIT, lt, 7, GX + GW - lt, 24, "", 0);
        ctl_add(w, CT_BUTTON, ID_CLOSE, CLW - GX - 76, 6, 76, 26, "Close", 0);
        ctl_add(w, CT_BUTTON, ID_SELECT, CLW - GX - 76, GY, 76, 26, "&Select", CF_DEFAULT);
        ctl_add(w, CT_BUTTON, ID_COPY, CLW - GX - 76, GY + 34, 76, 26, "&Copy", 0);
        ctl_add(w, CT_USER, ID_GRID, GX, GY, GW, GH, "", 0);
        for (i = 0; i < FNT_COUNT; i++) list_add(w, ID_FONT, font_names[i], NULL, i);
        ctl_setvalue(w, ID_FONT, d->font);
        ctl_focus(w, ctl_find(w, ID_GRID));
        return 0;
    case WM_PAINT:
        paint_grid(w, d);
        paint_status(d);
        return 1;
    case WM_LBUTTONDOWN:
        i = grid_hit(a, (int)b);
        if (i < 0) return 1;
        c = ctl_find(w, ID_GRID);
        if (c && w->focus != c) ctl_focus(w, c);
        set_sel(w, d, i);
        set_pressed(w, d, 1);
        return 1;
    case WM_MOUSEMOVE:
        if (d->pressed) {
            if (!(ms_b & 1)) { set_pressed(w, d, 0); return 1; }
            i = clamp_hit(a, (int)b);
            if (i != d->sel) { set_pressed(w, d, 0); set_sel(w, d, i); set_pressed(w, d, 1); }
        }
        return 1;
    case WM_LBUTTONUP:
        set_pressed(w, d, 0);
        return 1;
    case WM_LBUTTONDBLCLK:
        i = grid_hit(a, (int)b);
        if (i < 0) return 0;
        set_sel(w, d, i);
        append(w, d);
        return 1;
    case WM_KEY:
        c = w->focus;
        if (a == K_TAB || a == K_STAB) { next_focus(w, a == K_STAB); return 1; }
        if (a == K_ESC) { wm_send(w, WM_CLOSE, 0, 0); return 1; }
        if (a == K_ENTER) {
            if (c && c->type == CT_BUTTON) wm_send(w, WM_COMMAND, c->id, CN_CLICKED);
            else append(w, d);
            return 1;
        }
        i = key_altletter(a);
        if (i) {
            if (i == 'F') ctl_focus(w, ctl_find(w, ID_FONT));
            else if (i == 'A') ctl_focus(w, ctl_find(w, ID_EDIT));
            else if (i == 'S') { ctl_focus(w, ctl_find(w, ID_SELECT)); append(w, d); }
            else if (i == 'C') { ctl_focus(w, ctl_find(w, ID_COPY)); copy_text(w, d); }
            else return 0;
            return 1;
        }
        if (!c || c->id != ID_GRID) return 0;
        switch (a) {
        case K_LEFT: set_sel(w, d, d->sel - 1); return 1;
        case K_RIGHT: set_sel(w, d, d->sel + 1); return 1;
        case K_UP: if (d->sel >= 32) set_sel(w, d, d->sel - 32); return 1;
        case K_DOWN: if (d->sel < 224) set_sel(w, d, d->sel + 32); return 1;
        case K_HOME: set_sel(w, d, d->sel & ~31); return 1;
        case K_END: set_sel(w, d, d->sel | 31); return 1;
        case K_PGUP: set_sel(w, d, d->sel & 31); return 1;
        case K_PGDN: set_sel(w, d, 224 + (d->sel & 31)); return 1;
        case K_CHOME: set_sel(w, d, 0); return 1;
        case K_CEND: set_sel(w, d, 255); return 1;
        case 3: copy_text(w, d); return 1;
        }
        if (a >= ' ' && a < 256) { set_sel(w, d, a); return 1; }
        return 0;
    case WM_COMMAND:
        switch (a) {
        case ID_FONT:
            if (b == CN_SELCHANGE) {
                i = ctl_getvalue(w, ID_FONT);
                if (i >= 0 && i < FNT_COUNT && i != d->font) {
                    d->font = i;
                    render_mag(d);
                    wm_invalrect(w, GX - 2, GY - 2, GW + 4, GH + 4);
                    ini_setint(cfg, "CharMap", "Font", i);
                }
            }
            return 1;
        case ID_CLOSE: if (b == CN_CLICKED) wm_send(w, WM_CLOSE, 0, 0); return 1;
        case ID_SELECT: if (b == CN_CLICKED) append(w, d); return 1;
        case ID_COPY: if (b == CN_CLICKED) copy_text(w, d); return 1;
        }
        return 0;
    case WM_ACTIVATE:
        if (!a) set_pressed(w, d, 0);
        return 0;
    case WM_SETTINGS:
        wm_invalidate(w);
        return 0;
    case WM_DESTROY:
        if (d) {
            ini_setint(cfg, "CharMap", "Char", d->sel);
            if (d->mag) img_free(d->mag);
            free(d);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *charmap_main(const char *args)
{
    CM *d;
    WINDOW *w;
    (void)args;
    d = (CM *)calloc(1, sizeof(CM));
    if (d) d->mag = img_new(MAGW - 4, MAGH - 4, 0, C_WHITE);
    if (!d || !d->mag) {
        if (d) free(d);
        msgbox(active, "Not enough memory to run Character Map.", "Character Map", MB_OK | MB_ICONSTOP);
        return NULL;
    }
    d->font = ini_getint(cfg, "CharMap", "Font", FNT_SYSTEM);
    if (d->font < 0 || d->font >= FNT_COUNT) d->font = FNT_SYSTEM;
    d->sel = ini_getint(cfg, "CharMap", "Char", 'A') & 255;
    render_mag(d);
    w = wm_create("Character Map", CW_DEFAULT, CW_DEFAULT, CLW + 2, CLH + 2 + M_CAPTION, WS_FIXEDWIN, charmap_proc, d, NULL);
    if (!w) { img_free(d->mag); free(d); return NULL; }
    wm_sizeclient(w, CLW, CLH);
    return w;
}

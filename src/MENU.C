/* MENU.C - Windows 3.1 style menu bars and popup menus */
#include "wrld.h"

typedef struct { MENUITEM *items; RECT r; int sel, n, accx; } POP;

static WINDOW *tw;
static int tracking;
static int barsel = -1;
static MENUITEM *tbar;
static RECT tbr;
static POP pops[4];
static int npop;

#define ITEM_H 18
#define SEP_H  9
#define MFONT  FNT_SYSTEM

int menu_active(void) { return tracking; }
int menu_barsel(WINDOW *w) { return (tracking && w == tw && tbar) ? barsel : -1; }

static int count(MENUITEM *m)
{
    int n = 0;
    if (!m) return 0;
    while (m[n].text) n++;
    return n;
}

static int label_w(const char *t)
{
    char buf[64];
    const char *tab = strchr(t, '\t');
    int n = tab ? (int)(tab - t) : (int)strlen(t);
    if (n > 63) n = 63;
    memcpy(buf, t, n);
    buf[n] = 0;
    return t_width_amp(MFONT, buf);
}

static int bar_rect(MENUITEM *m, RECT *bar, int i, RECT *out)
{
    int k, x = bar->l + 2, wdt;
    for (k = 0; m[k].text; k++) {
        wdt = label_w(m[k].text) + 14;
        if (k == i) { r_set(out, x, bar->t, wdt, 18); return 1; }
        x += wdt;
    }
    return 0;
}

void menu_paintbar(WINDOW *w, RECT *bar, int sel)
{
    MENUITEM *m = w->menu;
    RECT r;
    int i, tc;
    if (!m) return;
    for (i = 0; m[i].text; i++) {
        if (!bar_rect(m, bar, i, &r)) break;
        if (r.l >= bar->r) break;
        tc = (m[i].flags & MF_GRAYED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_MENUTEXT);
        if (i == sel) {
            g_fill(r.l, r.t, r.r - r.l, 18, SYSC(SC_HIGHLIGHT));
            tc = SYSC(SC_HIGHLIGHTTEXT);
        }
        g_text_amp(r.l + 7, r.t + 1, m[i].text, MFONT, tc);
    }
}

int menu_barhit(WINDOW *w, RECT *bar, int x)
{
    RECT r;
    int i;
    if (!w->menu) return -1;
    for (i = 0; w->menu[i].text; i++) {
        if (!bar_rect(w->menu, bar, i, &r)) break;
        if (x >= r.l && x < r.r) return i;
    }
    return -1;
}

int menu_mnemonic(MENUITEM *m, int ch)
{
    int i;
    const char *a;
    ch &= 0xDF;
    for (i = 0; m && m[i].text; i++) {
        a = strchr(m[i].text, '&');
        if (a && a[1] && (a[1] & 0xDF) == ch) return i;
    }
    return -1;
}

static MENUITEM *find_item(MENUITEM *m, int id)
{
    MENUITEM *r;
    int i;
    for (i = 0; m && m[i].text; i++) {
        if (m[i].id == id && m[i].text[0] != '-') return &m[i];
        if (m[i].sub && (r = find_item(m[i].sub, id)) != NULL) return r;
    }
    return NULL;
}

void menu_check(MENUITEM *m, int id, int on)
{
    MENUITEM *it = find_item(m, id);
    if (it) { if (on) it->flags |= MF_CHECKED; else it->flags &= ~MF_CHECKED; }
}

void menu_gray(MENUITEM *m, int id, int on)
{
    MENUITEM *it = find_item(m, id);
    if (it) { if (on) it->flags |= MF_GRAYED; else it->flags &= ~MF_GRAYED; }
}

/* ------------------------------------------------------------ popups */
static void pop_paint(void *ctx)
{
    static BYTE chk[7] = {0x02, 0x06, 0x8C, 0xD8, 0x70, 0x20, 0x00};
    POP *p = (POP *)ctx;
    int x = p->r.l, y = p->r.t, w = p->r.r - p->r.l - 2, h = p->r.b - p->r.t - 2;
    int i, yy, tc, bg, n;
    const char *tab;
    char buf[64];
    g_rect(x, y, w, h, C_BLACK);
    g_fill(x + 1, y + 1, w - 2, h - 2, SYSC(SC_MENU));
    g_fill(x + 2, y + h, w, 2, C_BLACK);
    g_fill(x + w, y + 2, 2, h - 2, C_BLACK);
    yy = y + 2;
    for (i = 0; p->items[i].text; i++) {
        MENUITEM *it = &p->items[i];
        if (it->text[0] == '-') {
            g_hline(x + 1, yy + 4, w - 2, SYSC(SC_MENUTEXT));
            yy += SEP_H;
            continue;
        }
        tc = (it->flags & MF_GRAYED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_MENUTEXT);
        bg = SYSC(SC_MENU);
        if (i == p->sel) {
            bg = SYSC(SC_HIGHLIGHT);
            g_fill(x + 1, yy, w - 2, ITEM_H, bg);
            if (!(it->flags & MF_GRAYED)) tc = SYSC(SC_HIGHLIGHTTEXT);
        }
        if (it->flags & MF_CHECKED) {
            int k;
            if (it->flags & MF_RADIO) g_ellipse(x + 5, yy + 6, 6, 6, tc, 1);
            else for (k = 0; k < 7; k++) g_bits(x + 4, yy + 5 + k, chk[k] << 8, 8, tc);
        }
        tab = strchr(it->text, '\t');
        n = tab ? (int)(tab - it->text) : (int)strlen(it->text);
        if (n > 63) n = 63;
        memcpy(buf, it->text, n);
        buf[n] = 0;
        g_text_amp(x + 17, yy + 1, buf, MFONT, tc);
        if (tab) g_text(x + p->accx, yy + 1, tab + 1, MFONT, tc);
        if (it->sub) {
            int k, ax = x + w - 10, ay = yy + 5;
            for (k = 0; k < 4; k++) g_vline(ax + k, ay + k, 8 - 2 * k, tc);
        }
        yy += ITEM_H;
    }
}

static void pop_layout(POP *p, MENUITEM *items, int x, int y, int above)
{
    int i, lw = 0, aw = 0, h = 4, w, t;
    const char *tab;
    p->items = items;
    p->sel = -1;
    p->n = count(items);
    for (i = 0; items[i].text; i++) {
        if (items[i].text[0] == '-') { h += SEP_H; continue; }
        h += ITEM_H;
        t = label_w(items[i].text);
        if (t > lw) lw = t;
        tab = strchr(items[i].text, '\t');
        if (tab) { t = t_width(MFONT, tab + 1); if (t > aw) aw = t; }
    }
    w = 17 + lw + 16;
    p->accx = w + 8;
    if (aw) w += aw + 24;
    else w += 4;
    w += 2;
    h += 2;
    if (x + w > SCR_W) x = SCR_W - w;
    if (x < 0) x = 0;
    if (above || y + h > SCR_H) y = (above ? above : y) - h;
    if (y < 0) y = 0;
    r_set(&p->r, x, y, w, h);
}

static int pop_itemat(POP *p, int x, int y, RECT *ir)
{
    int i, yy = p->r.t + 2;
    if (x < p->r.l + 1 || x >= p->r.r - 3) return -1;
    for (i = 0; p->items[i].text; i++) {
        int h = p->items[i].text[0] == '-' ? SEP_H : ITEM_H;
        if (y >= yy && y < yy + h) {
            if (ir) r_set(ir, p->r.l, yy, p->r.r - p->r.l, h);
            return p->items[i].text[0] == '-' ? -1 : i;
        }
        yy += h;
    }
    return -1;
}

static void item_rect(POP *p, int idx, RECT *ir)
{
    int i, yy = p->r.t + 2;
    for (i = 0; p->items[i].text; i++) {
        int h = p->items[i].text[0] == '-' ? SEP_H : ITEM_H;
        if (i == idx) { r_set(ir, p->r.l, yy, p->r.r - p->r.l, h); return; }
        yy += h;
    }
    r_set(ir, p->r.l, yy, 1, 1);
}

static void pop_close_from(int level)
{
    while (npop > level) {
        npop--;
        wm_overlay(NULL, NULL, &pops[npop]);
    }
}

static void pop_open(MENUITEM *items, int x, int y, int above, int index)
{
    if (npop >= 4) return;
    if (tw && wm_isvalid(tw)) wm_send(tw, WM_INITMENU, index, (long)(void far *)items);
    pop_layout(&pops[npop], items, x, y, above);
    wm_overlay(&pops[npop].r, pop_paint, &pops[npop]);
    npop++;
}

static void pop_setsel(int level, int sel)
{
    POP *p = &pops[level];
    if (p->sel == sel) return;
    p->sel = sel;
    wm_overlay(&p->r, pop_paint, p);
}

static void bar_dirty(void)
{
    if (tbar && tw && wm_isvalid(tw)) wm_dirty(&tbr);
}

static void open_bar(int idx, int selfirst)
{
    RECT r;
    pop_close_from(0);
    barsel = idx;
    bar_dirty();
    if (idx < 0 || !tbar || !tbar[idx].sub) return;
    bar_rect(tbar, &tbr, idx, &r);
    pop_open(tbar[idx].sub, r.l, tbr.b + 1, 0, idx);
    if (selfirst && npop) {
        int i;
        for (i = 0; pops[0].items[i].text; i++) if (pops[0].items[i].text[0] != '-') { pop_setsel(0, i); break; }
    }
}

static void open_sub(int level, int selfirst)
{
    POP *p = &pops[level];
    RECT ir;
    MENUITEM *it;
    if (p->sel < 0) return;
    it = &p->items[p->sel];
    if (!it->sub || (it->flags & MF_GRAYED)) return;
    if (npop > level + 1 && pops[level + 1].items == it->sub) return;
    pop_close_from(level + 1);
    item_rect(p, p->sel, &ir);
    pop_open(it->sub, p->r.r - 6, ir.t - 2, 0, p->sel);
    if (selfirst && npop > level + 1) {
        int i;
        for (i = 0; pops[level + 1].items[i].text; i++) if (pops[level + 1].items[i].text[0] != '-') { pop_setsel(level + 1, i); break; }
    }
}

static int move_sel(POP *p, int dir)
{
    int n = p->n, i = p->sel, k;
    if (n <= 0) return -1;
    for (k = 0; k < n; k++) {
        i = (i < 0) ? (dir > 0 ? 0 : n - 1) : (i + dir + n) % n;
        if (p->items[i].text[0] != '-') return i;
    }
    return p->sel;
}

static int track(WINDOW *w, MENUITEM *bar, MENUITEM *items, int open, int x, int y, int kb)
{
    EVENT e;
    int done = 0, result = 0, pressed, i, lvl, idx, nbar, moved_off = 0, startidx;
    RECT ir;
    tw = w;
    tracking = 1;
    tbar = bar;
    npop = 0;
    barsel = -1;
    if (bar) wm_nc_menu(w, &tbr);
    nbar = count(bar);
    pressed = (kb == 0) && (ms_b & 1);
    if (bar) {
        if (kb == 2) { barsel = open >= 0 ? open : 0; bar_dirty(); }
        else open_bar(open, kb == 1);
    } else {
        pop_open(items, x, y, 0, 0);
        if (kb) { pop_setsel(0, move_sel(&pops[0], 1)); }
    }
    startidx = barsel;
    while (!done && !wm_quit) {
        if (!wm_isvalid(w)) break;
        if (!wm_pump_ev(&e)) continue;
        switch (e.type) {
        case EV_MOVE:
            if (bar && r_in(&tbr, e.x, e.y)) {
                idx = menu_barhit(w, &tbr, e.x);
                if (idx >= 0 && idx != barsel && (npop > 0 || pressed)) open_bar(idx, 0);
                break;
            }
            for (lvl = npop - 1; lvl >= 0; lvl--)
                if (r_in(&pops[lvl].r, e.x, e.y)) break;
            if (lvl >= 0) {
                i = pop_itemat(&pops[lvl], e.x, e.y, NULL);
                pop_close_from(lvl + 1);
                pop_setsel(lvl, i);
                if (i >= 0 && pops[lvl].items[i].sub) open_sub(lvl, 0);
                if (i != startidx) moved_off = 1;
            } else if (npop > 0 && pressed) {
                if (!(npop > 1 && pops[npop - 1].sel >= 0)) pop_setsel(npop - 1, -1);
                moved_off = 1;
            }
            break;
        case EV_LDOWN: case EV_LDBL:
            pressed = 1;
            if (bar && r_in(&tbr, e.x, e.y)) {
                idx = menu_barhit(w, &tbr, e.x);
                if (idx < 0) { done = 1; break; }
                if (idx == barsel && npop > 0) { done = 1; break; }
                open_bar(idx, 0);
                startidx = idx; moved_off = 0;
                break;
            }
            for (lvl = npop - 1; lvl >= 0; lvl--)
                if (r_in(&pops[lvl].r, e.x, e.y)) break;
            if (lvl < 0) done = 1;
            break;
        case EV_LUP:
            pressed = 0;
            for (lvl = npop - 1; lvl >= 0; lvl--)
                if (r_in(&pops[lvl].r, e.x, e.y)) break;
            if (lvl >= 0) {
                i = pop_itemat(&pops[lvl], e.x, e.y, &ir);
                if (i >= 0) {
                    MENUITEM *it = &pops[lvl].items[i];
                    if (it->sub) { open_sub(lvl, 0); break; }
                    if (!(it->flags & MF_GRAYED)) { result = it->id; done = 1; }
                }
                break;
            }
            if (bar && r_in(&tbr, e.x, e.y)) break;
            if (!bar && !moved_off) break;
            if (moved_off) done = 1;
            break;
        case EV_RDOWN:
            done = 1;
            break;
        case EV_ALTUP:
            done = 1;
            break;
        case EV_KEY:
            lvl = npop - 1;
            switch (e.key) {
            case K_ESC:
                if (npop > 1) pop_close_from(npop - 1);
                else if (npop == 1 && bar) { pop_close_from(0); bar_dirty(); }
                else done = 1;
                break;
            case K_UP: case K_DOWN:
                if (lvl >= 0) pop_setsel(lvl, move_sel(&pops[lvl], e.key == K_DOWN ? 1 : -1));
                else if (bar && barsel >= 0) open_bar(barsel, 1);
                break;
            case K_RIGHT:
                if (lvl >= 0 && pops[lvl].sel >= 0 && pops[lvl].items[pops[lvl].sel].sub) { open_sub(lvl, 1); break; }
                if (bar && nbar) { int had = npop > 0; idx = (barsel + 1) % nbar; if (had) open_bar(idx, 1); else { barsel = idx; bar_dirty(); } }
                break;
            case K_LEFT:
                if (npop > 1) { pop_close_from(npop - 1); break; }
                if (bar && nbar) { int had = npop > 0; idx = (barsel - 1 + nbar) % nbar; if (had) open_bar(idx, 1); else { barsel = idx; bar_dirty(); } }
                break;
            case K_ENTER:
                if (lvl >= 0) {
                    i = pops[lvl].sel;
                    if (i >= 0) {
                        MENUITEM *it = &pops[lvl].items[i];
                        if (it->sub) open_sub(lvl, 1);
                        else if (!(it->flags & MF_GRAYED)) { result = it->id; done = 1; }
                    }
                } else if (bar && barsel >= 0) open_bar(barsel, 1);
                break;
            default: {
                int ch = e.key < 128 ? e.key : key_altletter(e.key);
                if (!ch) break;
                if (lvl >= 0) {
                    i = menu_mnemonic(pops[lvl].items, ch);
                    if (i >= 0) {
                        MENUITEM *it = &pops[lvl].items[i];
                        pop_setsel(lvl, i);
                        if (it->sub) open_sub(lvl, 1);
                        else if (!(it->flags & MF_GRAYED)) { result = it->id; done = 1; }
                    }
                } else if (bar) {
                    i = menu_mnemonic(bar, ch);
                    if (i >= 0) open_bar(i, 1);
                }
            }
            }
            break;
        }
    }
    pop_close_from(0);
    barsel = -1;
    bar_dirty();
    tracking = 0;
    tbar = NULL;
    tw = NULL;
    return result;
}

int menu_track(WINDOW *w, MENUITEM *bar, int open, int x, int y, int keyboard)
{
    if (!bar) return 0;
    return track(w, bar, NULL, open, x, y, keyboard);
}

int menu_popup(WINDOW *w, MENUITEM *items, int x, int y)
{
    if (!items) return 0;
    return track(w, NULL, items, -1, x, y, !(ms_b & 1));
}

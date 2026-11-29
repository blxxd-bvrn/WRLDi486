/* CTRL.C - dialog controls and scroll bars in the Windows 3.1 style */
#include "wrld.h"

int sb_cur_part;                    /* 1 = first arrow pressed, 2 = second arrow pressed */
static void edit_caret(CONTROL *c);

static int winbg(WINDOW *w)
{
    if (w->bg == BG_FACE) return SYSC(SC_BTNFACE);
    if (w->bg == BG_WORK) return SYSC(SC_APPWORKSPACE);
    if (w->bg == BG_WINDOW || w->bg < 0) return SYSC(SC_WINDOW);
    return w->bg;
}

static int focusable(CONTROL *c)
{
    if (c->flags & (CF_DISABLED | CF_HIDDEN | CF_NOFOCUS)) return 0;
    return c->type == CT_BUTTON || c->type == CT_CHECK || c->type == CT_RADIO || c->type == CT_EDIT ||
           c->type == CT_LIST || c->type == CT_COMBO || c->type == CT_HSCROLL || c->type == CT_VSCROLL ||
           c->type == CT_USER;
}

static int is_focus(CONTROL *c)
{
    return c->win->focus == c && (c->win == active || ((c->win->style & WS_MDICHILD) && c->win->parent == active));
}

CONTROL *ctl_add(WINDOW *w, int type, int id, int x, int y, int ww, int hh, const char *text, int flags)
{
    CONTROL *c, *p;
    int n;
    c = (CONTROL *)calloc(1, sizeof(CONTROL));
    if (!c) return NULL;
    c->win = w; c->type = type; c->id = id; c->flags = flags;
    r_set(&c->r, x, y, ww, hh);
    c->font = FNT_SYSTEM;
    n = text ? strlen(text) : 0;
    c->textmax = (type == CT_EDIT) ? (n > 255 ? n : 255) : n;
    c->text = (char *)malloc(c->textmax + 1);
    if (c->text) str_ncpy(c->text, text ? text : "", c->textmax + 1);
    if (type == CT_EDIT && c->text) { c->caret = strlen(c->text); c->sel = 0; }
    c->value = (type == CT_LIST || type == CT_COMBO) ? -1 : 0;
    c->sb.min = 0; c->sb.max = 100; c->sb.page = 10;
    if (!w->ctl) w->ctl = c;
    else { for (p = w->ctl; p->next; p = p->next) ; p->next = c; }
    if (!w->focus && focusable(c) && type != CT_USER) w->focus = c;
    wm_invalrect(w, x, y, ww, hh);
    return c;
}

static void free_items(CONTROL *c)
{
    int i;
    for (i = 0; i < c->nitems; i++) if (c->items[i].text) free(c->items[i].text);
    if (c->items) free(c->items);
    c->items = NULL; c->nitems = c->cap = 0;
}

void ctl_freeall(WINDOW *w)
{
    CONTROL *c = w->ctl, *n;
    while (c) {
        n = c->next;
        free_items(c);
        if (c->text) free(c->text);
        free(c);
        c = n;
    }
    w->ctl = NULL;
    w->focus = NULL;
}

CONTROL *ctl_find(WINDOW *w, int id)
{
    CONTROL *c;
    if (!w) return NULL;
    for (c = w->ctl; c; c = c->next) if (c->id == id) return c;
    return NULL;
}

void ctl_invalidate(CONTROL *c)
{
    if (c) wm_invalrect(c->win, c->r.l - 2, c->r.t - 2, c->r.r - c->r.l + 4, c->r.b - c->r.t + 4);
}

void ctl_settext(WINDOW *w, int id, const char *t)
{
    CONTROL *c = ctl_find(w, id);
    int n;
    if (!c) return;
    if (!t) t = "";
    n = strlen(t);
    if (n > c->textmax) {
        char *nt = (char *)malloc(n + 1);
        if (!nt) return;
        if (c->text) free(c->text);
        c->text = nt;
        c->textmax = n;
    }
    strcpy(c->text, t);
    if (c->type == CT_EDIT) {
        c->caret = strlen(c->text); c->sel = 0; c->scroll = 0;
        if (w->focus == c) edit_caret(c);
    }
    ctl_invalidate(c);
}

char *ctl_gettext(WINDOW *w, int id)
{
    CONTROL *c = ctl_find(w, id);
    return (c && c->text) ? c->text : "";
}

static void radio_group(CONTROL *c, CONTROL **first, CONTROL **last)
{
    CONTROL *p, *f = NULL;
    /* a group is a run of consecutive radio buttons; CF_GROUPSTART begins a new run */
    for (p = c->win->ctl; p; p = p->next) {
        if (p->type != CT_RADIO) f = NULL;
        else if (!f || (p->flags & CF_GROUPSTART)) f = p;
        if (p == c) break;
    }
    if (!f) f = c;
    *first = f;
    p = f;
    while (p->next && p->next->type == CT_RADIO && !(p->next->flags & CF_GROUPSTART)) p = p->next;
    *last = p;
}

void ctl_setvalue(WINDOW *w, int id, int v)
{
    CONTROL *c = ctl_find(w, id), *f, *l, *p;
    if (!c) return;
    if (c->type == CT_RADIO && v) {
        radio_group(c, &f, &l);
        for (p = f; p; p = p->next) {
            if (p->type == CT_RADIO && p->value) { p->value = 0; ctl_invalidate(p); }
            if (p == l) break;
        }
    }
    if (c->type == CT_LIST || c->type == CT_COMBO) {
        if (v >= c->nitems) v = c->nitems - 1;
        c->value = v;
        if (c->type == CT_LIST && v >= 0) {
            int vis = (c->r.b - c->r.t - 2) / 16;
            if (v < c->top) c->top = v;
            if (vis > 0 && v >= c->top + vis) c->top = v - vis + 1;
        }
    } else if (c->type == CT_HSCROLL || c->type == CT_VSCROLL) {
        if (v < c->sb.min) v = c->sb.min;
        if (v > c->sb.max) v = c->sb.max;
        c->sb.pos = v;
    } else c->value = v;
    ctl_invalidate(c);
}

int ctl_getvalue(WINDOW *w, int id)
{
    CONTROL *c = ctl_find(w, id);
    if (!c) return 0;
    if (c->type == CT_HSCROLL || c->type == CT_VSCROLL) return c->sb.pos;
    return c->value;
}

void ctl_enable(WINDOW *w, int id, int on)
{
    CONTROL *c = ctl_find(w, id);
    if (!c) return;
    if (on) c->flags &= ~CF_DISABLED; else c->flags |= CF_DISABLED;
    if (!on && w->focus == c) w->focus = NULL;
    ctl_invalidate(c);
}

void ctl_show(WINDOW *w, int id, int on)
{
    CONTROL *c = ctl_find(w, id);
    if (!c) return;
    ctl_invalidate(c);
    if (on) c->flags &= ~CF_HIDDEN; else c->flags |= CF_HIDDEN;
    if (!on && w->focus == c) w->focus = NULL;
}

static void edit_caret(CONTROL *c);

void ctl_focus(WINDOW *w, CONTROL *c)
{
    CONTROL *old = w->focus;
    if (c && !focusable(c)) return;
    if (old == c) { if (c && c->type == CT_EDIT) edit_caret(c); return; }
    w->focus = c;
    if (old) {
        ctl_invalidate(old);
        if (old->type == CT_EDIT) { wm_hidecaret(w); old->sel = old->caret; }
    }
    if (c) {
        ctl_invalidate(c);
        if (c->type == CT_EDIT) {
            c->sel = 0; c->caret = strlen(c->text);
            edit_caret(c);
        }
        wm_send(w, WM_COMMAND, c->id, CN_FOCUS);
    }
    /* the default button follows the focus between push buttons */
    {
        CONTROL *p;
        for (p = w->ctl; p; p = p->next) if (p->type == CT_BUTTON) ctl_invalidate(p);
    }
}

/* ------------------------------------------------------------ list helpers */
int list_add(WINDOW *w, int id, const char *text, IMAGE *icon, long data)
{
    CONTROL *c = ctl_find(w, id);
    int pos, i;
    if (!c) return -1;
    if (c->nitems >= c->cap) {
        int nc = c->cap ? c->cap * 2 : 16;
        LITEM *ni = (LITEM *)realloc(c->items, nc * sizeof(LITEM));
        if (!ni) return -1;
        c->items = ni; c->cap = nc;
    }
    pos = c->nitems;
    if (c->flags & CF_SORT)
        for (pos = 0; pos < c->nitems; pos++) if (str_icmp(text, c->items[pos].text) < 0) break;
    for (i = c->nitems; i > pos; i--) c->items[i] = c->items[i - 1];
    c->items[pos].text = (char *)malloc(strlen(text) + 1);
    if (c->items[pos].text) strcpy(c->items[pos].text, text);
    c->items[pos].icon = icon;
    c->items[pos].indent = 0;
    c->items[pos].data = data;
    c->nitems++;
    ctl_invalidate(c);
    return pos;
}

void list_clear(WINDOW *w, int id)
{
    CONTROL *c = ctl_find(w, id);
    if (!c) return;
    free_items(c);
    c->value = -1; c->top = 0;
    ctl_invalidate(c);
}

int list_count(WINDOW *w, int id) { CONTROL *c = ctl_find(w, id); return c ? c->nitems : 0; }

const char *list_text(WINDOW *w, int id, int i)
{
    CONTROL *c = ctl_find(w, id);
    if (!c || i < 0 || i >= c->nitems) return "";
    return c->items[i].text ? c->items[i].text : "";
}

long list_data(WINDOW *w, int id, int i)
{
    CONTROL *c = ctl_find(w, id);
    if (!c || i < 0 || i >= c->nitems) return 0;
    return c->items[i].data;
}

void list_setsel(WINDOW *w, int id, int i) { ctl_setvalue(w, id, i); }

int list_find(WINDOW *w, int id, const char *text)
{
    CONTROL *c = ctl_find(w, id);
    int i;
    if (!c) return -1;
    for (i = 0; i < c->nitems; i++) if (!str_icmp(c->items[i].text, text)) return i;
    return -1;
}

/* ------------------------------------------------------------ scroll bars */
void draw_arrow(int x, int y, int dir, int c)
{
    int i;
    for (i = 0; i < 4; i++) {
        switch (dir) {
        case 0: g_hline(x - i, y - 2 + i, 2 * i + 1, c); break;
        case 1: g_hline(x - 3 + i, y - 1 + i, 7 - 2 * i, c); break;
        case 2: g_vline(x - 2 + i, y - i, 2 * i + 1, c); break;
        case 3: g_vline(x - 1 + i, y - 3 + i, 7 - 2 * i, c); break;
        }
    }
}

static int thumb_pos(int len, SCROLL *s)
{
    long range = (long)s->max - s->min;
    if (range <= 0 || len < 50) return -1;
    return 16 + (int)((long)(s->pos - s->min) * (len - 49) / range);
}

static void sb_btn(int x, int y, int dir, int pressed)
{
    g_fill(x, y, 15, 15, SYSC(SC_BTNFACE));
    if (pressed) {
        g_hline(x, y, 15, SYSC(SC_BTNSHADOW));
        g_vline(x, y, 15, SYSC(SC_BTNSHADOW));
        draw_arrow(x + 8, y + 8, dir, SYSC(SC_BTNTEXT));
    } else {
        g_hline(x, y, 14, SYSC(SC_BTNHIGHLIGHT));
        g_vline(x, y, 14, SYSC(SC_BTNHIGHLIGHT));
        g_hline(x, y + 14, 15, SYSC(SC_BTNSHADOW));
        g_hline(x + 1, y + 13, 14, SYSC(SC_BTNSHADOW));
        g_vline(x + 14, y, 15, SYSC(SC_BTNSHADOW));
        g_vline(x + 13, y + 1, 14, SYSC(SC_BTNSHADOW));
        draw_arrow(x + 7, y + 7, dir, SYSC(SC_BTNTEXT));
    }
}

static void sb_thumb(int x, int y)
{
    g_fill(x, y, 15, 15, SYSC(SC_BTNFACE));
    g_hline(x, y, 14, SYSC(SC_BTNHIGHLIGHT));
    g_vline(x, y, 14, SYSC(SC_BTNHIGHLIGHT));
    g_hline(x, y + 14, 15, SYSC(SC_BTNSHADOW));
    g_vline(x + 14, y, 15, SYSC(SC_BTNSHADOW));
}

void sb_paint(int x, int y, int len, int vert, SCROLL *s, int pressed)
{
    int tp = thumb_pos(len, s);
    int fc = SYSC(SC_WINDOWFRAME);
    if (vert) {
        g_rect(x, y, 17, len, fc);
        g_fill(x + 1, y + 17, 15, len - 34, SYSC(SC_SCROLLBAR));
        sb_btn(x + 1, y + 1, 0, pressed == 1);
        g_hline(x, y + 16, 17, fc);
        sb_btn(x + 1, y + len - 16, 1, pressed == 2);
        g_hline(x, y + len - 17, 17, fc);
        if (tp >= 0) {
            g_hline(x, y + tp, 17, fc);
            g_hline(x, y + tp + 16, 17, fc);
            sb_thumb(x + 1, y + tp + 1);
        }
    } else {
        g_rect(x, y, len, 17, fc);
        g_fill(x + 17, y + 1, len - 34, 15, SYSC(SC_SCROLLBAR));
        sb_btn(x + 1, y + 1, 2, pressed == 1);
        g_vline(x + 16, y, 17, fc);
        sb_btn(x + len - 16, y + 1, 3, pressed == 2);
        g_vline(x + len - 17, y, 17, fc);
        if (tp >= 0) {
            g_vline(x + tp, y, 17, fc);
            g_vline(x + tp + 16, y, 17, fc);
            sb_thumb(x + tp + 1, y + 1);
        }
    }
}

int sb_hit(int len, int vert, SCROLL *s, int p)
{
    int tp = thumb_pos(len, s);
    (void)vert;
    if (p < 16) return SB_LINEUP;
    if (p >= len - 16) return SB_LINEDOWN;
    if (tp < 0) return p < len / 2 ? SB_PAGEUP : SB_PAGEDOWN;
    if (p < tp) return SB_PAGEUP;
    if (p < tp + 17) return SB_THUMBTRACK;
    return SB_PAGEDOWN;
}

int sb_newpos(SCROLL *s, int code, long thumb)
{
    long p = s->pos;
    int pg = s->page > 0 ? s->page : 1;
    switch (code) {
    case SB_LINEUP: p--; break;
    case SB_LINEDOWN: p++; break;
    case SB_PAGEUP: p -= pg; break;
    case SB_PAGEDOWN: p += pg; break;
    case SB_THUMBTRACK: case SB_THUMBPOS: p = thumb; break;
    case SB_TOP: p = s->min; break;
    case SB_BOTTOM: p = s->max; break;
    }
    if (p > s->max) p = s->max;
    if (p < s->min) p = s->min;
    return (int)p;
}

void wm_setscroll(WINDOW *w, int vert, int min, int max, int pos, int page)
{
    SCROLL *s = vert ? &w->vs : &w->hs;
    if (max < min) max = min;
    if (pos < min) pos = min;
    if (pos > max) pos = max;
    if (s->min == min && s->max == max && s->pos == pos && s->page == page) return;
    s->min = min; s->max = max; s->pos = pos; s->page = page;
    {
        RECT r = w->r;
        RECT c;
        wm_client(w, &c);
        if (vert) { r.l = c.r - 1; r.t = c.t - 1; r.b = c.b + 17; }
        else { r.t = c.b - 1; r.l = c.l - 1; r.r = c.r + 17; }
        wm_dirty(&r);
    }
}

static void sb_notify(WINDOW *w, int vert, int code, int pos, CONTROL *c)
{
    if (c) {
        int np = sb_newpos(&c->sb, code, pos);
        if (code == SB_ENDSCROLL) return;
        if (np != c->sb.pos || code == SB_THUMBTRACK) {
            c->sb.pos = np;
            ctl_invalidate(c);
            wm_send(w, WM_COMMAND, c->id, CN_CHANGE);
        }
    } else wm_send(w, vert ? WM_VSCROLL : WM_HSCROLL, code, (long)pos);
}

static void sb_redraw(int sx, int sy, int len, int vert, CONTROL *c)
{
    RECT r;
    if (c) { ctl_invalidate(c); return; }
    if (vert) r_set(&r, sx, sy, 17, len); else r_set(&r, sx, sy, len, 17);
    wm_dirty(&r);
}

int sb_track(WINDOW *w, int sx, int sy, int len, int vert, SCROLL *s, int part, CONTROL *c)
{
    EVENT e;
    long tnext;
    int p, ofs, tp, np, in = 1, mp;
    long range;
    if (part == SB_THUMBTRACK) {
        tp = thumb_pos(len, s);
        if (tp < 0) return 0;
        mp = vert ? ms_y - sy : ms_x - sx;
        ofs = mp - tp;
        range = (long)s->max - s->min;
        while (ms_b & 1) {
            if (!wm_pump_ev(&e)) continue;
            if (e.type == EV_LUP) break;
            if (e.type != EV_MOVE) continue;
            p = (vert ? e.y - sy : e.x - sx) - ofs;
            np = s->min + (int)(((long)(p - 16) * range + (len - 49) / 2) / (len - 49));
            if (np < s->min) np = s->min;
            if (np > s->max) np = s->max;
            if (np != s->pos) {
                s->pos = np;
                sb_redraw(sx, sy, len, vert, c);
                sb_notify(w, vert, SB_THUMBTRACK, np, c);
                if (!wm_isvalid(w)) return 0;
            }
        }
        sb_notify(w, vert, SB_THUMBPOS, s->pos, c);
        sb_notify(w, vert, SB_ENDSCROLL, s->pos, c);
        return 1;
    }
    sb_cur_part = part == SB_LINEUP ? 1 : part == SB_LINEDOWN ? 2 : 0;
    if (c) c->pressed = sb_cur_part;
    sb_redraw(sx, sy, len, vert, c);
    sb_notify(w, vert, part, 0, c);
    tnext = tick_ms() + 400;
    while (ms_b & 1) {
        if (!wm_isvalid(w)) return 0;
        if (wm_pump_ev(&e)) {
            if (e.type == EV_LUP) break;
            if (e.type == EV_MOVE) {
                mp = vert ? e.y - sy : e.x - sx;
                if (part == SB_LINEUP || part == SB_LINEDOWN) {
                    int ox = vert ? e.x - sx : e.y - sy;
                    int inn = ox >= 0 && ox < 17 && (part == SB_LINEUP ? (mp >= 0 && mp < 16) : (mp >= len - 16 && mp < len));
                    if (inn != in) {
                        in = inn;
                        sb_cur_part = in ? (part == SB_LINEUP ? 1 : 2) : 0;
                        if (c) c->pressed = sb_cur_part;
                        sb_redraw(sx, sy, len, vert, c);
                    }
                }
            }
            continue;
        }
        if (tick_ms() >= tnext) {
            if (part == SB_PAGEUP || part == SB_PAGEDOWN) {
                mp = vert ? ms_y - sy : ms_x - sx;
                tp = thumb_pos(len, s);
                in = (part == SB_PAGEUP) ? (mp < tp) : (mp >= tp + 17);
            }
            if (in) sb_notify(w, vert, part, 0, c);
            tnext = tick_ms() + 60;
        }
    }
    sb_cur_part = 0;
    if (c) c->pressed = 0;
    sb_redraw(sx, sy, len, vert, c);
    sb_notify(w, vert, SB_ENDSCROLL, s->pos, c);
    return 1;
}

/* ------------------------------------------------------------ painting */
void draw_check(int x, int y, int on, int disabled)
{
    g_rect(x, y, 13, 13, SYSC(SC_WINDOWFRAME));
    g_fill(x + 1, y + 1, 11, 11, disabled == 2 ? SYSC(SC_BTNFACE) : SYSC(SC_WINDOW));
    if (on) {
        int c = disabled == 1 ? SYSC(SC_GRAYTEXT) : SYSC(SC_WINDOWTEXT);
        g_line(x + 2, y + 2, x + 10, y + 10, c);
        g_line(x + 10, y + 2, x + 2, y + 10, c);
    }
}

void draw_radio(int x, int y, int on, int disabled)
{
    static unsigned ring[12] = {0x0F00, 0x30C0, 0x4020, 0x4020, 0x8010, 0x8010, 0x8010, 0x8010, 0x4020, 0x4020, 0x30C0, 0x0F00};
    static unsigned fill[12] = {0x0000, 0x0F00, 0x3FC0, 0x3FC0, 0x7FE0, 0x7FE0, 0x7FE0, 0x7FE0, 0x3FC0, 0x3FC0, 0x0F00, 0x0000};
    static unsigned dot[4] = {0x0600, 0x0F00, 0x0F00, 0x0600};
    int i, c = disabled == 1 ? SYSC(SC_GRAYTEXT) : SYSC(SC_WINDOWTEXT);
    for (i = 0; i < 12; i++) {
        g_bits(x, y + i, fill[i], 12, disabled == 2 ? SYSC(SC_BTNFACE) : SYSC(SC_WINDOW));
        g_bits(x, y + i, ring[i], 12, SYSC(SC_WINDOWFRAME));
    }
    if (on) for (i = 0; i < 4; i++) g_bits(x, y + 4 + i, dot[i], 12, c);
}

static void paint_button(CONTROL *c)
{
    int w = c->r.r - c->r.l, h = c->r.b - c->r.t, x = c->r.l, y = c->r.t, tw, th, tx, ty, ix, iy, iw, ih;
    int fc = SYSC(SC_WINDOWFRAME), thick, o, tcol;
    CONTROL *f = c->win->focus;
    thick = (f == c) || ((c->flags & CF_DEFAULT) && !(f && f->type == CT_BUTTON));
    g_hline(x + 1, y, w - 2, fc);
    g_hline(x + 1, y + h - 1, w - 2, fc);
    g_vline(x, y + 1, h - 2, fc);
    g_vline(x + w - 1, y + 1, h - 2, fc);
    ix = x + 1; iy = y + 1; iw = w - 2; ih = h - 2;
    if (thick) { g_rect(ix, iy, iw, ih, fc); ix++; iy++; iw -= 2; ih -= 2; }
    g_fill(ix, iy, iw, ih, SYSC(SC_BTNFACE));
    if (c->pressed) {
        g_hline(ix, iy, iw, SYSC(SC_BTNSHADOW));
        g_vline(ix, iy, ih, SYSC(SC_BTNSHADOW));
        o = 2;
    } else {
        g_hline(ix, iy, iw - 1, SYSC(SC_BTNHIGHLIGHT));
        g_hline(ix, iy + 1, iw - 2, SYSC(SC_BTNHIGHLIGHT));
        g_vline(ix, iy, ih - 1, SYSC(SC_BTNHIGHLIGHT));
        g_vline(ix + 1, iy, ih - 2, SYSC(SC_BTNHIGHLIGHT));
        g_hline(ix, iy + ih - 1, iw, SYSC(SC_BTNSHADOW));
        g_hline(ix + 1, iy + ih - 2, iw - 1, SYSC(SC_BTNSHADOW));
        g_vline(ix + iw - 1, iy, ih, SYSC(SC_BTNSHADOW));
        g_vline(ix + iw - 2, iy + 1, ih - 1, SYSC(SC_BTNSHADOW));
        o = 0;
    }
    if (c->img) {
        g_image(c->img, x + (w - c->img->w) / 2 + o / 2, y + (h - c->img->h) / 2 + o / 2);
        return;
    }
    tw = t_width_amp(c->font, c->text);
    th = t_height(c->font);
    tx = x + (w - tw) / 2 + o / 2;
    ty = y + (h - th) / 2 + o / 2;
    tcol = (c->flags & CF_DISABLED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_BTNTEXT);
    g_text_amp(tx, ty, c->text, c->font, tcol);
    if (is_focus(c)) g_focusrect(tx - 2, ty, tw + 4, th);
}

static void paint_label(CONTROL *c, int col)
{
    int w = c->r.r - c->r.l, tw, x;
    if (c->flags & CF_WRAP) {
        g_textwrap(c->r.l, c->r.t, w, c->text, c->font, col, 1);
        return;
    }
    if (strchr(c->text, '\n')) {
        g_textwrap(c->r.l, c->r.t, 2000, c->text, c->font, col, 1);
        return;
    }
    tw = t_width_amp(c->font, c->text);
    x = c->r.l;
    if (c->flags & CF_CENTER) x += (w - tw) / 2;
    else if (c->flags & CF_RIGHT) x += w - tw;
    g_text_amp(x, c->r.t, c->text, c->font, col);
}

static int item_h(CONTROL *c) { return (c->flags & CF_ICONS) ? 18 : t_height(c->font); }

static void paint_list(CONTROL *c)
{
    int x = c->r.l, y = c->r.t, w = c->r.r - c->r.l, h = c->r.b - c->r.t, ih = item_h(c);
    int vis = (h - 2) / ih, i, yy, iw, sbv, tc, bg;
    SCROLL s;
    g_rect(x, y, w, h, SYSC(SC_WINDOWFRAME));
    g_fill(x + 1, y + 1, w - 2, h - 2, SYSC(SC_WINDOW));
    sbv = c->nitems > vis;
    iw = w - 2 - (sbv ? 16 : 0);
    if (c->top > c->nitems - vis) c->top = c->nitems - vis;
    if (c->top < 0) c->top = 0;
    for (i = c->top, yy = y + 1; i < c->nitems && yy + ih <= y + h - 1; i++, yy += ih) {
        LITEM *it = &c->items[i];
        int tx = x + 3 + it->indent;
        tc = (c->flags & CF_DISABLED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_WINDOWTEXT);
        bg = SYSC(SC_WINDOW);
        if (i == c->value) {
            bg = SYSC(SC_HIGHLIGHT); tc = SYSC(SC_HIGHLIGHTTEXT);
        }
        if (it->icon) {
            g_image(it->icon, tx, yy + (ih - it->icon->h) / 2);
            tx += it->icon->w + 3;
        }
        if (i == c->value) g_fill(tx - 1, yy, t_width(c->font, it->text) + 3, ih, bg);
        g_text(tx, yy + (ih - t_height(c->font)) / 2, it->text, c->font, tc);
        if (i == c->value && is_focus(c)) g_focusrect(tx - 1, yy, t_width(c->font, it->text) + 3, ih);
    }
    if (!c->nitems && is_focus(c)) g_focusrect(x + 2, y + 2, iw - 2, ih);
    if (sbv) {
        s.min = 0; s.max = c->nitems - vis; s.pos = c->top; s.page = vis;
        sb_paint(x + w - 17, y, h, 1, &s, c->pressed);
    }
}

static void paint_combo(CONTROL *c)
{
    int x = c->r.l, y = c->r.t, w = c->r.r - c->r.l, h = c->r.b - c->r.t, tc, bx;
    const char *t = (c->value >= 0 && c->value < c->nitems) ? c->items[c->value].text : "";
    IMAGE *ic = (c->value >= 0 && c->value < c->nitems) ? c->items[c->value].icon : NULL;
    int tx = x + 3;
    g_rect(x, y, w, h, SYSC(SC_WINDOWFRAME));
    g_fill(x + 1, y + 1, w - 2, h - 2, SYSC(SC_WINDOW));
    bx = x + w - 17;
    g_vline(bx, y, h, SYSC(SC_WINDOWFRAME));
    g_fill(bx + 1, y + 1, 15, h - 2, SYSC(SC_BTNFACE));
    if (c->pressed) { g_hline(bx + 1, y + 1, 15, SYSC(SC_BTNSHADOW)); g_vline(bx + 1, y + 1, h - 2, SYSC(SC_BTNSHADOW)); }
    else {
        g_hline(bx + 1, y + 1, 14, SYSC(SC_BTNHIGHLIGHT)); g_vline(bx + 1, y + 1, h - 3, SYSC(SC_BTNHIGHLIGHT));
        g_hline(bx + 1, y + h - 2, 15, SYSC(SC_BTNSHADOW)); g_hline(bx + 2, y + h - 3, 14, SYSC(SC_BTNSHADOW));
        g_vline(bx + 15, y + 1, h - 2, SYSC(SC_BTNSHADOW)); g_vline(bx + 14, y + 2, h - 3, SYSC(SC_BTNSHADOW));
    }
    draw_arrow(bx + 8 + c->pressed, y + h / 2 - 1 + c->pressed, 1, SYSC(SC_BTNTEXT));
    g_hline(bx + 5 + c->pressed, y + h / 2 + 4 + c->pressed, 7, SYSC(SC_BTNTEXT));
    tc = (c->flags & CF_DISABLED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_WINDOWTEXT);
    if (ic) { g_image(ic, tx, y + (h - ic->h) / 2); tx += ic->w + 3; }
    if (is_focus(c)) {
        g_fill(tx - 1, y + 2, bx - tx - 1, h - 4, SYSC(SC_HIGHLIGHT));
        tc = SYSC(SC_HIGHLIGHTTEXT);
    }
    g_text(tx, y + (h - t_height(c->font)) / 2, t, c->font, tc);
}

static int edit_textx(CONTROL *c, int idx)
{
    char *t = c->text;
    if (c->flags & CF_PASSWORD) return (idx - c->scroll) * t_charw(c->font, '*');
    return t_widthn(c->font, t + c->scroll, idx - c->scroll);
}

static void paint_edit(CONTROL *c)
{
    int x = c->r.l, y = c->r.t, w = c->r.r - c->r.l, h = c->r.b - c->r.t, th = t_height(c->font), ty, i, tx;
    int s0 = c->sel < c->caret ? c->sel : c->caret, s1 = c->sel < c->caret ? c->caret : c->sel;
    int foc = is_focus(c);
    GSTATE gs;
    char ch[2];
    g_rect(x, y, w, h, SYSC(SC_WINDOWFRAME));
    g_fill(x + 1, y + 1, w - 2, h - 2, (c->flags & CF_DISABLED) ? SYSC(SC_BTNFACE) : SYSC(SC_WINDOW));
    ty = y + (h - th) / 2;
    g_save(&gs);
    g_cliprel(x + 2, y + 1, w - 4, h - 2);
    tx = x + 3;
    ch[1] = 0;
    for (i = c->scroll; c->text[i]; i++) {
        int cw, tc = (c->flags & CF_DISABLED) ? SYSC(SC_GRAYTEXT) : SYSC(SC_WINDOWTEXT);
        ch[0] = (c->flags & CF_PASSWORD) ? '*' : c->text[i];
        cw = t_charw(c->font, (unsigned char)ch[0]);
        if (tx > x + w) break;
        if (foc && i >= s0 && i < s1) { g_fill(tx, ty, cw, th, SYSC(SC_HIGHLIGHT)); tc = SYSC(SC_HIGHLIGHTTEXT); }
        g_char(tx, ty, (unsigned char)ch[0], c->font, tc);
        tx += cw;
    }
    g_restore(&gs);
}

static void paint_one(CONTROL *c)
{
    int x = c->r.l, y = c->r.t, w = c->r.r - c->r.l, h = c->r.b - c->r.t, col, th, tw;
    int bg = winbg(c->win);
    col = (c->flags & CF_DISABLED) ? SYSC(SC_GRAYTEXT) : (bg == SYSC(SC_BTNFACE) ? SYSC(SC_BTNTEXT) : SYSC(SC_WINDOWTEXT));
    switch (c->type) {
    case CT_BUTTON: paint_button(c); break;
    case CT_CHECK:
    case CT_RADIO:
        th = t_height(c->font);
        if (c->type == CT_CHECK) draw_check(x, y + (h - 13) / 2, c->value, (c->flags & CF_DISABLED) ? 1 : c->pressed ? 2 : 0);
        else draw_radio(x, y + (h - 12) / 2, c->value, (c->flags & CF_DISABLED) ? 1 : c->pressed ? 2 : 0);
        g_text_amp(x + 19, y + (h - th) / 2, c->text, c->font, col);
        if (is_focus(c)) g_focusrect(x + 17, y + (h - th) / 2, t_width_amp(c->font, c->text) + 4, th);
        break;
    case CT_LABEL:
        paint_label(c, col);
        break;
    case CT_GROUP:
        th = t_height(c->font);
        g_rect(x, y + th / 2, w, h - th / 2, SYSC(SC_WINDOWFRAME));
        if (c->text[0]) {
            tw = t_width_amp(c->font, c->text);
            g_fill(x + 6, y, tw + 4, th, bg);
            g_text_amp(x + 8, y, c->text, c->font, col);
        }
        break;
    case CT_EDIT: paint_edit(c); break;
    case CT_LIST: paint_list(c); break;
    case CT_COMBO: paint_combo(c); break;
    case CT_HSCROLL: sb_paint(x, y, w, 0, &c->sb, c->pressed); break;
    case CT_VSCROLL: sb_paint(x, y, h, 1, &c->sb, c->pressed); break;
    case CT_ICON: if (c->img) g_image(c->img, x + (w - c->img->w) / 2, y + (h - c->img->h) / 2); break;
    case CT_FRAME:
        if (c->value == 1) {
            g_hline(x, y, w, SYSC(SC_BTNSHADOW)); g_vline(x, y, h, SYSC(SC_BTNSHADOW));
            g_hline(x, y + h - 1, w, SYSC(SC_BTNHIGHLIGHT)); g_vline(x + w - 1, y, h, SYSC(SC_BTNHIGHLIGHT));
        } else if (c->value == 2) g_fill(x, y, w, h, c->data >= 0 && c->data < 16 ? (int)c->data : 0);
        else g_rect(x, y, w, h, SYSC(SC_WINDOWFRAME));
        break;
    }
}

void ctl_paintall(WINDOW *w)
{
    CONTROL *c;
    GSTATE gs;
    for (c = w->ctl; c; c = c->next) {
        if (c->flags & CF_HIDDEN) continue;
        if (!g_visible(c->r.l - 2, c->r.t - 2, c->r.r - c->r.l + 4, c->r.b - c->r.t + 4)) continue;
        g_save(&gs);
        g_cliprel(c->r.l - 1, c->r.t - 1, c->r.r - c->r.l + 2, c->r.b - c->r.t + 2);
        paint_one(c);
        g_restore(&gs);
    }
}

/* ------------------------------------------------------------ edit logic */
static void edit_caret(CONTROL *c)
{
    int vis = c->r.r - c->r.l - 6, th = t_height(c->font);
    if (c->caret < c->scroll) c->scroll = c->caret;
    while (c->scroll < c->caret && edit_textx(c, c->caret) > vis) c->scroll++;
    if (c->win->focus == c)
        wm_setcaret(c->win, c->r.l + 3 + edit_textx(c, c->caret), c->r.t + (c->r.b - c->r.t - th) / 2, th);
}

static int edit_hit(CONTROL *c, int x)
{
    int i, px = c->r.l + 3, cw;
    for (i = c->scroll; c->text[i]; i++) {
        cw = t_charw(c->font, (c->flags & CF_PASSWORD) ? '*' : (unsigned char)c->text[i]);
        if (x < px + cw / 2) return i;
        px += cw;
    }
    return i;
}

static void edit_delsel(CONTROL *c)
{
    int s0 = c->sel < c->caret ? c->sel : c->caret, s1 = c->sel < c->caret ? c->caret : c->sel;
    if (s0 == s1) return;
    memmove(c->text + s0, c->text + s1, strlen(c->text + s1) + 1);
    c->caret = c->sel = s0;
}

static void edit_insert(CONTROL *c, const char far *s, int n)
{
    int len, i;
    edit_delsel(c);
    len = strlen(c->text);
    if (len + n > c->textmax) n = c->textmax - len;
    if (n <= 0) { wm_beep(); return; }
    memmove(c->text + c->caret + n, c->text + c->caret, len - c->caret + 1);
    for (i = 0; i < n; i++) c->text[c->caret + i] = (s[i] == '\n' || s[i] == '\r' || s[i] == '\t') ? ' ' : s[i];
    c->caret += n;
    c->sel = c->caret;
}

static int edit_key(CONTROL *c, int key, int shift)
{
    int len = strlen(c->text), changed = 0, move = 0, s0, s1;
    unsigned n;
    char far *cl;
    char ch;
    s0 = c->sel < c->caret ? c->sel : c->caret;
    s1 = c->sel < c->caret ? c->caret : c->sel;
    switch (key) {
    case K_LEFT: if (c->caret > 0) c->caret--; move = 1; break;
    case K_RIGHT: if (c->caret < len) c->caret++; move = 1; break;
    case K_HOME: c->caret = 0; move = 1; break;
    case K_END: c->caret = len; move = 1; break;
    case K_BS:
        if (c->flags & CF_READONLY) return 1;
        if (s0 != s1) edit_delsel(c);
        else if (c->caret > 0) { memmove(c->text + c->caret - 1, c->text + c->caret, len - c->caret + 1); c->caret--; c->sel = c->caret; }
        changed = 1;
        break;
    case K_DEL:
        if (c->flags & CF_READONLY) return 1;
        if (s0 != s1) edit_delsel(c);
        else if (c->caret < len) memmove(c->text + c->caret, c->text + c->caret + 1, len - c->caret);
        changed = 1;
        break;
    case 3:
        if (s1 > s0 && !(c->flags & CF_PASSWORD)) clip_settext(c->text + s0, s1 - s0);
        return 1;
    case 24:
        if (s1 > s0 && !(c->flags & CF_PASSWORD) && !(c->flags & CF_READONLY)) { clip_settext(c->text + s0, s1 - s0); edit_delsel(c); changed = 1; }
        break;
    case 22:
        if (c->flags & CF_READONLY) return 1;
        cl = clip_gettext(&n);
        if (cl && n) { edit_insert(c, cl, n > 255 ? 255 : (int)n); changed = 1; }
        break;
    case 1:
        c->sel = 0; c->caret = len;
        break;
    default:
        if (key >= 32 && key < 256 && key != 127) {
            if (c->flags & CF_READONLY) return 1;
            ch = (char)key;
            edit_insert(c, (char far *)&ch, 1);
            changed = 1;
            break;
        }
        return 0;
    }
    if (move && !(shift & KS_SHIFT)) c->sel = c->caret;
    edit_caret(c);
    ctl_invalidate(c);
    if (changed) wm_send(c->win, WM_COMMAND, c->id, CN_CHANGE);
    return 1;
}

/* ------------------------------------------------------------ combo dropdown */
typedef struct { CONTROL *c; RECT r; int top, sel, vis, ih; } DROP;
static DROP drop;

static void drop_paint(void *ctx)
{
    DROP *d = (DROP *)ctx;
    CONTROL *c = d->c;
    int i, yy, x = d->r.l, w = d->r.r - d->r.l, tc, tx, sbv = c->nitems > d->vis;
    SCROLL s;
    g_rect(x, d->r.t, w, d->r.b - d->r.t, SYSC(SC_WINDOWFRAME));
    g_fill(x + 1, d->r.t + 1, w - 2, d->r.b - d->r.t - 2, SYSC(SC_WINDOW));
    for (i = d->top, yy = d->r.t + 1; i < c->nitems && i < d->top + d->vis; i++, yy += d->ih) {
        tc = SYSC(SC_WINDOWTEXT);
        tx = x + 3;
        if (i == d->sel) { g_fill(x + 1, yy, w - 2 - (sbv ? 16 : 0), d->ih, SYSC(SC_HIGHLIGHT)); tc = SYSC(SC_HIGHLIGHTTEXT); }
        if (c->items[i].icon) { g_image(c->items[i].icon, tx, yy + (d->ih - c->items[i].icon->h) / 2); tx += c->items[i].icon->w + 3; }
        g_text(tx, yy + (d->ih - t_height(c->font)) / 2, c->items[i].text, c->font, tc);
    }
    if (sbv) {
        s.min = 0; s.max = c->nitems - d->vis; s.pos = d->top; s.page = d->vis;
        sb_paint(d->r.r - 17, d->r.t, d->r.b - d->r.t, 1, &s, 0);
    }
}

static void combo_drop(WINDOW *w, CONTROL *c)
{
    RECT cl;
    EVENT e;
    int done = 0, chosen = -1, inlist, sbv, firstup = 1, h, i;
    if (!c->nitems) return;
    wm_client(w, &cl);
    drop.c = c;
    drop.ih = (c->flags & CF_ICONS) ? 18 : t_height(c->font);
    drop.vis = c->nitems < 8 ? c->nitems : 8;
    drop.sel = c->value;
    drop.top = 0;
    if (drop.sel >= drop.vis) drop.top = drop.sel - drop.vis + 1;
    h = drop.vis * drop.ih + 2;
    r_set(&drop.r, cl.l + c->r.l, cl.t + c->r.b - 1, c->r.r - c->r.l, h);
    if (drop.r.b > SCR_H) r_off(&drop.r, 0, -(h + (c->r.b - c->r.t) - 2));
    sbv = c->nitems > drop.vis;
    wm_overlay(&drop.r, drop_paint, &drop);
    while (!done && !wm_quit) {
        if (!wm_isvalid(w)) return;
        if (!wm_pump_ev(&e)) continue;
        inlist = r_in(&drop.r, e.x, e.y) && !(sbv && e.x >= drop.r.r - 17);
        switch (e.type) {
        case EV_MOVE:
            if (inlist && (ms_b & 1 || 1)) {
                i = drop.top + (e.y - drop.r.t - 1) / drop.ih;
                if (i >= c->nitems) i = c->nitems - 1;
                if (i < 0) i = 0;
                if (i != drop.sel) { drop.sel = i; wm_overlay(&drop.r, drop_paint, &drop); }
            }
            break;
        case EV_LDOWN: case EV_LDBL:
            if (r_in(&drop.r, e.x, e.y) && sbv && e.x >= drop.r.r - 17) {
                int p = e.y - drop.r.t;
                if (p < 16) drop.top--;
                else if (p >= drop.r.b - drop.r.t - 16) drop.top++;
                else if (p < (drop.r.b - drop.r.t) / 2) drop.top -= drop.vis;
                else drop.top += drop.vis;
                if (drop.top > c->nitems - drop.vis) drop.top = c->nitems - drop.vis;
                if (drop.top < 0) drop.top = 0;
                wm_overlay(&drop.r, drop_paint, &drop);
            } else if (!inlist) done = 1;
            firstup = 0;
            break;
        case EV_LUP:
            if (inlist) { chosen = drop.sel; done = 1; }
            else if (!firstup && !r_in(&drop.r, e.x, e.y)) done = 1;
            firstup = 0;
            break;
        case EV_KEY:
            if (e.key == K_ESC || e.key == K_TAB) done = 1;
            else if (e.key == K_ENTER) { chosen = drop.sel; done = 1; }
            else if (e.key == K_UP || e.key == K_DOWN || e.key == K_PGUP || e.key == K_PGDN || e.key == K_HOME || e.key == K_END) {
                i = drop.sel;
                if (e.key == K_UP) i--;
                if (e.key == K_DOWN) i++;
                if (e.key == K_PGUP) i -= drop.vis;
                if (e.key == K_PGDN) i += drop.vis;
                if (e.key == K_HOME) i = 0;
                if (e.key == K_END) i = c->nitems - 1;
                if (i < 0) i = 0;
                if (i >= c->nitems) i = c->nitems - 1;
                drop.sel = i;
                if (i < drop.top) drop.top = i;
                if (i >= drop.top + drop.vis) drop.top = i - drop.vis + 1;
                wm_overlay(&drop.r, drop_paint, &drop);
            }
            break;
        case EV_RDOWN: case EV_ALTUP:
            done = 1;
            break;
        }
    }
    wm_overlay(NULL, NULL, &drop);
    if (chosen >= 0 && chosen != c->value) {
        c->value = chosen;
        ctl_invalidate(c);
        wm_send(w, WM_COMMAND, c->id, CN_SELCHANGE);
    }
}

/* ------------------------------------------------------------ mouse */
static int track_press(WINDOW *w, CONTROL *c)
{
    EVENT e;
    RECT cl, r;
    int in = 1;
    wm_client(w, &cl);
    r = c->r;
    r_off(&r, cl.l, cl.t);
    c->pressed = 1;
    ctl_invalidate(c);
    while (ms_b & 1) {
        if (!wm_isvalid(w)) return 0;
        if (!wm_pump_ev(&e)) continue;
        if (e.type == EV_LUP) break;
        if (e.type == EV_MOVE) {
            int i = r_in(&r, e.x, e.y);
            if (i != in) { in = i; c->pressed = in; ctl_invalidate(c); }
        }
    }
    if (!wm_isvalid(w)) return 0;
    c->pressed = 0;
    ctl_invalidate(c);
    return in;
}

int ctl_mouse(WINDOW *w, int msg, int x, int y)
{
    CONTROL *c, *hitc = NULL;
    RECT cl;
    EVENT e;
    int i, ih, vis, old, sbv, id;
    if (msg != WM_LBUTTONDOWN && msg != WM_LBUTTONDBLCLK) return 0;
    for (c = w->ctl; c; c = c->next)
        if (!(c->flags & CF_HIDDEN) && r_in(&c->r, x, y)) hitc = c;
    c = hitc;
    if (!c) return 0;
    if (c->type == CT_LABEL || c->type == CT_GROUP || c->type == CT_FRAME || c->type == CT_ICON) return 0;
    if (c->flags & CF_DISABLED) return 1;
    id = c->id;
    if (c->type == CT_USER) { ctl_focus(w, c); return 0; }
    ctl_focus(w, c);
    wm_client(w, &cl);
    switch (c->type) {
    case CT_BUTTON:
        if (track_press(w, c)) wm_send(w, WM_COMMAND, id, CN_CLICKED);
        return 1;
    case CT_CHECK:
        if (track_press(w, c)) {
            c = ctl_find(w, id);
            if (c) { c->value = !c->value; ctl_invalidate(c); wm_send(w, WM_COMMAND, id, CN_CLICKED); }
        }
        return 1;
    case CT_RADIO:
        if (track_press(w, c)) {
            ctl_setvalue(w, id, 1);
            wm_send(w, WM_COMMAND, id, msg == WM_LBUTTONDBLCLK ? CN_DBLCLK : CN_CLICKED);
        }
        return 1;
    case CT_EDIT:
        if (msg == WM_LBUTTONDBLCLK) { c->sel = 0; c->caret = strlen(c->text); edit_caret(c); ctl_invalidate(c); return 1; }
        c->caret = c->sel = edit_hit(c, x);
        edit_caret(c);
        ctl_invalidate(c);
        while (ms_b & 1) {
            if (!wm_isvalid(w)) return 1;
            if (!wm_pump_ev(&e)) continue;
            if (e.type == EV_LUP) break;
            if (e.type == EV_MOVE) {
                i = edit_hit(c, e.x - cl.l);
                if (e.x - cl.l < c->r.l + 3 && c->scroll > 0) { c->scroll--; i = c->scroll; }
                if (i != c->caret) { c->caret = i; edit_caret(c); ctl_invalidate(c); }
            }
        }
        return 1;
    case CT_LIST:
        ih = item_h(c);
        vis = (c->r.b - c->r.t - 2) / ih;
        sbv = c->nitems > vis;
        if (sbv && x >= c->r.r - 17) {
            SCROLL *s = &c->sb;
            s->min = 0; s->max = c->nitems - vis; s->pos = c->top; s->page = vis;
            sb_track(w, cl.l + c->r.r - 17, cl.t + c->r.t, c->r.b - c->r.t, 1, s,
                     sb_hit(c->r.b - c->r.t, 1, s, y - c->r.t), c);
            c = ctl_find(w, id);
            if (c) { c->top = c->sb.pos; ctl_invalidate(c); }
            return 1;
        }
        old = c->value;
        for (;;) {
            i = c->top + (y - c->r.t - 1) / ih;
            if (y < c->r.t + 1 && c->top > 0) { c->top--; i = c->top; }
            if (y >= c->r.b - 1 && c->top + vis < c->nitems) { c->top++; i = c->top + vis - 1; }
            if (i >= c->nitems) i = c->nitems - 1;
            if (i < 0) i = 0;
            if (c->nitems && i != c->value) { c->value = i; ctl_invalidate(c); }
            if (!(ms_b & 1)) break;
            if (!wm_pump_ev(&e)) continue;
            if (!wm_isvalid(w)) return 1;
            if (e.type == EV_LUP) break;
            if (e.type == EV_MOVE) y = e.y - cl.t;
        }
        if (c->value != old) wm_send(w, WM_COMMAND, id, CN_SELCHANGE);
        if (msg == WM_LBUTTONDBLCLK && wm_isvalid(w) && (c = ctl_find(w, id)) != NULL && c->value >= 0)
            wm_send(w, WM_COMMAND, id, CN_DBLCLK);
        return 1;
    case CT_COMBO:
        c->pressed = (x >= c->r.r - 17);
        ctl_invalidate(c);
        combo_drop(w, c);
        c = ctl_find(w, id);
        if (c) { c->pressed = 0; ctl_invalidate(c); }
        return 1;
    case CT_HSCROLL:
        sb_track(w, cl.l + c->r.l, cl.t + c->r.t, c->r.r - c->r.l, 0, &c->sb, sb_hit(c->r.r - c->r.l, 0, &c->sb, x - c->r.l), c);
        return 1;
    case CT_VSCROLL:
        sb_track(w, cl.l + c->r.l, cl.t + c->r.t, c->r.b - c->r.t, 1, &c->sb, sb_hit(c->r.b - c->r.t, 1, &c->sb, y - c->r.t), c);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------ keyboard */
int ctl_key(WINDOW *w, int key, int shift)
{
    CONTROL *c = w->focus, *f, *l, *p, *q;
    int i, vis, old, id;
    if (!c || (c->flags & (CF_DISABLED | CF_HIDDEN))) return 0;
    id = c->id;
    switch (c->type) {
    case CT_BUTTON:
        if (key == ' ') { wm_send(w, WM_COMMAND, id, CN_CLICKED); return 1; }
        if ((w->style & WS_DIALOG) && (key == K_RIGHT || key == K_DOWN || key == K_LEFT || key == K_UP)) {
            for (p = c; p; ) {
                if (key == K_RIGHT || key == K_DOWN) { p = p->next; if (!p) p = w->ctl; }
                else { for (q = w->ctl; q && q->next != p; q = q->next) ; p = q ? q : NULL; if (!p) for (p = w->ctl; p->next; p = p->next) ; }
                if (p == c) break;
                if (p->type == CT_BUTTON && !(p->flags & (CF_DISABLED | CF_HIDDEN))) { ctl_focus(w, p); break; }
            }
            return 1;
        }
        return 0;
    case CT_CHECK:
        if (key == ' ') { c->value = !c->value; ctl_invalidate(c); wm_send(w, WM_COMMAND, id, CN_CLICKED); return 1; }
        return 0;
    case CT_RADIO:
        if (key == ' ') { ctl_setvalue(w, id, 1); wm_send(w, WM_COMMAND, id, CN_CLICKED); return 1; }
        if (key == K_UP || key == K_DOWN || key == K_LEFT || key == K_RIGHT) {
            radio_group(c, &f, &l);
            if (key == K_DOWN || key == K_RIGHT) p = (c == l) ? f : c->next;
            else { if (c == f) p = l; else { for (p = f; p->next != c; p = p->next) ; } }
            while (p && (p->flags & CF_DISABLED) && p != c) p = (p == l) ? f : p->next;
            if (p && p != c) {
                ctl_focus(w, p);
                ctl_setvalue(w, p->id, 1);
                wm_send(w, WM_COMMAND, p->id, CN_CLICKED);
            }
            return 1;
        }
        return 0;
    case CT_EDIT:
        if (key == K_TAB || key == K_STAB || key == K_ENTER || key == K_ESC) return 0;
        if (key >= K_EXT && key != K_LEFT && key != K_RIGHT && key != K_HOME && key != K_END && key != K_DEL) return 0;
        return edit_key(c, key, shift);
    case CT_LIST:
        vis = (c->r.b - c->r.t - 2) / item_h(c);
        old = c->value;
        i = c->value;
        switch (key) {
        case K_UP: i--; break;
        case K_DOWN: i++; break;
        case K_PGUP: i -= vis; break;
        case K_PGDN: i += vis; break;
        case K_HOME: i = 0; break;
        case K_END: i = c->nitems - 1; break;
        default:
            if (key > ' ' && key < 127) {
                int k, n = c->nitems;
                for (k = 1; k <= n; k++) {
                    int j = (c->value + k + n) % n;
                    if (n && (c->items[j].text[0] & 0xDF) == (key & 0xDF)) { i = j; break; }
                }
                if (k > n) return 1;
                break;
            }
            return 0;
        }
        if (!c->nitems) return 1;
        if (i < 0) i = 0;
        if (i >= c->nitems) i = c->nitems - 1;
        ctl_setvalue(w, id, i);
        if (i != old) wm_send(w, WM_COMMAND, id, CN_SELCHANGE);
        return 1;
    case CT_COMBO:
        if (key == K_F4 || (key == K_DOWN && (shift & KS_ALT))) { combo_drop(w, c); return 1; }
        old = c->value; i = old;
        if (key == K_UP || key == K_LEFT) i--;
        else if (key == K_DOWN || key == K_RIGHT) i++;
        else if (key == K_HOME) i = 0;
        else if (key == K_END) i = c->nitems - 1;
        else if (key > ' ' && key < 127) {
            int k, n = c->nitems;
            for (k = 1; k <= n; k++) {
                int j = (c->value + k + n) % n;
                if ((c->items[j].text[0] & 0xDF) == (key & 0xDF)) { i = j; break; }
            }
        } else return 0;
        if (!c->nitems) return 1;
        if (i < 0) i = 0;
        if (i >= c->nitems) i = c->nitems - 1;
        if (i != old) { c->value = i; ctl_invalidate(c); wm_send(w, WM_COMMAND, id, CN_SELCHANGE); }
        return 1;
    case CT_HSCROLL: case CT_VSCROLL: {
        int code = -1;
        if (key == K_LEFT || key == K_UP) code = SB_LINEUP;
        else if (key == K_RIGHT || key == K_DOWN) code = SB_LINEDOWN;
        else if (key == K_PGUP) code = SB_PAGEUP;
        else if (key == K_PGDN) code = SB_PAGEDOWN;
        else if (key == K_HOME) code = SB_TOP;
        else if (key == K_END) code = SB_BOTTOM;
        if (code < 0) return 0;
        sb_notify(w, c->type == CT_VSCROLL, code, 0, c);
        return 1;
    }
    }
    return 0;
}

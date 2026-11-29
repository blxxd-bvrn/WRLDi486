/* SOL.C - Solitaire (Klondike), a recreation of the Windows 3.1 SOL.EXE */
#include "wrld.h"

#define CW 71
#define CH 96
#define NPILE 13
#define P_STOCK 0
#define P_WASTE 1
#define P_FOUND 2
#define P_TAB 6
#define FUP 0x80
#define DYD 3
#define DYU 21
#define WFAN 14
#define TOPY 6
#define TABY (TOPY + CH + 12)
#define SBH 20
#define NBACKS 12

#define SC_STD 0
#define SC_VEGAS 1
#define SC_NONE 2

#define ID_DEAL 101
#define ID_UNDO 102
#define ID_DECK 103
#define ID_OPTIONS 104
#define ID_EXIT 105
#define ID_ABOUT 110

void sol_face(int x, int y, int card);
void sol_back(int x, int y, int kind);
void sol_blank(int x, int y, int fill);
void sol_empty(int x, int y);

typedef struct { int n; BYTE c[52]; } PILE;

typedef struct {
    PILE p[NPILE];
    long score;
    int wfan;                       /* waste cards fanned from the last deal */
    int recycles;
    int tpen;                       /* time penalties taken */
} GAME;

typedef struct {
    GAME g, undo;
    int canundo;
    int draw3, scoring, timed, status, outline, keep, back;
    long bank;
    int time, started, won;
    long bonus;
    /* mouse / drag */
    int pending, dragging, dsrc, didx, dcnt, ddy, grabx, graby, dpx, dpy, downx, downy;
    IMAGE *backimg;
    int backimg_kind;
    /* win animation */
    int anim, ask, asking;
    IMAGE *aimg;
    int afound, aleft, aflying;
    long ax, ay, avx, avy;
    long astart, asteps;
    int ancx, ancy;                 /* uncovered foundation redraw */
    int anfound;
} SOL;

static MENUITEM m_game[] = {
    {"&Deal", ID_DEAL, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Undo", ID_UNDO, 0, NULL},
    {"De&ck...", ID_DECK, 0, NULL},
    {"&Options...", ID_OPTIONS, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", ID_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About Solitaire...", ID_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&Game", 0, 0, m_game},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static const char sec[] = "Solitaire";

/* ------------------------------------------------------------ helpers */
#define SUIT(c) (((c) & 0x7F) / 13)
#define RANK(c) (((c) & 0x7F) % 13)
#define RED(c) (SUIT(c) == 1 || SUIT(c) == 2)

static int gapx(WINDOW *w)
{
    int g = (wm_cw(w) - 7 * CW) / 8;
    return g < 2 ? 2 : g;
}

static int col_x(WINDOW *w, int i)
{
    int g = gapx(w);
    return g + i * (CW + g);
}

static int play_h(WINDOW *w, SOL *d)
{
    return wm_ch(w) - (d->status ? SBH : 0);
}

static int tab_dyu(WINDOW *w, SOL *d, int p)
{
    PILE *pl = &d->g.p[p];
    int nd = 0, nu = 0, i, avail, dy = DYU;
    for (i = 0; i < pl->n - 1; i++) { if (pl->c[i] & FUP) nu++; else nd++; }
    if (!nu) return dy;
    avail = play_h(w, d) - TABY - CH - 2;
    if (nd * DYD + nu * dy > avail) {
        dy = (avail - nd * DYD) / nu;
        if (dy < 6) dy = 6;
    }
    return dy;
}

static int stock_off(int i)
{
    int o = i / 10;
    return o > 2 ? 2 : o;
}

static int waste_fan(SOL *d)
{
    int n = d->g.p[P_WASTE].n, f = d->g.wfan;
    if (f < 1) f = 1;
    if (f > n) f = n;
    return f;
}

/* position of card i in pile p */
static void card_pos(WINDOW *w, SOL *d, int p, int i, int *x, int *y)
{
    PILE *pl = &d->g.p[p];
    int k, dyu, f;
    if (p == P_STOCK) { *x = col_x(w, 0) + 2 * stock_off(i); *y = TOPY + stock_off(i); return; }
    if (p == P_WASTE) {
        f = waste_fan(d);
        *x = col_x(w, 1);
        *y = TOPY;
        if (i >= pl->n - f) *x += (i - (pl->n - f)) * WFAN;
        return;
    }
    if (p < P_TAB) { *x = col_x(w, 3 + p - P_FOUND); *y = TOPY; return; }
    *x = col_x(w, p - P_TAB);
    *y = TABY;
    dyu = tab_dyu(w, d, p);
    for (k = 0; k < i && k < pl->n; k++) *y += (pl->c[k] & FUP) ? dyu : DYD;
}

static void pile_area(WINDOW *w, SOL *d, int p, RECT *r)
{
    int x, y;
    card_pos(w, d, p, 0, &x, &y);
    if (p == P_STOCK) r_set(r, x, y, CW + 6, CH + 3);
    else if (p == P_WASTE) r_set(r, x, y, CW + 2 * WFAN + 1, CH);
    else if (p < P_TAB) r_set(r, x, y, CW, CH);
    else r_set(r, x, y, CW, play_h(w, d) - y);
}

static void inval_pile(WINDOW *w, SOL *d, int p)
{
    RECT r;
    pile_area(w, d, p, &r);
    wm_invalrect(w, r.l, r.t, r.r - r.l, r.b - r.t);
}

static void inval_status(WINDOW *w, SOL *d)
{
    if (d->status) wm_invalrect(w, 0, wm_ch(w) - SBH, wm_cw(w), SBH);
}

static void drag_rect(SOL *d, RECT *r)
{
    r_set(r, d->dpx, d->dpy, CW, CH + (d->dcnt - 1) * d->ddy);
}

static void add_score(SOL *d, long pts)
{
    if (d->scoring == SC_NONE) return;
    d->g.score += pts;
    if (d->scoring == SC_STD && d->g.score < 0) d->g.score = 0;
    if (d->scoring == SC_VEGAS) d->bank = d->g.score;
}

static void snapshot(SOL *d)
{
    d->undo = d->g;
    d->canundo = 1;
    d->started = 1;
}

static void ensure_backimg(SOL *d)
{
    GSTATE gs;
    if (d->backimg && d->backimg_kind == d->back) return;
    if (!d->backimg) d->backimg = img_new(CW, CH, 0, C_NONE);
    if (!d->backimg) return;
    g_save(&gs);
    g_target(d->backimg);
    g_fill(0, 0, CW, CH, C_NONE);
    sol_back(0, 0, d->back);
    g_restore(&gs);
    d->backimg_kind = d->back;
}

static void draw_back(SOL *d, int x, int y)
{
    if (d->backimg && d->backimg_kind == d->back) g_image(d->backimg, x, y);
    else sol_back(x, y, d->back);
}

/* draw a card clipped to its visible top vh pixels */
static void draw_card(SOL *d, int x, int y, int c, int vh)
{
    GSTATE gs;
    if (vh > CH) vh = CH;
    if (!g_visible(x, y, CW, vh)) return;
    g_save(&gs);
    if (vh < CH) g_cliprel(x, y, CW, vh);
    if (c & FUP) sol_face(x, y, c & 0x7F);
    else draw_back(d, x, y);
    g_restore(&gs);
}

/* ------------------------------------------------------------ game */
static int can_redeal(SOL *d)
{
    if (d->scoring != SC_VEGAS) return 1;
    return d->g.recycles < (d->draw3 ? 2 : 0);
}

static void new_game(WINDOW *w, SOL *d)
{
    BYTE deck[52];
    int i, j, t, k;
    long prev = d->bank;
    for (i = 0; i < 52; i++) deck[i] = (BYTE)i;
    for (i = 51; i > 0; i--) {
        j = (int)(((long)rand() * 32768L + rand()) % (i + 1));
        t = deck[i]; deck[i] = deck[j]; deck[j] = (BYTE)t;
    }
    memset(&d->g, 0, sizeof(GAME));
    k = 0;
    for (i = 0; i < 7; i++) {
        PILE *p = &d->g.p[P_TAB + i];
        for (j = 0; j <= i; j++) p->c[p->n++] = deck[k++];
        p->c[p->n - 1] |= FUP;
    }
    while (k < 52) d->g.p[P_STOCK].c[d->g.p[P_STOCK].n++] = deck[k++];
    d->g.score = 0;
    if (d->scoring == SC_VEGAS) {
        d->g.score = (d->keep ? prev : 0) - 52;
        d->bank = d->g.score;
    }
    d->canundo = 0;
    d->time = 0; d->started = 0; d->won = 0; d->bonus = 0;
    d->pending = d->dragging = 0;
    if (w) wm_invalidate(w);
}

static int legal(SOL *d, int dst, int card, int cnt)
{
    PILE *p = &d->g.p[dst];
    int top;
    if (dst >= P_FOUND && dst < P_TAB) {
        if (cnt != 1) return 0;
        if (!p->n) return RANK(card) == 0;
        top = p->c[p->n - 1];
        return SUIT(top) == SUIT(card) && RANK(card) == RANK(top) + 1;
    }
    if (dst >= P_TAB) {
        if (!p->n) return RANK(card) == 12;
        top = p->c[p->n - 1];
        if (!(top & FUP)) return 0;
        return RED(top) != RED(card) && RANK(card) + 1 == RANK(top);
    }
    return 0;
}

static void start_anim(WINDOW *w, SOL *d);

static void check_win(WINDOW *w, SOL *d)
{
    int i, n = 0;
    for (i = 0; i < 4; i++) n += d->g.p[P_FOUND + i].n;
    if (n != 52 || d->won) return;
    d->won = 1;
    d->canundo = 0;
    if (d->scoring == SC_STD && d->timed && d->time >= 30) {
        d->bonus = 700000L / d->time;
        add_score(d, d->bonus);
    }
    inval_status(w, d);
    start_anim(w, d);
}

static void do_move(WINDOW *w, SOL *d, int src, int idx, int dst)
{
    PILE *s = &d->g.p[src], *t = &d->g.p[dst];
    int cnt = s->n - idx, i;
    int tofound = dst >= P_FOUND && dst < P_TAB, fromfound = src >= P_FOUND && src < P_TAB;
    snapshot(d);
    for (i = 0; i < cnt; i++) t->c[t->n++] = s->c[idx + i];
    s->n = idx;
    if (src == P_WASTE && d->g.wfan > 1) d->g.wfan--;
    if (d->scoring == SC_STD) {
        if (src == P_WASTE && dst >= P_TAB) add_score(d, 5);
        if (tofound && !fromfound) add_score(d, 10);
        if (fromfound && dst >= P_TAB) add_score(d, -15);
    } else if (d->scoring == SC_VEGAS) {
        if (tofound && !fromfound) add_score(d, 5);
        if (fromfound && !tofound) add_score(d, -5);
    }
    inval_pile(w, d, src);
    inval_pile(w, d, dst);
    inval_status(w, d);
    check_win(w, d);
}

static void click_stock(WINDOW *w, SOL *d)
{
    PILE *s = &d->g.p[P_STOCK], *wp = &d->g.p[P_WASTE];
    int k, i;
    if (s->n) {
        snapshot(d);
        k = d->draw3 ? 3 : 1;
        if (k > s->n) k = s->n;
        for (i = 0; i < k; i++) wp->c[wp->n++] = (BYTE)(s->c[--s->n] | FUP);
        d->g.wfan = k;
    } else if (wp->n) {
        if (!can_redeal(d)) return;
        snapshot(d);
        while (wp->n) s->c[s->n++] = (BYTE)(wp->c[--wp->n] & 0x7F);
        d->g.recycles++;
        d->g.wfan = 0;
        if (d->scoring == SC_STD) {
            if (!d->draw3) add_score(d, -100);
            else if (d->g.recycles >= 3) add_score(d, -20);
        }
        inval_status(w, d);
    } else return;
    inval_pile(w, d, P_STOCK);
    inval_pile(w, d, P_WASTE);
}

/* hit test: returns pile, *idx = card index (-1 = empty pile spot) or -2 nothing */
static int hit(WINDOW *w, SOL *d, int mx, int my, int *idx)
{
    int p, i, x, y, n;
    RECT r;
    for (p = 0; p < NPILE; p++) {
        n = d->g.p[p].n;
        if (p >= P_TAB) {
            for (i = n - 1; i >= 0; i--) {
                card_pos(w, d, p, i, &x, &y);
                if (mx >= x && mx < x + CW && my >= y && my < y + CH) { *idx = i; return p; }
            }
            card_pos(w, d, p, 0, &x, &y);
            if (!n && mx >= x && mx < x + CW && my >= y && my < y + CH) { *idx = -1; return p; }
            continue;
        }
        if (n) {
            card_pos(w, d, p, n - 1, &x, &y);
            if (mx >= x && mx < x + CW && my >= y && my < y + CH) { *idx = n - 1; return p; }
        }
        pile_area(w, d, p, &r);
        if (p == P_WASTE) r.r = r.l + CW;
        if (r_in(&r, mx, my)) { *idx = n ? -2 : -1; if (p == P_STOCK) *idx = n - 1; return p; }
    }
    *idx = -2;
    return -1;
}

static int find_drop(WINDOW *w, SOL *d)
{
    int p, best = -1, x, y, n;
    long area, ba = 0;
    RECT a, b, t;
    int card = d->g.p[d->dsrc].c[d->didx];
    r_set(&a, d->dpx, d->dpy, CW, CH);
    for (p = P_FOUND; p < NPILE; p++) {
        if (p == d->dsrc) continue;
        n = d->g.p[p].n;
        card_pos(w, d, p, n ? n - 1 : 0, &x, &y);
        r_set(&b, x, y, CW, CH);
        if (!r_inter(&t, &a, &b)) continue;
        area = (long)(t.r - t.l) * (t.b - t.t);
        if (area > ba && legal(d, p, card, d->dcnt)) { ba = area; best = p; }
    }
    return best;
}

static void end_drag(WINDOW *w, SOL *d, int drop)
{
    RECT r;
    int dst = -1, src = d->dsrc;
    drag_rect(d, &r);
    wm_invalrect(w, r.l, r.t, r.r - r.l, r.b - r.t);
    if (drop) dst = find_drop(w, d);
    d->dragging = 0;
    d->pending = 0;
    inval_pile(w, d, src);
    if (dst >= 0) do_move(w, d, src, d->didx, dst);
}

static int auto_found(WINDOW *w, SOL *d, int src)
{
    PILE *s = &d->g.p[src];
    int f, c;
    if (!s->n) return 0;
    c = s->c[s->n - 1];
    if (!(c & FUP)) return 0;
    for (f = P_FOUND; f < P_TAB; f++)
        if (legal(d, f, c, 1)) { do_move(w, d, src, s->n - 1, f); return 1; }
    return 0;
}

static void mouse_down(WINDOW *w, SOL *d, int mx, int my)
{
    int idx, p;
    PILE *pl;
    d->pending = 0;
    if (d->won) return;
    p = hit(w, d, mx, my, &idx);
    if (p < 0) return;
    pl = &d->g.p[p];
    if (p == P_STOCK) { click_stock(w, d); return; }
    if (idx < 0) return;
    if (!(pl->c[idx] & FUP)) {
        if (p >= P_TAB && idx == pl->n - 1) {
            snapshot(d);
            pl->c[idx] |= FUP;
            if (d->scoring == SC_STD) add_score(d, 5);
            inval_pile(w, d, p);
            inval_status(w, d);
        }
        return;
    }
    if (p < P_TAB && idx != pl->n - 1) return;
    d->pending = 1;
    d->dsrc = p; d->didx = idx; d->dcnt = pl->n - idx;
    d->ddy = p >= P_TAB ? tab_dyu(w, d, p) : DYU;
    card_pos(w, d, p, idx, &d->dpx, &d->dpy);
    d->grabx = mx - d->dpx; d->graby = my - d->dpy;
    d->downx = mx; d->downy = my;
}

static void mouse_move(WINDOW *w, SOL *d, int mx, int my)
{
    RECT r;
    if (!d->pending) return;
    if (!d->dragging) {
        if (abs(mx - d->downx) < 2 && abs(my - d->downy) < 2) return;
        d->dragging = 1;
        if (!d->outline) inval_pile(w, d, d->dsrc);
    }
    drag_rect(d, &r);
    wm_invalrect(w, r.l, r.t, r.r - r.l, r.b - r.t);
    d->dpx = mx - d->grabx; d->dpy = my - d->graby;
    drag_rect(d, &r);
    wm_invalrect(w, r.l, r.t, r.r - r.l, r.b - r.t);
}

/* ------------------------------------------------------------ painting */
static void paint_pile(WINDOW *w, SOL *d, int p)
{
    PILE *pl = &d->g.p[p];
    int n = pl->n, i, x, y, y2, from, dyu;
    if (d->dragging && !d->outline && p == d->dsrc) n = d->didx;
    if (p == P_STOCK) {
        card_pos(w, d, p, 0, &x, &y);
        if (!n) {
            if (!g_visible(x, y, CW, CH)) return;
            sol_empty(x, y);
            if (can_redeal(d)) {
                g_ellipse(x + 16, y + 28, 40, 40, C_LIME, 0);
                g_ellipse(x + 17, y + 29, 38, 38, C_LIME, 0);
                g_ellipse(x + 18, y + 30, 36, 36, C_LIME, 0);
            } else {
                g_thickline(x + 20, y + 32, x + 50, y + 62, C_RED, 4);
                g_thickline(x + 50, y + 32, x + 20, y + 62, C_RED, 4);
            }
            return;
        }
        for (i = 0; i <= stock_off(n - 1); i++) draw_card(d, x + 2 * i, y + i, 0, CH);
        return;
    }
    if (p < P_TAB) {
        if (!n) {
            card_pos(w, d, p, 0, &x, &y);
            if (g_visible(x, y, CW, CH)) sol_empty(x, y);
            return;
        }
        from = n - 1;
        if (p == P_WASTE) from = pl->n - waste_fan(d) - 1;
        else if (d->dragging && !d->outline && p == d->dsrc) from = n - 1;
        if (from < 0) from = 0;
        if (from > n - 1) from = n - 1;
        for (i = from; i < n; i++) {
            card_pos(w, d, p, i, &x, &y);
            draw_card(d, x, y, pl->c[i], CH);
        }
        return;
    }
    if (!n) {
        card_pos(w, d, p, 0, &x, &y);
        if (g_visible(x, y, CW, CH)) sol_empty(x, y);
        return;
    }
    card_pos(w, d, p, 0, &x, &y);
    dyu = tab_dyu(w, d, p);
    for (i = 0; i < n; i++) {
        if (i < n - 1) {
            y2 = y + ((pl->c[i] & FUP) ? dyu : DYD);
            draw_card(d, x, y, pl->c[i], y2 - y + 2);
            y = y2;
        } else draw_card(d, x, y, pl->c[i], CH);
    }
}

static void paint_status(WINDOW *w, SOL *d)
{
    char buf[80], t[32];
    int cw = wm_cw(w), y = wm_ch(w) - SBH;
    if (!g_visible(0, y, cw, SBH)) return;
    g_fill(0, y, cw, SBH, SYSC(SC_WINDOW));
    g_hline(0, y, cw, C_BLACK);
    buf[0] = 0;
    if (d->bonus) { sprintf(t, "Bonus: %ld   ", d->bonus); strcat(buf, t); }
    if (d->scoring == SC_STD) { sprintf(t, "Score: %ld", d->g.score); strcat(buf, t); }
    else if (d->scoring == SC_VEGAS) {
        if (d->g.score < 0) sprintf(t, "Score: -$%ld", -d->g.score);
        else sprintf(t, "Score: $%ld", d->g.score);
        strcat(buf, t);
    }
    if (d->timed) { sprintf(t, "%sTime: %d", buf[0] ? "   " : "", d->time); strcat(buf, t); }
    g_text(cw - t_width(FNT_SYSTEM, buf) - 10, y + 2, buf, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
}

static void paint(WINDOW *w, SOL *d)
{
    int p, i, ph = play_h(w, d), cw = wm_cw(w);
    RECT r;
    g_fill(0, 0, cw, ph, C_GREEN);
    ensure_backimg(d);
    for (p = 0; p < NPILE; p++) {
        pile_area(w, d, p, &r);
        if (g_visible(r.l, r.t, r.r - r.l, r.b - r.t)) paint_pile(w, d, p);
    }
    if (d->dragging) {
        PILE *pl = &d->g.p[d->dsrc];
        drag_rect(d, &r);
        if (d->outline) {
            int ww = r.r - r.l, hh = r.b - r.t;
            g_invert(r.l, r.t, ww, 1);
            g_invert(r.l, r.b - 1, ww, 1);
            g_invert(r.l, r.t + 1, 1, hh - 2);
            g_invert(r.r - 1, r.t + 1, 1, hh - 2);
        } else {
            for (i = 0; i < d->dcnt; i++)
                draw_card(d, d->dpx, d->dpy + i * d->ddy, pl->c[d->didx + i], i < d->dcnt - 1 ? d->ddy + 2 : CH);
        }
    }
    if (d->status) paint_status(w, d);
}

/* ------------------------------------------------------------ win animation */
static void anim_draw(WINDOW *w, void *ctx)
{
    SOL *d = (SOL *)ctx;
    (void)w;
    if (d->anfound) {
        PILE *pl = &d->g.p[P_FOUND + d->afound];
        if (pl->n) sol_face(d->ancx, d->ancy, pl->c[pl->n - 1] & 0x7F);
        else { g_fill(d->ancx, d->ancy, CW, CH, C_GREEN); sol_empty(d->ancx, d->ancy); }
    }
    g_image(d->aimg, (int)(d->ax >> 4), (int)(d->ay >> 4));
}

static void anim_stop(WINDOW *w, SOL *d)
{
    int i;
    if (!d->anim) return;
    d->anim = 0;
    for (i = 0; i < 4; i++) d->g.p[P_FOUND + i].n = 13;
    if (d->aimg) { img_free(d->aimg); d->aimg = NULL; }
    d->ask = 1;
    wm_invalidate(w);
}

static int anim_launch(WINDOW *w, SOL *d)
{
    int tries, x, y;
    PILE *pl;
    GSTATE gs;
    for (tries = 0; tries < 4; tries++) {
        pl = &d->g.p[P_FOUND + d->afound];
        if (pl->n) break;
        d->afound = (d->afound + 1) & 3;
    }
    if (!pl->n) return 0;
    card_pos(w, d, P_FOUND + d->afound, 0, &x, &y);
    pl->n--;
    g_save(&gs);
    g_target(d->aimg);
    g_fill(0, 0, CW, CH, C_NONE);
    sol_face(0, 0, pl->c[pl->n] & 0x7F);
    g_restore(&gs);
    d->ax = (long)x << 4; d->ay = (long)y << 4;
    d->avx = (long)(rand() % 80 + 30);
    if (rand() & 1) d->avx = -d->avx;
    d->avy = -(long)(rand() % 120);
    d->ancx = x; d->ancy = y; d->anfound = 1;
    d->aflying = 1;
    return 1;
}

static void anim_step(WINDOW *w, SOL *d)
{
    RECT r;
    int floor = play_h(w, d), cw = wm_cw(w), x, y;
    if (!d->aflying) {
        if (!anim_launch(w, d)) { anim_stop(w, d); return; }
    } else {
        d->ax += d->avx;
        d->ay += d->avy;
        d->avy += 6;
        if ((d->ay >> 4) + CH > floor) {
            d->ay = (long)(floor - CH) << 4;
            d->avy = -(d->avy * 3) / 4;
        }
    }
    x = (int)(d->ax >> 4); y = (int)(d->ay >> 4);
    if (x + CW <= 0 || x >= cw) {
        d->aflying = 0;
        d->afound = (d->afound + 1) & 3;
        return;
    }
    r_set(&r, x, y, CW, CH);
    if (d->anfound) {
        RECT f;
        r_set(&f, d->ancx, d->ancy, CW, CH);
        r_union(&r, &r, &f);
    }
    if (r.b > floor) r.b = floor;
    wm_direct(w, &r, anim_draw, d);
    d->anfound = 0;
}

static void start_anim(WINDOW *w, SOL *d)
{
    d->aimg = img_new(CW, CH, 0, C_NONE);
    if (!d->aimg) { d->ask = 1; w->style |= WS_IDLE; return; }
    d->anim = 1;
    d->afound = 0;
    d->aflying = 0;
    d->astart = tick_ms();
    d->asteps = 0;
    w->style |= WS_IDLE;
}

static void anim_idle(WINDOW *w, SOL *d)
{
    long now = tick_ms(), want;
    int n = 0;
    if (now < d->astart) d->astart = now;
    want = (now - d->astart) / 14;
    if (d->asteps > want) return;
    while (d->anim && d->asteps <= want && n < 6) {
        if (!wm_unobscured(w)) { d->astart = now - d->asteps * 14; return; }
        anim_step(w, d);
        d->asteps++;
        n++;
    }
    if (d->asteps < want - 20) d->asteps = want - 20;
}

/* ------------------------------------------------------------ dialogs */
typedef struct { SOL *d; int sel; } DECKDLG;

static void deck_cell(int i, int *x, int *y)
{
    *x = 14 + (i % 6) * (CW + 12);
    *y = 12 + (i / 6) * (CH + 14);
}

static long deck_proc(WINDOW *w, int msg, int a, long b)
{
    DECKDLG *k = (DECKDLG *)w->data;
    int i, x, y;
    switch (msg) {
    case WM_PAINT:
        for (i = 0; i < NBACKS; i++) {
            deck_cell(i, &x, &y);
            if (i == k->sel) {
                g_rect(x - 4, y - 4, CW + 8, CH + 8, SYSC(SC_HIGHLIGHT));
                g_rect(x - 3, y - 3, CW + 6, CH + 6, SYSC(SC_HIGHLIGHT));
            }
            if (g_visible(x, y, CW, CH)) sol_back(x, y, i);
        }
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        for (i = 0; i < NBACKS; i++) {
            deck_cell(i, &x, &y);
            if (a >= x && a < x + CW && b >= y && b < y + CH) {
                deck_cell(k->sel, &x, &y);
                wm_invalrect(w, x - 4, y - 4, CW + 8, CH + 8);
                k->sel = i;
                deck_cell(i, &x, &y);
                wm_invalrect(w, x - 4, y - 4, CW + 8, CH + 8);
                if (msg == WM_LBUTTONDBLCLK) dlg_end(w, IDOK);
                return 1;
            }
        }
        return 1;
    case WM_KEY:
        i = k->sel;
        if (a == K_LEFT && i > 0) i--;
        else if (a == K_RIGHT && i < NBACKS - 1) i++;
        else if (a == K_UP && i >= 6) i -= 6;
        else if (a == K_DOWN && i + 6 < NBACKS) i += 6;
        else return 0;
        k->sel = i;
        wm_invalidate(w);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void deck_dialog(WINDOW *w, SOL *d)
{
    DECKDLG k;
    WINDOW *dl;
    int cw = 14 * 2 + 6 * CW + 5 * 12, ch = 12 + 2 * (CH + 14) + 36;
    k.d = d; k.sel = d->back;
    dl = dlg_create(w, "Select Card Back", cw, ch, deck_proc, &k);
    if (!dl) return;
    ctl_add(dl, CT_BUTTON, IDOK, cw - 2 * 76 - 24, ch - 36, 76, 26, "OK", CF_DEFAULT);
    ctl_add(dl, CT_BUTTON, IDCANCEL, cw - 76 - 14, ch - 36, 76, 26, "Cancel", 0);
    if (dlg_run(dl) == IDOK && wm_isvalid(w) && k.sel != d->back) {
        d->back = k.sel;
        ini_setint(cfg, sec, "Back", d->back);
        wm_invalidate(w);
    }
}

#define OP_ONE 10
#define OP_THREE 11
#define OP_STD 12
#define OP_VEGAS 13
#define OP_NONE 14
#define OP_TIMED 15
#define OP_STATUS 16
#define OP_OUTLINE 17
#define OP_KEEP 18
#define OP_SENT1 19
#define OP_SENT2 20

typedef struct { int draw3, scoring, timed, status, outline, keep; } OPTS;

static long opt_proc(WINDOW *w, int msg, int a, long b)
{
    OPTS *o = (OPTS *)w->data;
    if (msg == WM_COMMAND && (a == OP_STD || a == OP_VEGAS || a == OP_NONE)) {
        ctl_enable(w, OP_KEEP, ctl_getvalue(w, OP_VEGAS));
        return 1;
    }
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        o->draw3 = ctl_getvalue(w, OP_THREE);
        o->scoring = ctl_getvalue(w, OP_VEGAS) ? SC_VEGAS : ctl_getvalue(w, OP_NONE) ? SC_NONE : SC_STD;
        o->timed = ctl_getvalue(w, OP_TIMED);
        o->status = ctl_getvalue(w, OP_STATUS);
        o->outline = ctl_getvalue(w, OP_OUTLINE);
        o->keep = ctl_getvalue(w, OP_KEEP);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void save_cfg(SOL *d)
{
    ini_setint(cfg, sec, "DrawThree", d->draw3);
    ini_setint(cfg, sec, "Scoring", d->scoring);
    ini_setint(cfg, sec, "Timed", d->timed);
    ini_setint(cfg, sec, "StatusBar", d->status);
    ini_setint(cfg, sec, "Outline", d->outline);
    ini_setint(cfg, sec, "KeepScore", d->keep);
    ini_setint(cfg, sec, "Back", d->back);
    if (d->keep && d->scoring == SC_VEGAS) ini_setint(cfg, sec, "Bank", (int)d->bank);
}

static void options_dialog(WINDOW *w, SOL *d)
{
    WINDOW *o;
    OPTS op;
    int redeal;
    o = dlg_create(w, "Options", 300, 222, opt_proc, &op);
    if (!o) return;
    ctl_add(o, CT_GROUP, 0, 10, 8, 130, 76, "Draw", 0);
    ctl_add(o, CT_GROUP, 0, 152, 8, 136, 100, "Scoring", 0);
    /* hidden group-start sentinels: CTRL.C radio_group() mis-groups a radio that itself has CF_GROUPSTART */
    ctl_add(o, CT_RADIO, OP_SENT1, 0, 0, 1, 1, "", CF_GROUPSTART | CF_HIDDEN | CF_DISABLED);
    ctl_add(o, CT_RADIO, OP_ONE, 20, 30, 110, 20, "Draw &One", 0);
    ctl_add(o, CT_RADIO, OP_THREE, 20, 54, 110, 20, "Draw &Three", 0);
    ctl_add(o, CT_RADIO, OP_SENT2, 0, 0, 1, 1, "", CF_GROUPSTART | CF_HIDDEN | CF_DISABLED);
    ctl_add(o, CT_RADIO, OP_STD, 162, 30, 116, 20, "&Standard", 0);
    ctl_add(o, CT_RADIO, OP_VEGAS, 162, 54, 116, 20, "&Vegas", 0);
    ctl_add(o, CT_RADIO, OP_NONE, 162, 78, 116, 20, "&None", 0);
    ctl_add(o, CT_CHECK, OP_TIMED, 14, 96, 130, 20, "T&imed game", 0);
    ctl_add(o, CT_CHECK, OP_STATUS, 14, 120, 130, 20, "Status &bar", 0);
    ctl_add(o, CT_CHECK, OP_OUTLINE, 14, 144, 136, 20, "O&utline dragging", 0);
    ctl_add(o, CT_CHECK, OP_KEEP, 162, 114, 120, 20, "&Keep score", 0);
    ctl_add(o, CT_BUTTON, IDOK, 112, 184, 76, 26, "OK", CF_DEFAULT);
    ctl_add(o, CT_BUTTON, IDCANCEL, 204, 184, 76, 26, "Cancel", 0);
    ctl_setvalue(o, d->draw3 ? OP_THREE : OP_ONE, 1);
    ctl_setvalue(o, OP_STD + d->scoring, 1);
    ctl_setvalue(o, OP_TIMED, d->timed);
    ctl_setvalue(o, OP_STATUS, d->status);
    ctl_setvalue(o, OP_OUTLINE, d->outline);
    ctl_setvalue(o, OP_KEEP, d->keep);
    ctl_enable(o, OP_KEEP, d->scoring == SC_VEGAS);
    ctl_focus(o, ctl_find(o, d->draw3 ? OP_THREE : OP_ONE));
    if (dlg_run(o) == IDOK && wm_isvalid(w)) {
        redeal = op.draw3 != d->draw3 || op.scoring != d->scoring;
        if (op.scoring == SC_VEGAS && d->scoring != SC_VEGAS) d->bank = 0;
        d->draw3 = op.draw3;
        d->scoring = op.scoring;
        d->timed = op.timed;
        d->status = op.status;
        d->outline = op.outline;
        d->keep = op.keep;
        save_cfg(d);
        if (redeal) new_game(w, d);
        wm_invalidate(w);
    }
}

/* ------------------------------------------------------------ window */
static long proc(WINDOW *w, int msg, int a, long b)
{
    SOL *d = (SOL *)w->data;
    int idx, p;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("SOL");
        w->bg = BG_NONE;
        wm_settimer(w, 1000);
        return 0;
    case WM_PAINT:
        paint(w, d);
        return 1;
    case WM_SIZE:
        wm_invalidate(w);
        return 1;
    case WM_INITMENU:
        menu_gray(m_bar, ID_UNDO, !d->canundo || d->won);
        return 0;
    case WM_TIMER:
        if (d->timed && d->started && !d->won && !d->anim) {
            d->time++;
            if (d->scoring == SC_STD && d->time % 10 == 0) add_score(d, -2);
            inval_status(w, d);
        }
        return 1;
    case WM_IDLE:
        if (d->anim) anim_idle(w, d);
        else if (d->ask && !d->asking) {
            d->ask = 0;
            d->asking = 1;
            w->style &= ~WS_IDLE;
            if (msgbox(w, "Deal again?", "Solitaire", MB_YESNO | MB_ICONQUESTION) == IDYES && wm_isvalid(w))
                new_game(w, d);
            if (wm_isvalid(w)) d->asking = 0;
        } else if (!d->ask) w->style &= ~WS_IDLE;
        return 1;
    case WM_LBUTTONDOWN:
        if (d->anim) { anim_stop(w, d); return 1; }
        mouse_down(w, d, a, (int)b);
        return 1;
    case WM_LBUTTONDBLCLK:
        if (d->anim) { anim_stop(w, d); return 1; }
        if (d->won) return 1;
        p = hit(w, d, a, (int)b, &idx);
        if (p == P_STOCK || p < 0) return 0;
        if (idx >= 0 && idx == d->g.p[p].n - 1 && (p == P_WASTE || p >= P_TAB) && (d->g.p[p].c[idx] & FUP)) {
            d->pending = 0;
            if (auto_found(w, d, p)) return 1;
        }
        return 0;
    case WM_MOUSEMOVE:
        mouse_move(w, d, a, (int)b);
        return 1;
    case WM_LBUTTONUP:
        if (d->dragging) end_drag(w, d, 1);
        d->pending = 0;
        return 1;
    case WM_RBUTTONDOWN:
        if (d->anim) anim_stop(w, d);
        return 1;
    case WM_KEY:
        if (d->anim) { anim_stop(w, d); return 1; }
        if (a == K_ESC && d->dragging) { end_drag(w, d, 0); return 1; }
        return 0;
    case WM_COMMAND:
        if (d->dragging) end_drag(w, d, 0);
        switch (a) {
        case ID_DEAL:
            anim_stop(w, d);
            d->ask = 0;
            new_game(w, d);
            return 1;
        case ID_UNDO:
            if (d->canundo && !d->won) {
                d->g = d->undo;
                d->canundo = 0;
                if (d->scoring == SC_VEGAS) d->bank = d->g.score;
                wm_invalidate(w);
            }
            return 1;
        case ID_DECK: deck_dialog(w, d); return 1;
        case ID_OPTIONS: options_dialog(w, d); return 1;
        case ID_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case ID_ABOUT:
            aboutbox(w, "Solitaire", "Klondike patience.\nDrag cards with the mouse; double-click sends a card home.", w->icon);
            return 1;
        }
        return 1;
    case WM_DESTROY:
        if (d) {
            save_cfg(d);
            if (d->backimg) img_free(d->backimg);
            if (d->aimg) img_free(d->aimg);
            free(d);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *sol_main(const char *args)
{
    SOL *d;
    WINDOW *w;
    (void)args;
    d = (SOL *)calloc(1, sizeof(SOL));
    if (!d) { msgbox(active, "Not enough memory to run Solitaire.", "Solitaire", MB_OK | MB_ICONSTOP); return NULL; }
    if (args && strstr(args, "SEED=")) srand((unsigned)atoi(strstr(args, "SEED=") + 5));
    else srand((unsigned)tick_ms());
    d->draw3 = ini_getint(cfg, sec, "DrawThree", 1) != 0;
    d->scoring = ini_getint(cfg, sec, "Scoring", SC_STD);
    if (d->scoring < 0 || d->scoring > 2) d->scoring = SC_STD;
    d->timed = ini_getint(cfg, sec, "Timed", 1) != 0;
    d->status = ini_getint(cfg, sec, "StatusBar", 1) != 0;
    d->outline = ini_getint(cfg, sec, "Outline", 0) != 0;
    d->keep = ini_getint(cfg, sec, "KeepScore", 0) != 0;
    d->back = ini_getint(cfg, sec, "Back", 0);
    if (d->back < 0 || d->back >= NBACKS) d->back = 0;
    d->bank = d->keep ? ini_getint(cfg, sec, "Bank", 0) : 0;
    d->backimg_kind = -1;
    new_game(NULL, d);
    if (args && strstr(args, "TESTWIN")) {          /* test hook: one card left to play */
        int s, r;
        memset(&d->g, 0, sizeof(GAME));
        for (s = 0; s < 4; s++)
            for (r = 0; r < 13; r++) d->g.p[P_FOUND + s].c[d->g.p[P_FOUND + s].n++] = (BYTE)((s * 13 + r) | FUP);
        d->g.p[P_FOUND + 3].n--;
        d->g.p[P_TAB].c[0] = (BYTE)(51 | FUP);
        d->g.p[P_TAB].n = 1;
    }
    w = wm_create("Solitaire", 12, 10, 7 * CW + 8 * 11 + 2 * M_FRAME, 400 + 2 * M_FRAME + M_CAPTION + M_MENU,
                  WS_OVERLAPPED, proc, d, NULL);
    if (!w) { free(d); return NULL; }
    w->minw = 7 * CW + 16 + 2 * M_FRAME;
    w->minh = TABY + CH + 40 + 2 * M_FRAME + M_CAPTION + M_MENU;
    return w;
}

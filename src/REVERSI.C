/* REVERSI.C - Reversi, after the Windows 3.0 game */
#include "wrld.h"

#define EMPTY 0
#define BLACK 1
#define WHITE 2
#define HUMAN BLACK
#define COMP WHITE
#define OPP(s) (3 - (s))
#define SBH 20
#define INF 30000

#define ID_HINT 101
#define ID_PASS 102
#define ID_NEW 103
#define ID_EXIT 104
#define ID_SKILL 110             /* 110..113 */
#define ID_ABOUT 120

typedef struct {
    BYTE b[100];                    /* 10x10 with border, squares 11..88 */
    int turn;
    int skill;
    int over;
    /* flip animation */
    int anim, aside, nflip, fi;
    BYTE flips[24];
    int think, inmsg, hint, lastsq, autoplay;
    char msg[48];
} REV;

typedef struct {
    BYTE *b;
    long start, limit;
    int abort, eval_mode;
    unsigned nodes;
} SRCH;

static MENUITEM m_game[] = {
    {"&Hint", ID_HINT, 0, NULL},
    {"&Pass", ID_PASS, 0, NULL},
    {"&New", ID_NEW, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", ID_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_skill[] = {
    {"&Beginner", ID_SKILL, 0, NULL},
    {"&Novice", ID_SKILL + 1, 0, NULL},
    {"&Expert", ID_SKILL + 2, 0, NULL},
    {"&Master", ID_SKILL + 3, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About Reversi...", ID_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&Game", 0, 0, m_game},
    {"&Skill", 0, 0, m_skill},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static const signed char weight[64] = {
    100, -20, 10,  5,  5, 10, -20, 100,
    -20, -50, -2, -2, -2, -2, -50, -20,
     10,  -2,  1,  1,  1,  1,  -2,  10,
      5,  -2,  1,  0,  0,  1,  -2,   5,
      5,  -2,  1,  0,  0,  1,  -2,   5,
     10,  -2,  1,  1,  1,  1,  -2,  10,
    -20, -50, -2, -2, -2, -2, -50, -20,
    100, -20, 10,  5,  5, 10, -20, 100
};
static const int dirs[8] = {-11, -10, -9, -1, 1, 9, 10, 11};
static BYTE order[64];
static int order_ok, rev_debug;
static const int skill_depth[4] = {1, 2, 4, 6};

#define SQ(r, c) (((r) + 1) * 10 + (c) + 1)
#define WT(sq) (weight[((sq) / 10 - 1) * 8 + (sq) % 10 - 1])

static void init_order(void)
{
    int i, j, n = 0, t;
    if (order_ok) return;
    for (i = 0; i < 8; i++) for (j = 0; j < 8; j++) order[n++] = (BYTE)SQ(i, j);
    for (i = 1; i < 64; i++) {
        t = order[i];
        for (j = i - 1; j >= 0 && WT(order[j]) < WT(t); j--) order[j + 1] = order[j];
        order[j + 1] = (BYTE)t;
    }
    order_ok = 1;
}

/* ------------------------------------------------------------ rules */
static int flips_for(BYTE *b, int sq, int side, BYTE *out)
{
    int d, p, n = 0, k, opp = OPP(side);
    if (b[sq] != EMPTY) return 0;
    for (d = 0; d < 8; d++) {
        p = sq + dirs[d];
        k = 0;
        while (b[p] == opp) { p += dirs[d]; k++; }
        if (k && b[p] == side) {
            p = sq + dirs[d];
            while (b[p] == opp) { if (out) out[n] = (BYTE)p; n++; p += dirs[d]; }
        }
    }
    return n;
}

static int is_legal(BYTE *b, int sq, int side)
{
    int d, p, opp = OPP(side);
    if (b[sq] != EMPTY) return 0;
    for (d = 0; d < 8; d++) {
        p = sq + dirs[d];
        if (b[p] != opp) continue;
        while (b[p] == opp) p += dirs[d];
        if (b[p] == side) return 1;
    }
    return 0;
}

static int has_moves(BYTE *b, int side)
{
    int i;
    for (i = 0; i < 64; i++) if (is_legal(b, order[i], side)) return 1;
    return 0;
}

static int count(BYTE *b, int side)
{
    int r, c, n = 0;
    for (r = 0; r < 8; r++) for (c = 0; c < 8; c++) if (b[SQ(r, c)] == side) n++;
    return n;
}

/* ------------------------------------------------------------ search */
static int corner_adj(BYTE *b, int sq)
{
    /* X and C squares are only bad while their corner is empty */
    int r = sq / 10 - 1, c = sq % 10 - 1, cr, cc;
    cr = r < 4 ? 0 : 7;
    cc = c < 4 ? 0 : 7;
    if ((r == cr || abs(r - cr) == 1) && (c == cc || abs(c - cc) == 1) && !(r == cr && c == cc))
        return b[SQ(cr, cc)] != EMPTY;
    return 0;
}

static int evaluate(SRCH *s, int side)
{
    BYTE *b = s->b;
    int r, c, sq, v = 0, w, mine = 0, theirs = 0, opp = OPP(side);
    for (r = 0; r < 8; r++)
        for (c = 0; c < 8; c++) {
            sq = SQ(r, c);
            if (b[sq] == EMPTY) continue;
            if (s->eval_mode == 0) w = 1;
            else {
                w = WT(sq);
                if (w < 0 && corner_adj(b, sq)) w = 4;
            }
            if (b[sq] == side) { v += w; mine++; } else { v -= w; theirs++; }
        }
    if (s->eval_mode >= 2 && mine + theirs < 54) {
        int m1 = 0, m2 = 0, i;
        for (i = 0; i < 64; i++) {
            sq = order[i];
            if (b[sq] != EMPTY) continue;
            if (is_legal(b, sq, side)) m1++;
            if (is_legal(b, sq, opp)) m2++;
        }
        v += (m1 - m2) * 4;
    } else if (s->eval_mode >= 1 && mine + theirs >= 54) v += (mine - theirs) * 2;
    return v;
}

static int final_score(BYTE *b, int side)
{
    int d = count(b, side) - count(b, OPP(side));
    return d * 400;
}

static int search(SRCH *s, int side, int depth, int alpha, int beta, int passed)
{
    BYTE fl[24];
    BYTE *b = s->b;
    int i, j, n, sq, v, best = -INF, any = 0;
    if ((++s->nodes & 31) == 0 && tick_ms() - s->start > s->limit) s->abort = 1;
    if (s->abort) return 0;
    if (depth <= 0) return evaluate(s, side);
    for (i = 0; i < 64; i++) {
        sq = order[i];
        if (b[sq] != EMPTY) continue;
        n = flips_for(b, sq, side, fl);
        if (!n) continue;
        any = 1;
        b[sq] = (BYTE)side;
        for (j = 0; j < n; j++) b[fl[j]] = (BYTE)side;
        v = -search(s, OPP(side), depth - 1, -beta, -alpha, 0);
        b[sq] = EMPTY;
        for (j = 0; j < n; j++) b[fl[j]] = (BYTE)OPP(side);
        if (s->abort) return 0;
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    if (!any) {
        if (passed) return final_score(b, side);
        return -search(s, OPP(side), depth - 1, -beta, -alpha, 1);
    }
    return best;
}

/* best move for side, or 0 if none */
static int think(BYTE *board, int side, int skill)
{
    SRCH s;
    BYTE b[100], fl[24];
    int depth, maxd = skill_depth[skill], i, j, n, sq, v, alpha, best = 0, cbest, prev = 0;
    memcpy(b, board, 100);
    s.b = b;
    s.start = tick_ms();
    s.limit = 1500;
    s.abort = 0;
    s.nodes = 0;
    s.eval_mode = skill == 0 ? 0 : skill == 1 ? 1 : 2;
    for (i = 0; i < 64; i++) if (is_legal(b, order[i], side)) { best = order[i]; break; }
    if (!best) return 0;
    for (depth = 1; depth <= maxd; depth++) {
        alpha = -INF - 1;
        cbest = 0;
        for (i = -1; i < 64; i++) {
            sq = i < 0 ? prev : order[i];
            if (!sq || (i >= 0 && sq == prev)) continue;
            n = flips_for(b, sq, side, fl);
            if (!n) continue;
            b[sq] = (BYTE)side;
            for (j = 0; j < n; j++) b[fl[j]] = (BYTE)side;
            v = -search(&s, OPP(side), depth - 1, -INF, -alpha, 0);
            b[sq] = EMPTY;
            for (j = 0; j < n; j++) b[fl[j]] = (BYTE)OPP(side);
            if (s.abort) break;
            if (skill == 0) v = v * 4 + (rand() % 3);
            if (v > alpha) { alpha = v; cbest = sq; }
        }
        if (s.abort) break;
        if (cbest) best = prev = cbest;
    }
    if (rev_debug) wlog("think skill %d depth %d nodes %u", skill, depth - 1, s.nodes);
    return best;
}

/* ------------------------------------------------------------ layout */
static void layout(WINDOW *w, int *ox, int *oy, int *cs)
{
    int cw = wm_cw(w), ch = wm_ch(w) - SBH, m = cw < ch ? cw : ch, s;
    s = (m - 16) / 8;
    if (s < 8) s = 8;
    *cs = s;
    *ox = (cw - 8 * s) / 2;
    *oy = (ch - 8 * s) / 2;
    if (*oy < 0) *oy = 0;
}

static int sq_at(WINDOW *w, int x, int y)
{
    int ox, oy, s, r, c;
    layout(w, &ox, &oy, &s);
    if (x < ox || y < oy) return 0;
    c = (x - ox) / s; r = (y - oy) / s;
    if (c > 7 || r > 7) return 0;
    return SQ(r, c);
}

static void inval_sq(WINDOW *w, int sq)
{
    int ox, oy, s;
    layout(w, &ox, &oy, &s);
    wm_invalrect(w, ox + (sq % 10 - 1) * s, oy + (sq / 10 - 1) * s, s + 1, s + 1);
}

static void inval_status(WINDOW *w)
{
    wm_invalrect(w, 0, wm_ch(w) - SBH, wm_cw(w), SBH);
}

static void set_msg(WINDOW *w, REV *d, const char *m)
{
    str_ncpy(d->msg, m, sizeof(d->msg));
    inval_status(w);
}

/* ------------------------------------------------------------ painting */
static void disc(int x, int y, int s, int side)
{
    int m = s / 8 + 1, dd = s - 2 * m;
    if (dd < 4) dd = 4;
    x += m; y += m;
    g_ellipse(x + 1, y + 2, dd, dd, C_BLACK, 1);
    if (side == BLACK) {
        g_ellipse(x, y, dd, dd, C_GRAY, 1);
        g_ellipse(x + 1, y + 1, dd - 2, dd - 2, C_BLACK, 1);
        if (dd >= 12) g_ellipse(x + dd / 4, y + dd / 5, dd / 3, dd / 4, C_GRAY, 1);
    } else {
        g_ellipse(x, y, dd, dd, C_SILVER, 1);
        g_ellipse(x, y, dd - 2, dd - 2, C_WHITE, 1);
        g_ellipse(x, y, dd, dd, C_GRAY, 0);
    }
}

static void paint(WINDOW *w, REV *d)
{
    int ox, oy, s, r, c, x, y, sq, cw = wm_cw(w), ch = wm_ch(w), bw;
    char buf[64];
    layout(w, &ox, &oy, &s);
    bw = 8 * s;
    g_fill(0, 0, cw, ch - SBH, SYSC(SC_WINDOW));
    g_fill(ox + 4, oy + bw + 1, bw, 3, C_GRAY);
    g_fill(ox + bw + 1, oy + 4, 3, bw, C_GRAY);
    for (r = 0; r < 8; r++)
        for (c = 0; c < 8; c++) {
            x = ox + c * s; y = oy + r * s;
            if (!g_visible(x, y, s + 1, s + 1)) continue;
            sq = SQ(r, c);
            g_fill(x + 1, y + 1, s - 1, s - 1, C_GREEN);
            g_hline(x, y, s + 1, C_BLACK);
            g_vline(x, y, s + 1, C_BLACK);
            g_hline(x, y + s, s + 1, C_BLACK);
            g_vline(x + s, y, s + 1, C_BLACK);
            if (sq == d->hint && d->b[sq] == EMPTY) {
                g_rect(x + 2, y + 2, s - 3, s - 3, C_YELLOW);
                g_rect(x + 3, y + 3, s - 5, s - 5, C_YELLOW);
            }
            if (d->b[sq] != EMPTY) disc(x, y, s, d->b[sq]);
        }
    if (g_visible(0, ch - SBH, cw, SBH)) {
        g_fill(0, ch - SBH, cw, SBH, SYSC(SC_BTNFACE));
        g_hline(0, ch - SBH, cw, SYSC(SC_BTNSHADOW));
        g_hline(0, ch - SBH + 1, cw, SYSC(SC_BTNHIGHLIGHT));
        g_text(6, ch - SBH + 3, d->msg, FNT_SYSTEM, SYSC(SC_BTNTEXT));
        sprintf(buf, "Black: %d   White: %d", count(d->b, BLACK), count(d->b, WHITE));
        g_text(cw - t_width(FNT_SYSTEM, buf) - 8, ch - SBH + 3, buf, FNT_SYSTEM, SYSC(SC_BTNTEXT));
    }
}

/* ------------------------------------------------------------ game flow */
static void new_game(WINDOW *w, REV *d)
{
    int i;
    memset(d->b, 3, 100);
    for (i = 0; i < 64; i++) d->b[SQ(i / 8, i % 8)] = EMPTY;
    d->b[SQ(3, 3)] = WHITE; d->b[SQ(4, 4)] = WHITE;
    d->b[SQ(3, 4)] = BLACK; d->b[SQ(4, 3)] = BLACK;
    d->turn = HUMAN;
    d->over = 0;
    d->anim = 0; d->think = 0; d->hint = 0; d->lastsq = 0;
    str_ncpy(d->msg, "Your move (Black).", sizeof(d->msg));
    if (w) wm_invalidate(w);
}

static void start_move(WINDOW *w, REV *d, int sq, int side)
{
    d->nflip = flips_for(d->b, sq, side, d->flips);
    if (!d->nflip) return;
    d->b[sq] = (BYTE)side;
    d->lastsq = sq;
    d->aside = side;
    d->fi = 0;
    d->anim = 1;
    if (d->hint) { inval_sq(w, d->hint); d->hint = 0; }
    inval_sq(w, sq);
    inval_status(w);
}

static void game_over(WINDOW *w, REV *d)
{
    char buf[96];
    int b = count(d->b, BLACK), wh = count(d->b, WHITE);
    d->over = 1;
    if (b > wh) sprintf(buf, "Game over. You won %d to %d.", b, wh);
    else if (b < wh) sprintf(buf, "Game over. The computer won %d to %d.", wh, b);
    else sprintf(buf, "Game over. It is a tie, %d to %d.", b, wh);
    set_msg(w, d, b > wh ? "You won!" : b < wh ? "The computer won." : "Tie game.");
    d->inmsg = 1;
    msgbox(w, buf, "Reversi", MB_OK | MB_ICONINFO);
    if (wm_isvalid(w)) d->inmsg = 0;
}

/* called after a move (and its animation) finished; 'side' just moved */
static void after_move(WINDOW *w, REV *d, int side)
{
    int other = OPP(side);
    inval_status(w);
    if (has_moves(d->b, other)) {
        d->turn = other;
        if (other == COMP) { d->think = 1; set_msg(w, d, "Thinking..."); }
        else set_msg(w, d, "Your move (Black).");
        return;
    }
    if (!has_moves(d->b, side)) { d->turn = 0; game_over(w, d); return; }
    if (d->autoplay) { d->turn = side; if (side == COMP) d->think = 1; return; }
    if (other == HUMAN) {
        d->turn = HUMAN;
        set_msg(w, d, "You must pass.");
        d->inmsg = 1;
        msgbox(w, "You have no legal moves.\nYou must pass.", "Reversi", MB_OK | MB_ICONINFO);
        if (wm_isvalid(w)) d->inmsg = 0;
    } else {
        d->turn = HUMAN;
        set_msg(w, d, "The computer passes. Your move.");
        d->inmsg = 1;
        msgbox(w, "The computer has no legal moves and must pass.", "Reversi", MB_OK | MB_ICONINFO);
        if (wm_isvalid(w)) d->inmsg = 0;
    }
}

static void comp_move(WINDOW *w, REV *d)
{
    int sq;
    wm_busy(1);
    sq = think(d->b, COMP, d->skill);
    wm_busy(0);
    if (!wm_isvalid(w)) return;
    if (!sq) { after_move(w, d, COMP); return; }
    start_move(w, d, sq, COMP);
}

static int idle(REV *d);

static void fix_cursor(WINDOW *w, REV *d)
{
    RECT cl;
    int sq;
    wm_client(w, &cl);
    sq = r_in(&cl, ms_x, ms_y) ? sq_at(w, ms_x - cl.l, ms_y - cl.t) : 0;
    w->cursor = (sq && idle(d) && is_legal(d->b, sq, HUMAN)) ? CUR_CROSS : CUR_ARROW;
}

static void tick(WINDOW *w, REV *d)
{
    if (d->inmsg) return;
    if (d->autoplay && !d->anim && !d->think && !d->over && d->turn == HUMAN) {
        int sq;
        long t0 = tick_ms();
        sq = think(d->b, HUMAN, d->skill);
        wlog("auto black %d in %ld ms", sq, tick_ms() - t0);
        if (sq) start_move(w, d, sq, HUMAN); else after_move(w, d, HUMAN);
        return;
    }
    if (d->anim) {
        if (d->fi < d->nflip) {
            d->b[d->flips[d->fi]] = (BYTE)d->aside;
            inval_sq(w, d->flips[d->fi]);
            d->fi++;
            inval_status(w);
            return;
        }
        d->anim = 0;
        after_move(w, d, d->aside);
        if (wm_isvalid(w)) fix_cursor(w, d);
        return;
    }
    if (d->think && d->turn == COMP && !d->over) {
        long t0 = tick_ms();
        d->think = 0;
        comp_move(w, d);
        if (d->autoplay) wlog("auto white in %ld ms", tick_ms() - t0);
    }
}

static int idle(REV *d) { return !d->anim && !d->think && !d->inmsg && !d->over && d->turn == HUMAN; }

static void click(WINDOW *w, REV *d, int x, int y)
{
    int sq;
    if (d->over) { wm_beep(); return; }
    if (!idle(d)) return;
    sq = sq_at(w, x, y);
    if (!sq) return;
    if (!has_moves(d->b, HUMAN)) {
        msgbox(w, "You have no legal moves.\nYou must pass.", "Reversi", MB_OK | MB_ICONINFO);
        return;
    }
    if (!is_legal(d->b, sq, HUMAN)) { wm_beep(); return; }
    w->cursor = CUR_ARROW;
    start_move(w, d, sq, HUMAN);
}

static void hint(WINDOW *w, REV *d)
{
    int sq, ox, oy, s;
    RECT cl;
    if (!idle(d)) return;
    if (!has_moves(d->b, HUMAN)) { msgbox(w, "You have no legal moves.\nYou must pass.", "Reversi", MB_OK | MB_ICONINFO); return; }
    wm_busy(1);
    sq = think(d->b, HUMAN, d->skill < 2 ? 2 : d->skill);
    wm_busy(0);
    if (!wm_isvalid(w) || !sq) return;
    if (d->hint) inval_sq(w, d->hint);
    d->hint = sq;
    inval_sq(w, sq);
    layout(w, &ox, &oy, &s);
    wm_client(w, &cl);
    in_warp(cl.l + ox + (sq % 10 - 1) * s + s / 2, cl.t + oy + (sq / 10 - 1) * s + s / 2);
    w->cursor = CUR_CROSS;
}

/* ------------------------------------------------------------ window */
static long proc(WINDOW *w, int msg, int a, long b)
{
    REV *d = (REV *)w->data;
    int i, sq;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("REVERSI");
        w->bg = BG_NONE;
        wm_settimer(w, 55);
        return 0;
    case WM_PAINT:
        paint(w, d);
        return 1;
    case WM_SIZE:
        wm_invalidate(w);
        return 1;
    case WM_INITMENU:
        for (i = 0; i < 4; i++) menu_check(m_bar, ID_SKILL + i, i == d->skill);
        menu_gray(m_bar, ID_HINT, !idle(d));
        menu_gray(m_bar, ID_PASS, !idle(d));
        return 0;
    case WM_TIMER:
        tick(w, d);
        return 1;
    case WM_MOUSEMOVE:
        sq = sq_at(w, a, (int)b);
        w->cursor = (sq && idle(d) && is_legal(d->b, sq, HUMAN)) ? CUR_CROSS : CUR_ARROW;
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        click(w, d, a, (int)b);
        return 1;
    case WM_KEY:
        if (a == K_F1) { wm_send(w, WM_COMMAND, ID_ABOUT, 0); return 1; }
        return 0;
    case WM_COMMAND:
        switch (a) {
        case ID_HINT: hint(w, d); return 1;
        case ID_PASS:
            if (!idle(d)) return 1;
            if (has_moves(d->b, HUMAN)) {
                msgbox(w, "You may not pass while you have a legal move.\nMove where the cursor becomes a cross.", "Reversi", MB_OK | MB_ICONEXCLAM);
                return 1;
            }
            after_move(w, d, HUMAN);
            return 1;
        case ID_NEW: new_game(w, d); return 1;
        case ID_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case ID_ABOUT:
            aboutbox(w, "Reversi", "Place a disc so that it brackets your opponent's discs; they flip to your colour.", w->icon);
            return 1;
        }
        if (a >= ID_SKILL && a < ID_SKILL + 4) {
            d->skill = a - ID_SKILL;
            ini_setint(cfg, "Reversi", "Skill", d->skill);
        }
        return 1;
    case WM_DESTROY:
        if (d) free(d);
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *reversi_main(const char *args)
{
    REV *d;
    WINDOW *w;
    d = (REV *)calloc(1, sizeof(REV));
    if (!d) { msgbox(active, "Not enough memory to run Reversi.", "Reversi", MB_OK | MB_ICONSTOP); return NULL; }
    init_order();
    srand((unsigned)tick_ms());
    d->skill = ini_getint(cfg, "Reversi", "Skill", 1);
    if (d->skill < 0 || d->skill > 3) d->skill = 1;
    new_game(NULL, d);
    if (args && strstr(args, "SKILL=")) d->skill = atoi(strstr(args, "SKILL=") + 6) & 3;
    if (args && strstr(args, "AUTO")) d->autoplay = rev_debug = 1;  /* test hook: computer plays both sides */
    w = wm_create("Reversi", 120, 40, 336 + 2 * M_FRAME, 336 + SBH + 2 * M_FRAME + M_CAPTION + M_MENU,
                  WS_OVERLAPPED, proc, d, NULL);
    if (!w) { free(d); return NULL; }
    w->minw = 200;
    w->minh = 220 + M_MENU;
    return w;
}

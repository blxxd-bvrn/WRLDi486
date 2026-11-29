/* WINMINE.C - Minesweeper, a recreation of the Windows 3.1 game */
#include "wrld.h"

#define MAXC 30
#define MAXR 24
#define CELL 16
#define GX 12
#define GY 55

#define F_MINE 0x10
#define F_OPEN 0x20
#define F_FLAG 0x40
#define F_QUES 0x80

#define ST_READY 0
#define ST_PLAY  1
#define ST_WON   2
#define ST_LOST  3

#define TR_NONE  0
#define TR_LEFT  1
#define TR_CHORD 2
#define TR_FACE  3

#define FACE_SMILE 0
#define FACE_OH    1
#define FACE_COOL  2
#define FACE_DEAD  3

#define CM_NEW    101
#define CM_BEG    102
#define CM_INT    103
#define CM_EXP    104
#define CM_CUSTOM 105
#define CM_MARKS  106
#define CM_COLOR  107
#define CM_BEST   108
#define CM_EXIT   109
#define CM_ABOUT  110

typedef struct {
    int cols, rows, mines, level;   /* level 0..2, 3 = custom */
    int marks, color;
    int state, flags, opened;
    int secs;
    long elapsed, last;
    int track, pcx, pcy, facein;
    int boomx, boomy;
    BYTE cell[MAXC * MAXR];
    int stk[MAXC * MAXR];
} MINE;

static MENUITEM m_game[] = {
    {"&New\tF2", CM_NEW, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Beginner", CM_BEG, 0, NULL},
    {"&Intermediate", CM_INT, 0, NULL},
    {"&Expert", CM_EXP, 0, NULL},
    {"&Custom...", CM_CUSTOM, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Marks (?)", CM_MARKS, 0, NULL},
    {"Co&lor", CM_COLOR, 0, NULL},
    {"-", 0, 0, NULL},
    {"Best &Times...", CM_BEST, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", CM_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About Minesweeper...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&Game", 0, 0, m_game},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static const char sec[] = "Minesweeper";
static int seeded;
static const char *lvname[3] = {"Beginner", "Intermediate", "Expert"};
static const int lvdef[3][3] = {{9, 9, 10}, {16, 16, 40}, {30, 16, 99}};

/* 9-pixel wide glyphs, 12 rows: digits 1..8 and the question mark */
static const unsigned glyph[9][12] = {
    {0x0C00, 0x1C00, 0x3C00, 0x7C00, 0x1C00, 0x1C00, 0x1C00, 0x1C00, 0x1C00, 0x1C00, 0x7F00, 0x7F00},
    {0x7F00, 0xE380, 0x0380, 0x0380, 0x0700, 0x0E00, 0x1C00, 0x3800, 0x7000, 0xE000, 0xFF80, 0xFF80},
    {0x7F00, 0xE380, 0x0380, 0x0380, 0x0700, 0x1E00, 0x0700, 0x0380, 0x0380, 0xE380, 0xFF80, 0x7F00},
    {0x0700, 0x0F00, 0x1F00, 0x3700, 0x6700, 0xC700, 0xFF80, 0xFF80, 0x0700, 0x0700, 0x0700, 0x0700},
    {0xFF80, 0xFF80, 0xE000, 0xE000, 0xFF00, 0xFF80, 0x0380, 0x0380, 0x0380, 0xE380, 0xFF80, 0x7F00},
    {0x3F00, 0x7000, 0xE000, 0xE000, 0xFF00, 0xFF80, 0xE380, 0xE380, 0xE380, 0xE380, 0xFF80, 0x7F00},
    {0xFF80, 0xFF80, 0x0380, 0x0700, 0x0700, 0x0E00, 0x0E00, 0x1C00, 0x1C00, 0x3800, 0x3800, 0x3800},
    {0x7F00, 0xE380, 0xE380, 0xE380, 0x7F00, 0x7F00, 0xE380, 0xE380, 0xE380, 0xE380, 0xFF80, 0x7F00},
    {0x3E00, 0x6300, 0xE380, 0x0380, 0x0700, 0x0E00, 0x1C00, 0x1C00, 0x0000, 0x1C00, 0x1C00, 0x0000}
};
static const unsigned minebits[13] = {
    0x0200, 0x0200, 0x2FA0, 0x1FC0, 0x33E0, 0x33E0, 0xFFF8, 0x3FE0, 0x3FE0, 0x1FC0, 0x2FA0, 0x0200, 0x0200
};
static const BYTE numcol[8] = {C_BLUE, C_GREEN, C_RED, C_NAVY, C_MAROON, C_TEAL, C_BLACK, C_GRAY};
/* 7-segment patterns: bit0 a(top) b c d e f g(middle) */
static const BYTE segs[11] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x40};

/* ------------------------------------------------------------ geometry */
static int cli_w(MINE *d) { return d->cols * CELL + 24; }
static int cli_h(MINE *d) { return d->rows * CELL + 67; }
static int face_x(MINE *d) { return (cli_w(d) - 24) / 2; }
static int time_x(MINE *d) { return cli_w(d) - 56; }

static int max_rows(WINDOW *w)
{
    int nc = (w->r.b - w->r.t) - wm_ch(w), r;
    r = (SCR_H - nc - 67) / CELL;
    if (r > MAXR) r = MAXR;
    if (r < 8) r = 8;
    return r;
}

/* ------------------------------------------------------------ drawing */
static void bev(int x, int y, int w, int h, int t, int raised)
{
    int i, hi = raised ? C_WHITE : C_GRAY, lo = raised ? C_GRAY : C_WHITE;
    for (i = 0; i < t; i++) {
        g_hline(x, y + i, w - i, hi);
        g_vline(x + i, y, h - i, hi);
        g_hline(x + i + 1, y + h - 1 - i, w - i - 1, lo);
        g_vline(x + w - 1 - i, y + i + 1, h - i - 1, lo);
    }
}

static int mcol(MINE *d, int c)
{
    if (d->color) return c;
    if (c == C_SILVER || c == C_WHITE || c == C_GRAY) return c;
    return C_BLACK;
}

static void draw_glyph(int x, int y, int g, int c)
{
    int i;
    for (i = 0; i < 12; i++) g_bits(x, y + i, glyph[g][i], 9, c);
}

static void draw_mine(int x, int y)
{
    int i;
    for (i = 0; i < 13; i++) g_bits(x + 2, y + 2 + i, minebits[i], 13, C_BLACK);
    g_fill(x + 6, y + 6, 2, 2, C_WHITE);
}

static void draw_flag(MINE *d, int x, int y)
{
    int fc = mcol(d, C_RED);
    g_hline(x + 5, y + 2, 3, fc);
    g_hline(x + 3, y + 3, 5, fc);
    g_fill(x + 2, y + 4, 6, 2, fc);
    g_hline(x + 3, y + 6, 5, fc);
    g_hline(x + 5, y + 7, 3, fc);
    g_vline(x + 8, y + 2, 9, C_BLACK);
    g_hline(x + 6, y + 10, 5, C_BLACK);
    g_fill(x + 4, y + 11, 9, 2, C_BLACK);
}

static int pressed_cell(MINE *d, int x, int y)
{
    BYTE c;
    if (d->track == TR_LEFT) { if (x != d->pcx || y != d->pcy) return 0; }
    else if (d->track == TR_CHORD) { if (x < d->pcx - 1 || x > d->pcx + 1 || y < d->pcy - 1 || y > d->pcy + 1) return 0; }
    else return 0;
    c = d->cell[y * MAXC + x];
    return !(c & (F_OPEN | F_FLAG));
}

static void draw_cell(MINE *d, int cx, int cy)
{
    int x = GX + cx * CELL, y = GY + cy * CELL;
    BYTE c = d->cell[cy * MAXC + cx];
    int flat = 0, n;
    if (!g_visible(x, y, CELL, CELL)) return;
    if (c & F_OPEN) flat = 1;
    else if (d->state == ST_LOST && ((c & F_MINE) && !(c & F_FLAG))) flat = 1;
    else if (d->state == ST_LOST && (c & F_FLAG) && !(c & F_MINE)) flat = 1;
    else if (pressed_cell(d, cx, cy)) flat = 1;
    if (!flat) {
        g_fill(x + 2, y + 2, CELL - 4, CELL - 4, C_SILVER);
        bev(x, y, CELL, CELL, 2, 1);
        if (c & F_FLAG) draw_flag(d, x, y);
        else if (c & F_QUES) draw_glyph(x + 4, y + 2, 8, C_BLACK);
        return;
    }
    g_hline(x, y, CELL, C_GRAY);
    g_vline(x, y + 1, CELL - 1, C_GRAY);
    g_fill(x + 1, y + 1, CELL - 1, CELL - 1,
           (d->state == ST_LOST && cx == d->boomx && cy == d->boomy) ? (d->color ? C_RED : C_GRAY) : C_SILVER);
    if (c & F_MINE) {
        if (d->state == ST_LOST || (c & F_OPEN)) draw_mine(x, y);
        return;
    }
    if (c & F_FLAG) {
        draw_mine(x, y);
        g_line(x + 2, y + 3, x + 13, y + 14, mcol(d, C_RED));
        g_line(x + 3, y + 3, x + 14, y + 14, mcol(d, C_RED));
        g_line(x + 13, y + 3, x + 2, y + 14, mcol(d, C_RED));
        g_line(x + 14, y + 3, x + 3, y + 14, mcol(d, C_RED));
        return;
    }
    if (!(c & F_OPEN)) {
        if (c & F_QUES) draw_glyph(x + 4, y + 2, 8, C_BLACK);
        return;
    }
    n = c & 15;
    if (n) draw_glyph(x + 4, y + 2, n - 1, mcol(d, numcol[n - 1]));
}

static void seg_draw(int x, int y, int s, int c)
{
    int i;
    switch (s) {
    case 0: for (i = 0; i < 3; i++) g_hline(x + 2 + i, y + 1 + i, 9 - 2 * i, c); break;
    case 1: for (i = 0; i < 3; i++) g_vline(x + 11 - i, y + 2 + i, 9 - 2 * i, c); break;
    case 2: for (i = 0; i < 3; i++) g_vline(x + 11 - i, y + 12 + i, 9 - 2 * i, c); break;
    case 3: for (i = 0; i < 3; i++) g_hline(x + 2 + i, y + 21 - i, 9 - 2 * i, c); break;
    case 4: for (i = 0; i < 3; i++) g_vline(x + 1 + i, y + 12 + i, 9 - 2 * i, c); break;
    case 5: for (i = 0; i < 3; i++) g_vline(x + 1 + i, y + 2 + i, 9 - 2 * i, c); break;
    case 6:
        g_hline(x + 3, y + 10, 7, c);
        g_hline(x + 2, y + 11, 9, c);
        g_hline(x + 3, y + 12, 7, c);
        break;
    }
}

static void draw_led(MINE *d, int x, int y, int v)
{
    int dig[3], i, s, on = d->color ? C_RED : C_WHITE;
    if (v > 999) v = 999;
    if (v < -99) v = -99;
    if (v < 0) { dig[0] = 10; v = -v; } else dig[0] = v / 100;
    dig[1] = (v / 10) % 10;
    dig[2] = v % 10;
    g_hline(x - 1, y - 1, 41, C_GRAY);
    g_vline(x - 1, y, 24, C_GRAY);
    g_hline(x, y + 23, 40, C_WHITE);
    g_vline(x + 39, y, 23, C_WHITE);
    g_fill(x, y, 39, 23, C_BLACK);
    for (i = 0; i < 3; i++)
        for (s = 0; s < 7; s++)
            if ((segs[dig[i]] >> s) & 1) seg_draw(x + i * 13, y, s, on);
}

static void dot(int x, int y) { g_pixel(x, y, C_BLACK); }

static void draw_face(MINE *d, int x, int y)
{
    int kind, pr = (d->track == TR_FACE && d->facein), cx, cy, o, i;
    if (d->state == ST_WON) kind = FACE_COOL;
    else if (d->state == ST_LOST) kind = FACE_DEAD;
    else if (d->track == TR_LEFT || d->track == TR_CHORD) kind = FACE_OH;
    else kind = FACE_SMILE;
    if (pr) kind = FACE_SMILE;
    g_rect(x - 1, y - 1, 26, 26, C_GRAY);
    g_fill(x, y, 24, 24, C_SILVER);
    if (pr) { g_hline(x, y, 24, C_GRAY); g_vline(x, y, 24, C_GRAY); o = 1; }
    else { bev(x, y, 24, 24, 2, 1); o = 0; }
    cx = x + 3 + o; cy = y + 3 + o;
    g_ellipse(cx, cy, 17, 17, mcol(d, C_YELLOW) == C_BLACK ? C_WHITE : C_YELLOW, 1);
    g_ellipse(cx, cy, 17, 17, C_BLACK, 0);
    switch (kind) {
    case FACE_COOL:
        g_hline(cx + 2, cy + 5, 13, C_BLACK);
        g_fill(cx + 3, cy + 6, 5, 2, C_BLACK);
        g_fill(cx + 9, cy + 6, 5, 2, C_BLACK);
        g_hline(cx + 4, cy + 8, 3, C_BLACK);
        g_hline(cx + 10, cy + 8, 3, C_BLACK);
        dot(cx + 1, cy + 4); dot(cx + 15, cy + 4);
        dot(cx + 4, cy + 11); dot(cx + 12, cy + 11);
        dot(cx + 5, cy + 12); dot(cx + 11, cy + 12);
        g_hline(cx + 6, cy + 13, 5, C_BLACK);
        break;
    case FACE_DEAD:
        for (i = 0; i < 2; i++) {
            int ex = cx + (i ? 11 : 5), ey = cy + 6;
            dot(ex - 1, ey - 1); dot(ex + 1, ey - 1); dot(ex, ey); dot(ex - 1, ey + 1); dot(ex + 1, ey + 1);
        }
        g_hline(cx + 6, cy + 11, 5, C_BLACK);
        dot(cx + 5, cy + 12); dot(cx + 11, cy + 12);
        dot(cx + 4, cy + 13); dot(cx + 12, cy + 13);
        break;
    case FACE_OH:
        g_fill(cx + 5, cy + 5, 2, 2, C_BLACK);
        g_fill(cx + 10, cy + 5, 2, 2, C_BLACK);
        g_hline(cx + 7, cy + 10, 3, C_BLACK);
        g_vline(cx + 6, cy + 11, 2, C_BLACK);
        g_vline(cx + 10, cy + 11, 2, C_BLACK);
        g_hline(cx + 7, cy + 13, 3, C_BLACK);
        break;
    default:
        g_fill(cx + 5, cy + 5, 2, 2, C_BLACK);
        g_fill(cx + 10, cy + 5, 2, 2, C_BLACK);
        dot(cx + 4, cy + 10); dot(cx + 12, cy + 10);
        dot(cx + 5, cy + 11); dot(cx + 11, cy + 11);
        g_hline(cx + 6, cy + 12, 5, C_BLACK);
        break;
    }
}

static void paint(WINDOW *w, MINE *d)
{
    int W = cli_w(d), H = cli_h(d), x, y;
    (void)w;
    /* background and borders: paint only the strips outside the field */
    g_fill(3, 3, W - 6, 6, C_SILVER);
    g_fill(3, 3, 6, H - 6, C_SILVER);
    g_fill(W - 9, 3, 6, H - 6, C_SILVER);
    g_fill(3, H - 9, W - 6, 6, C_SILVER);
    g_fill(9, 46, W - 18, 6, C_SILVER);
    bev(0, 0, W, H, 3, 1);
    bev(9, 9, W - 18, 37, 2, 0);
    bev(9, 52, W - 18, H - 61, 3, 0);
    if (g_visible(11, 11, W - 22, 33)) {
        g_fill(11, 11, W - 22, 4, C_SILVER);
        g_fill(11, 40, W - 22, 4, C_SILVER);
        g_fill(11, 15, 6, 25, C_SILVER);
        g_fill(57, 15, face_x(d) - 58, 25, C_SILVER);
        g_fill(face_x(d) + 25, 15, time_x(d) - face_x(d) - 26, 25, C_SILVER);
        g_fill(W - 16, 15, 5, 25, C_SILVER);
        draw_led(d, 17, 16, d->mines - d->flags);
        draw_led(d, time_x(d), 16, d->secs);
        draw_face(d, face_x(d), 16);
    }
    for (y = 0; y < d->rows; y++) {
        if (!g_visible(GX, GY + y * CELL, d->cols * CELL, CELL)) continue;
        for (x = 0; x < d->cols; x++) draw_cell(d, x, y);
    }
}

static void inval_cell(WINDOW *w, int x, int y, int r)
{
    wm_invalrect(w, GX + (x - r) * CELL, GY + (y - r) * CELL, (2 * r + 1) * CELL, (2 * r + 1) * CELL);
}
static void inval_field(WINDOW *w, MINE *d) { wm_invalrect(w, GX, GY, d->cols * CELL, d->rows * CELL); }
static void inval_face(WINDOW *w, MINE *d) { wm_invalrect(w, face_x(d) - 1, 15, 26, 26); }
static void inval_mines(WINDOW *w) { wm_invalrect(w, 16, 15, 41, 25); }
static void inval_time(WINDOW *w, MINE *d) { wm_invalrect(w, time_x(d) - 1, 15, 41, 25); }

/* ------------------------------------------------------------ game logic */
static void save_settings(MINE *d)
{
    ini_setint(cfg, sec, "Difficulty", d->level);
    ini_setint(cfg, sec, "Height", d->rows);
    ini_setint(cfg, sec, "Width", d->cols);
    ini_setint(cfg, sec, "Mines", d->mines);
    ini_setint(cfg, sec, "Mark", d->marks);
    ini_setint(cfg, sec, "Color", d->color);
}

static void new_game(WINDOW *w, MINE *d)
{
    memset(d->cell, 0, sizeof(d->cell));
    d->state = ST_READY;
    d->flags = d->opened = 0;
    d->secs = 0;
    d->elapsed = 0;
    d->track = TR_NONE;
    d->boomx = d->boomy = -1;
    wm_settimer(w, 0);
    wm_invalidate(w);
}

static void fit_window(WINDOW *w, MINE *d)
{
    int x, y, ww, hh;
    wm_sizeclient(w, cli_w(d), cli_h(d));
    x = w->r.l; y = w->r.t; ww = w->r.r - w->r.l; hh = w->r.b - w->r.t;
    if (x + ww > SCR_W) x = SCR_W - ww;
    if (y + hh > SCR_H) y = SCR_H - hh;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    wm_setrect(w, x, y, ww, hh);
}

static void set_level(WINDOW *w, MINE *d, int lv, int cols, int rows, int mines)
{
    if (lv < 3) { cols = lvdef[lv][0]; rows = lvdef[lv][1]; mines = lvdef[lv][2]; }
    if (cols < 8) cols = 8;
    if (cols > MAXC) cols = MAXC;
    if (rows < 8) rows = 8;
    if (rows > max_rows(w)) rows = max_rows(w);
    if (mines < 10) mines = 10;
    if (mines > (cols - 1) * (rows - 1)) mines = (cols - 1) * (rows - 1);
    d->level = lv; d->cols = cols; d->rows = rows; d->mines = mines;
    save_settings(d);
    new_game(w, d);
    fit_window(w, d);
}

static void place_mines(MINE *d, int sx, int sy)
{
    int n = 0, x, y, i, j;
    while (n < d->mines) {
        x = rand() % d->cols;
        y = rand() % d->rows;
        if ((x == sx && y == sy) || (d->cell[y * MAXC + x] & F_MINE)) continue;
        d->cell[y * MAXC + x] |= F_MINE;
        n++;
    }
    for (y = 0; y < d->rows; y++)
        for (x = 0; x < d->cols; x++) {
            int c = 0;
            for (j = y - 1; j <= y + 1; j++)
                for (i = x - 1; i <= x + 1; i++)
                    if (i >= 0 && j >= 0 && i < d->cols && j < d->rows && (d->cell[j * MAXC + i] & F_MINE)) c++;
            d->cell[y * MAXC + x] = (d->cell[y * MAXC + x] & 0xF0) | c;
        }
    if (seeded)
        for (y = 0; y < d->rows; y++) {
            char row[MAXC + 1];
            for (x = 0; x < d->cols; x++) row[x] = (d->cell[y * MAXC + x] & F_MINE) ? '*' : '0' + (d->cell[y * MAXC + x] & 15);
            row[x] = 0;
            wlog("mine %2d %s", y, row);
        }
}

static void best_times(WINDOW *w);
static void record_dialog(WINDOW *w, int lv);

static void game_won(WINDOW *w, MINE *d)
{
    int i;
    d->state = ST_WON;
    wm_settimer(w, 0);
    for (i = 0; i < MAXC * MAXR; i++)
        if ((d->cell[i] & F_MINE) && !(d->cell[i] & F_FLAG)) { d->cell[i] |= F_FLAG; d->cell[i] &= ~F_QUES; }
    d->flags = d->mines;
    wm_invalidate(w);
    if (d->level < 3) {
        char key[8];
        sprintf(key, "Time%d", d->level + 1);
        if (d->secs < ini_getint(cfg, sec, key, 999)) {
            ini_setint(cfg, sec, key, d->secs);
            record_dialog(w, d->level);
            if (wm_isvalid(w)) best_times(w);
        }
    }
}

static void game_lost(WINDOW *w, MINE *d, int x, int y)
{
    d->state = ST_LOST;
    d->boomx = x; d->boomy = y;
    wm_settimer(w, 0);
    inval_field(w, d);
    inval_face(w, d);
}

static void start_game(WINDOW *w, MINE *d, int x, int y)
{
    place_mines(d, x, y);
    d->state = ST_PLAY;
    d->secs = 1;
    d->elapsed = 0;
    d->last = tick_ms();
    wm_settimer(w, 220);
    inval_time(w, d);
}

/* returns 0 if a mine was hit */
static int reveal(WINDOW *w, MINE *d, int x, int y)
{
    int sp = 0, i, j, k, cx, cy, cnt = 0;
    BYTE *c;
    if (x < 0 || y < 0 || x >= d->cols || y >= d->rows) return 1;
    c = &d->cell[y * MAXC + x];
    if (*c & (F_OPEN | F_FLAG)) return 1;
    if (d->state == ST_READY) start_game(w, d, x, y);
    if (*c & F_MINE) {
        *c |= F_OPEN;
        game_lost(w, d, x, y);
        return 0;
    }
    *c = (*c | F_OPEN) & ~F_QUES;
    d->opened++;
    d->stk[sp++] = y * MAXC + x;
    while (sp > 0) {
        k = d->stk[--sp];
        cx = k % MAXC; cy = k / MAXC;
        cnt++;
        if (d->cell[k] & 15) continue;
        for (j = cy - 1; j <= cy + 1; j++)
            for (i = cx - 1; i <= cx + 1; i++) {
                BYTE *n;
                if (i < 0 || j < 0 || i >= d->cols || j >= d->rows) continue;
                n = &d->cell[j * MAXC + i];
                if (*n & (F_OPEN | F_FLAG | F_MINE)) continue;
                *n = (*n | F_OPEN) & ~F_QUES;
                d->opened++;
                d->stk[sp++] = j * MAXC + i;
            }
    }
    if (cnt > 1) inval_field(w, d); else inval_cell(w, x, y, 0);
    return 1;
}

static void check_win(WINDOW *w, MINE *d)
{
    if (d->state == ST_PLAY && d->opened == d->cols * d->rows - d->mines) game_won(w, d);
}

static void chord(WINDOW *w, MINE *d, int x, int y)
{
    int i, j, f = 0;
    BYTE c;
    if (x < 0 || y < 0 || x >= d->cols || y >= d->rows) return;
    c = d->cell[y * MAXC + x];
    if (!(c & F_OPEN) || !(c & 15)) return;
    for (j = y - 1; j <= y + 1; j++)
        for (i = x - 1; i <= x + 1; i++)
            if (i >= 0 && j >= 0 && i < d->cols && j < d->rows && (d->cell[j * MAXC + i] & F_FLAG)) f++;
    if (f != (c & 15)) return;
    for (j = y - 1; j <= y + 1; j++)
        for (i = x - 1; i <= x + 1; i++)
            if (d->state == ST_PLAY) reveal(w, d, i, j);
    check_win(w, d);
}

static void toggle_mark(WINDOW *w, MINE *d, int x, int y)
{
    BYTE *c;
    if (x < 0 || y < 0 || x >= d->cols || y >= d->rows) return;
    c = &d->cell[y * MAXC + x];
    if (*c & F_OPEN) return;
    if (*c & F_FLAG) {
        *c &= ~F_FLAG; d->flags--;
        if (d->marks) *c |= F_QUES;
    } else if (*c & F_QUES) *c &= ~F_QUES;
    else { *c |= F_FLAG; d->flags++; }
    inval_cell(w, x, y, 0);
    inval_mines(w);
}

static int hit_cell(MINE *d, int mx, int my, int *cx, int *cy)
{
    if (mx < GX || my < GY) return 0;
    *cx = (mx - GX) / CELL; *cy = (my - GY) / CELL;
    return *cx < d->cols && *cy < d->rows;
}

static int in_face(MINE *d, int mx, int my)
{
    int fx = face_x(d);
    return mx >= fx && mx < fx + 24 && my >= 16 && my < 40;
}

static void set_press(WINDOW *w, MINE *d, int mx, int my)
{
    int cx, cy;
    if (!hit_cell(d, mx, my, &cx, &cy)) cx = cy = -5;
    if (cx == d->pcx && cy == d->pcy) return;
    if (d->pcx >= 0) inval_cell(w, d->pcx, d->pcy, d->track == TR_CHORD);
    d->pcx = cx; d->pcy = cy;
    if (cx >= 0) inval_cell(w, cx, cy, d->track == TR_CHORD);
}

static void end_track(WINDOW *w, MINE *d)
{
    if (d->pcx >= 0) inval_cell(w, d->pcx, d->pcy, 1);
    d->track = TR_NONE;
    d->pcx = d->pcy = -5;
    inval_face(w, d);
}

static void tick(WINDOW *w, MINE *d)
{
    long now = tick_ms(), dt = now - d->last;
    int s;
    if (dt < 0) dt += 86400000L;
    d->last = now;
    if (d->state != ST_PLAY) return;
    if (w->state != WST_MIN) d->elapsed += dt;
    s = 1 + (int)(d->elapsed / 1000L);
    if (s > 999) s = 999;
    if (s != d->secs) { d->secs = s; inval_time(w, d); }
}

/* ------------------------------------------------------------ dialogs */
static long custom_proc(WINDOW *w, int msg, int a, long b)
{
    int *v = (int *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        v[0] = atoi(ctl_gettext(w, 10));
        v[1] = atoi(ctl_gettext(w, 11));
        v[2] = atoi(ctl_gettext(w, 12));
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void custom_dialog(WINDOW *w, MINE *d)
{
    WINDOW *g;
    int v[3];
    char b[8];
    g = dlg_create(w, "Custom Field", 222, 112, custom_proc, v);
    if (!g) return;
    ctl_add(g, CT_LABEL, 0, 14, 15, 60, 18, "&Height:", 0);
    sprintf(b, "%d", d->rows);
    ctl_add(g, CT_EDIT, 10, 74, 12, 46, 24, b, 0);
    ctl_add(g, CT_LABEL, 0, 14, 45, 60, 18, "&Width:", 0);
    sprintf(b, "%d", d->cols);
    ctl_add(g, CT_EDIT, 11, 74, 42, 46, 24, b, 0);
    ctl_add(g, CT_LABEL, 0, 14, 75, 60, 18, "&Mines:", 0);
    sprintf(b, "%d", d->mines);
    ctl_add(g, CT_EDIT, 12, 74, 72, 46, 24, b, 0);
    ctl_add(g, CT_BUTTON, IDOK, 134, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(g, CT_BUTTON, IDCANCEL, 134, 46, 76, 26, "Cancel", 0);
    ctl_focus(g, ctl_find(g, 10));
    if (dlg_run(g) == IDOK && wm_isvalid(w)) set_level(w, d, 3, v[1], v[0], v[2]);
}

static void bt_fill(WINDOW *g)
{
    int i;
    char key[8], b[40];
    for (i = 0; i < 3; i++) {
        sprintf(key, "Time%d", i + 1);
        sprintf(b, "%d seconds", ini_getint(cfg, sec, key, 999));
        ctl_settext(g, 20 + i, b);
        sprintf(key, "Name%d", i + 1);
        ctl_settext(g, 30 + i, ini_get(cfg, sec, key, "Anonymous"));
    }
}

static long bt_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && a == 40 && b == CN_CLICKED) {
        int i;
        char key[8];
        for (i = 0; i < 3; i++) {
            sprintf(key, "Time%d", i + 1); ini_setint(cfg, sec, key, 999);
            sprintf(key, "Name%d", i + 1); ini_set(cfg, sec, key, "Anonymous");
        }
        bt_fill(w);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void best_times(WINDOW *w)
{
    WINDOW *g;
    int i;
    g = dlg_create(w, "Fastest Mine Sweepers", 360, 124, bt_proc, NULL);
    if (!g) return;
    for (i = 0; i < 3; i++) {
        char lb[16];
        sprintf(lb, "%s:", lvname[i]);
        ctl_add(g, CT_LABEL, 0, 18, 14 + i * 22, 100, 18, lb, 0);
        ctl_add(g, CT_LABEL, 20 + i, 124, 14 + i * 22, 90, 18, "", CF_RIGHT);
        ctl_add(g, CT_LABEL, 30 + i, 232, 14 + i * 22, 120, 18, "", 0);
    }
    bt_fill(g);
    ctl_add(g, CT_BUTTON, 40, 66, 88, 112, 26, "&Reset Scores", 0);
    ctl_add(g, CT_BUTTON, IDOK, 208, 88, 76, 26, "OK", CF_DEFAULT);
    ctl_focus(g, ctl_find(g, IDOK));
    dlg_run(g);
}

static long rec_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && (a == IDOK || a == IDCANCEL) && b == CN_CLICKED) {
        char key[8], *t = ctl_gettext(w, 10);
        while (*t == ' ') t++;
        sprintf(key, "Name%d", (int)w->user + 1);
        ini_set(cfg, sec, key, *t ? t : "Anonymous");
        dlg_end(w, IDOK);
        return 1;
    }
    if (msg == WM_CLOSE) { wm_send(w, WM_COMMAND, IDOK, CN_CLICKED); return 1; }
    return dlg_defproc(w, msg, a, b);
}

static void record_dialog(WINDOW *w, int lv)
{
    WINDOW *g;
    CONTROL *e;
    char t[100], key[8];
    sprintf(t, "You have the fastest time\nfor %s level.\nPlease enter your name.", lv == 0 ? "beginner" : lv == 1 ? "intermediate" : "expert");
    g = dlg_create(w, "Congratulations", 260, 140, rec_proc, NULL);
    if (!g) return;
    g->user = lv;
    ctl_add(g, CT_LABEL, 0, 20, 10, 230, 54, t, 0);
    sprintf(key, "Name%d", lv + 1);
    e = ctl_add(g, CT_EDIT, 10, 30, 70, 200, 24, ini_get(cfg, sec, key, "Anonymous"), 0);
    if (e) e->textmax = 31;
    ctl_add(g, CT_BUTTON, IDOK, 92, 104, 76, 26, "OK", CF_DEFAULT);
    ctl_focus(g, e);
    dlg_run(g);
}

/* ------------------------------------------------------------ window */
static long mine_proc(WINDOW *w, int msg, int a, long b)
{
    MINE *d = (MINE *)w->data;
    int cx, cy;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("WINMINE");
        w->bg = BG_NONE;
        return 0;
    case WM_PAINT:
        if (d) paint(w, d);
        return 1;
    case WM_INITMENU:
        menu_check(m_bar, CM_BEG, d->level == 0);
        menu_check(m_bar, CM_INT, d->level == 1);
        menu_check(m_bar, CM_EXP, d->level == 2);
        menu_check(m_bar, CM_CUSTOM, d->level == 3);
        menu_check(m_bar, CM_MARKS, d->marks);
        menu_check(m_bar, CM_COLOR, d->color);
        return 0;
    case WM_LBUTTONDOWN:
        if (in_face(d, a, (int)b)) {
            d->track = TR_FACE; d->facein = 1;
            inval_face(w, d);
            return 1;
        }
        if (d->state == ST_WON || d->state == ST_LOST || d->track != TR_NONE) return 1;
        if (!hit_cell(d, a, (int)b, &cx, &cy)) return 1;
        d->track = ((ms_b & 2) || (kb_shift & KS_SHIFT)) ? TR_CHORD : TR_LEFT;
        d->pcx = d->pcy = -5;
        set_press(w, d, a, (int)b);
        inval_face(w, d);
        return 1;
    case WM_MOUSEMOVE:
        if (d->track == TR_FACE) {
            int in = in_face(d, a, (int)b);
            if (in != d->facein) { d->facein = in; inval_face(w, d); }
        } else if (d->track == TR_LEFT || d->track == TR_CHORD) set_press(w, d, a, (int)b);
        return 1;
    case WM_LBUTTONUP:
        if (d->track == TR_FACE) {
            int in = in_face(d, a, (int)b);
            d->track = TR_NONE;
            inval_face(w, d);
            if (in) new_game(w, d);
            return 1;
        }
        if (d->track == TR_LEFT || d->track == TR_CHORD) {
            int t = d->track;
            end_track(w, d);
            if (hit_cell(d, a, (int)b, &cx, &cy)) {
                if (t == TR_CHORD) chord(w, d, cx, cy);
                else if (reveal(w, d, cx, cy)) check_win(w, d);
            }
        }
        return 1;
    case WM_RBUTTONDOWN:
        if (d->track == TR_LEFT) {
            inval_cell(w, d->pcx, d->pcy, 1);
            d->track = TR_CHORD;
            inval_cell(w, d->pcx, d->pcy, 1);
            return 1;
        }
        if (d->track != TR_NONE || (ms_b & 1)) return 1;
        if (d->state == ST_WON || d->state == ST_LOST) return 1;
        if (hit_cell(d, a, (int)b, &cx, &cy)) toggle_mark(w, d, cx, cy);
        return 1;
    case WM_RBUTTONUP:
        if (d->track == TR_CHORD) {
            end_track(w, d);
            if (hit_cell(d, a, (int)b, &cx, &cy)) chord(w, d, cx, cy);
        }
        return 1;
    case WM_TIMER:
        tick(w, d);
        return 1;
    case WM_KEY:
        if (a == K_F2) { new_game(w, d); return 1; }
        return 0;
    case WM_COMMAND:
        switch (a) {
        case CM_NEW: new_game(w, d); break;
        case CM_BEG: set_level(w, d, 0, 0, 0, 0); break;
        case CM_INT: set_level(w, d, 1, 0, 0, 0); break;
        case CM_EXP: set_level(w, d, 2, 0, 0, 0); break;
        case CM_CUSTOM: custom_dialog(w, d); break;
        case CM_MARKS:
            d->marks = !d->marks;
            if (!d->marks) {
                int i;
                for (i = 0; i < MAXC * MAXR; i++) d->cell[i] &= ~F_QUES;
                inval_field(w, d);
            }
            save_settings(d);
            break;
        case CM_COLOR: d->color = !d->color; save_settings(d); wm_invalidate(w); break;
        case CM_BEST: best_times(w); break;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); break;
        case CM_ABOUT:
            aboutbox(w, "Minesweeper", "Find the mines without blowing up!\nLeft click reveals, right click flags, both buttons (or Shift+click) on a number clears its neighbours.", w->icon);
            break;
        }
        return 1;
    case WM_DESTROY:
        ini_setint(cfg, sec, "Xpos", w->rnorm.l);
        ini_setint(cfg, sec, "Ypos", w->rnorm.t);
        if (d) free(d);
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *mine_main(const char *args)
{
    MINE *d;
    WINDOW *w;
    int x, y;
    (void)args;
    d = (MINE *)calloc(1, sizeof(MINE));
    if (!d) { msgbox(active, "Not enough memory to run Minesweeper.", "Minesweeper", MB_OK | MB_ICONSTOP); return NULL; }
    /* a numeric argument seeds the generator (reproducible boards for testing) */
    if (args && *args >= '0' && *args <= '9') { srand((unsigned)atoi(args)); seeded = 1; }
    else { srand((unsigned)tick_ms()); seeded = 0; }
    d->level = ini_getint(cfg, sec, "Difficulty", 0);
    if (d->level < 0 || d->level > 3) d->level = 0;
    d->rows = ini_getint(cfg, sec, "Height", 9);
    d->cols = ini_getint(cfg, sec, "Width", 9);
    d->mines = ini_getint(cfg, sec, "Mines", 10);
    d->marks = ini_getint(cfg, sec, "Mark", 1) != 0;
    d->color = ini_getint(cfg, sec, "Color", 1) != 0;
    d->pcx = d->pcy = -5;
    x = ini_getint(cfg, sec, "Xpos", 80);
    y = ini_getint(cfg, sec, "Ypos", 60);
    if (x < 0 || x > SCR_W - 60) x = 80;
    if (y < 0 || y > SCR_H - 60) y = 60;
    w = wm_create("Minesweeper", x, y, 200, 260, WS_FIXEDWIN, mine_proc, d, NULL);
    if (!w) { free(d); return NULL; }
    set_level(w, d, d->level, d->cols, d->rows, d->mines);
    return w;
}

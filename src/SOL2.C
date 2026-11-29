/* SOL2.C - Solitaire card rendering: faces, court figures, card backs */
#include "wrld.h"

#define CW 71
#define CH 96

/* shared with SOL.C */
void sol_face(int x, int y, int card);
void sol_back(int x, int y, int kind);
void sol_blank(int x, int y, int fill);
void sol_empty(int x, int y);

static const unsigned rankbm[13][10] = {
    {0x3800,0x3800,0x6C00,0x6C00,0x6C00,0xC600,0xFE00,0xC600,0xC600,0xC600},
    {0x7C00,0xC600,0x0600,0x0600,0x0C00,0x1800,0x3000,0x6000,0xC000,0xFE00},
    {0x7C00,0xC600,0x0600,0x0600,0x3C00,0x0600,0x0600,0x0600,0xC600,0x7C00},
    {0x0C00,0x1C00,0x3C00,0x6C00,0xCC00,0xCC00,0xFE00,0x0C00,0x0C00,0x0C00},
    {0xFE00,0xC000,0xC000,0xFC00,0x0600,0x0600,0x0600,0x0600,0xC600,0x7C00},
    {0x3C00,0x6000,0xC000,0xC000,0xFC00,0xC600,0xC600,0xC600,0xC600,0x7C00},
    {0xFE00,0x0600,0x0C00,0x0C00,0x1800,0x1800,0x3000,0x3000,0x3000,0x3000},
    {0x7C00,0xC600,0xC600,0xC600,0x7C00,0xC600,0xC600,0xC600,0xC600,0x7C00},
    {0x7C00,0xC600,0xC600,0xC600,0xC600,0x7E00,0x0600,0x0600,0x0C00,0x7800},
    {0x6780,0xECC0,0x6CC0,0x6CC0,0x6CC0,0x6CC0,0x6CC0,0x6CC0,0x6CC0,0xF780},
    {0x1E00,0x0600,0x0600,0x0600,0x0600,0x0600,0x0600,0xC600,0xC600,0x7C00},
    {0x7C00,0xC600,0xC600,0xC600,0xC600,0xC600,0xDE00,0xCC00,0x7E00,0x0200},
    {0xC600,0xCC00,0xD800,0xF000,0xE000,0xF000,0xD800,0xCC00,0xC600,0xC600}
};
static const unsigned smallbm[4][7] = {
    {0x3800,0x3800,0xD600,0xFE00,0xD600,0x1000,0x3800},
    {0x1000,0x3800,0x7C00,0xFE00,0x7C00,0x3800,0x1000},
    {0x6C00,0xFE00,0xFE00,0xFE00,0x7C00,0x3800,0x1000},
    {0x1000,0x3800,0x7C00,0xFE00,0xFE00,0x5400,0x3800}
};
static const unsigned pipbm[4][12] = {
    {0x0E00,0x1F00,0x1F00,0x1F00,0x6EC0,0xFFE0,0xFFE0,0xFFE0,0x64C0,0x0400,0x0E00,0x1F00},
    {0x0400,0x0E00,0x0E00,0x1F00,0x3F80,0x7FC0,0x7FC0,0x3F80,0x1F00,0x0E00,0x0E00,0x0400},
    {0x71C0,0xFBE0,0xFFE0,0xFFE0,0xFFE0,0x7FC0,0x7FC0,0x3F80,0x1F00,0x0E00,0x0E00,0x0400},
    {0x0400,0x0E00,0x1F00,0x3F80,0x7FC0,0xFFE0,0xFFE0,0xFFE0,0x75C0,0x0400,0x0E00,0x1F00}
};
/* pip layouts for 2..10: count, then (column, centre y) pairs; columns 0/1/2 = left/centre/right */
static const BYTE piplay[] = {
    2, 1,16, 1,80,
    3, 1,16, 1,48, 1,80,
    4, 0,16, 2,16, 0,80, 2,80,
    5, 0,16, 2,16, 1,48, 0,80, 2,80,
    6, 0,16, 2,16, 0,48, 2,48, 0,80, 2,80,
    7, 0,16, 2,16, 1,32, 0,48, 2,48, 0,80, 2,80,
    8, 0,16, 2,16, 1,32, 0,48, 2,48, 1,64, 0,80, 2,80,
    9, 0,16, 2,16, 0,37, 2,37, 1,48, 0,59, 2,59, 0,80, 2,80,
    10, 0,16, 2,16, 1,27, 0,37, 2,37, 0,59, 2,59, 1,69, 0,80, 2,80
};

static unsigned rev_bits(unsigned b, int n)
{
    unsigned r = 0;
    int i;
    for (i = 0; i < n; i++)
        if (b & (0x8000u >> i)) r |= 0x8000u >> (n - 1 - i);
    return r;
}

static void glyph(int x, int y, const unsigned *rows, int h, int n, int c, int flip)
{
    int r;
    for (r = 0; r < h; r++) {
        if (flip) g_bits(x, y + r, rev_bits(rows[h - 1 - r], n), n, c);
        else g_bits(x, y + r, rows[r], n, c);
    }
}

void sol_blank(int x, int y, int fill)
{
    g_hline(x + 2, y, CW - 4, C_BLACK);
    g_hline(x + 2, y + CH - 1, CW - 4, C_BLACK);
    g_vline(x, y + 2, CH - 4, C_BLACK);
    g_vline(x + CW - 1, y + 2, CH - 4, C_BLACK);
    g_pixel(x + 1, y + 1, C_BLACK);
    g_pixel(x + CW - 2, y + 1, C_BLACK);
    g_pixel(x + 1, y + CH - 2, C_BLACK);
    g_pixel(x + CW - 2, y + CH - 2, C_BLACK);
    if (fill == C_NONE) return;
    g_fill(x + 2, y + 1, CW - 4, CH - 2, fill);
    g_vline(x + 1, y + 2, CH - 4, fill);
    g_vline(x + CW - 2, y + 2, CH - 4, fill);
}

void sol_empty(int x, int y)
{
    sol_blank(x, y, C_NONE);
    g_hline(x + 3, y + 2, CW - 6, C_LIME);
    g_vline(x + 2, y + 3, CH - 6, C_LIME);
}

/* ------------------------------------------------------------ large suit symbols (aces) */
static void big_suit(int cx, int cy, int s, int suit, int c)
{
    int p[8], d;
    switch (suit) {
    case 2: /* heart */
        g_ellipse(cx - s, cy - s, s + 2, s + 2, c, 1);
        g_ellipse(cx - 1, cy - s, s + 2, s + 2, c, 1);
        p[0] = cx - s; p[1] = cy - s / 2 + 1;
        p[2] = cx + s; p[3] = cy - s / 2 + 1;
        p[4] = cx; p[5] = cy + s + 1;
        g_polygon(3, p, c, 1);
        break;
    case 3: /* spade */
        g_ellipse(cx - s, cy - 1, s + 2, s + 2, c, 1);
        g_ellipse(cx - 1, cy - 1, s + 2, s + 2, c, 1);
        p[0] = cx - s; p[1] = cy + s / 2;
        p[2] = cx + s; p[3] = cy + s / 2;
        p[4] = cx; p[5] = cy - s - s / 3;
        g_polygon(3, p, c, 1);
        p[0] = cx; p[1] = cy + s / 3;
        p[2] = cx - s / 2; p[3] = cy + s + s / 2;
        p[4] = cx + s / 2; p[5] = cy + s + s / 2;
        g_polygon(3, p, c, 1);
        break;
    case 1: /* diamond */
        p[0] = cx; p[1] = cy - s - s / 3;
        p[2] = cx + s - s / 6; p[3] = cy;
        p[4] = cx; p[5] = cy + s + s / 3;
        p[6] = cx - s + s / 6; p[7] = cy;
        g_polygon(4, p, c, 1);
        break;
    default: /* club */
        d = s + s / 4;
        g_ellipse(cx - d / 2, cy - s - s / 4, d + 1, d + 1, c, 1);
        g_ellipse(cx - s - s / 6, cy - s / 4 - 1, d + 1, d + 1, c, 1);
        g_ellipse(cx + s / 6 - d / 4 + 1, cy - s / 4 - 1, d + 1, d + 1, c, 1);
        g_fill(cx - s / 4, cy - s / 3, s / 2 + 1, s / 2, c);
        p[0] = cx; p[1] = cy;
        p[2] = cx - s / 2; p[3] = cy + s + s / 3;
        p[4] = cx + s / 2; p[5] = cy + s + s / 3;
        g_polygon(3, p, c, 1);
        break;
    }
}

/* ------------------------------------------------------------ court figures */
static int fx0, fy0, frot;          /* figure frame origin and 180 degree rotation flag */
#define FW 43
#define FH 76

static int tx(int x) { return frot ? fx0 + FW - 1 - x : fx0 + x; }
static int ty(int y) { return frot ? fy0 + FH - 1 - y : fy0 + y; }

static void f_fill(int x, int y, int w, int h, int c)
{
    if (frot) g_fill(fx0 + FW - x - w, fy0 + FH - y - h, w, h, c);
    else g_fill(fx0 + x, fy0 + y, w, h, c);
}

static void f_ell(int x, int y, int w, int h, int c, int filled)
{
    if (frot) g_ellipse(fx0 + FW - x - w, fy0 + FH - y - h, w, h, c, filled);
    else g_ellipse(fx0 + x, fy0 + y, w, h, c, filled);
}

static void f_poly(int n, const int *pts, int c, int filled)
{
    int p[24], i;
    for (i = 0; i < n; i++) { p[i * 2] = tx(pts[i * 2]); p[i * 2 + 1] = ty(pts[i * 2 + 1]); }
    g_polygon(n, p, c, filled);
}

static void f_line(int x0, int y0, int x1, int y1, int c)
{
    g_line(tx(x0), ty(y0), tx(x1), ty(y1), c);
}

static void f_pix(int x, int y, int c) { g_pixel(tx(x), ty(y), c); }

static const int body_pts[] = {1,37, 4,26, 13,21, 29,21, 38,26, 41,37};
static const int collar_pts[] = {13,21, 29,21, 26,27, 21,30, 16,27};
static const int kcrown[] = {13,9, 13,2, 17,6, 21,0, 25,6, 29,2, 29,9};
static const int qcrown[] = {15,8, 15,3, 18,6, 21,2, 24,6, 27,3, 27,8};
static const int jhat[] = {12,9, 15,2, 27,2, 31,9};
static const int kbeard[] = {15,14, 27,14, 26,20, 21,24, 16,20};
static const int axe[] = {4,2, 10,5, 10,11, 4,8};

static void half_figure(int rank, int suit)
{
    int prim = (suit == 1 || suit == 2) ? C_RED : C_BLUE;
    int sec = C_YELLOW;
    int alt = (suit == 1 || suit == 2) ? C_BLUE : C_RED;
    int i;
    /* robe */
    f_poly(6, body_pts, prim, 1);
    f_poly(6, body_pts, C_BLACK, 0);
    f_fill(18, 28, 7, 10, sec);
    for (i = 19; i < 25; i += 2) f_fill(i, 29, 1, 9, alt);
    f_line(18, 28, 18, 37, C_BLACK);
    f_line(24, 28, 24, 37, C_BLACK);
    f_line(7, 28, 12, 37, C_BLACK);
    f_line(35, 28, 30, 37, C_BLACK);
    f_fill(3, 33, 7, 2, sec);
    f_fill(33, 33, 7, 2, sec);
    f_poly(5, collar_pts, sec, 1);
    f_poly(5, collar_pts, C_BLACK, 0);
    f_pix(21, 25, alt); f_pix(18, 23, alt); f_pix(24, 23, alt);
    /* hair behind the head */
    if (rank == 11) {
        f_ell(10, 6, 7, 18, sec, 1);
        f_ell(26, 6, 7, 18, sec, 1);
        f_ell(10, 6, 7, 18, C_BLACK, 0);
        f_ell(26, 6, 7, 18, C_BLACK, 0);
    } else if (rank == 10) {
        f_fill(13, 7, 17, 9, sec);
    }
    /* head */
    f_ell(14, 5, 15, 16, C_WHITE, 1);
    f_ell(14, 5, 15, 16, C_BLACK, 0);
    if (rank == 12) {
        f_poly(5, kbeard, C_SILVER, 1);
        f_poly(5, kbeard, C_BLACK, 0);
        f_line(19, 16, 23, 16, C_BLACK);
    } else {
        f_line(19, 16, 23, 16, C_RED);
    }
    f_pix(18, 11, C_BLACK); f_pix(24, 11, C_BLACK);
    f_pix(17, 10, C_BLACK); f_pix(25, 10, C_BLACK);
    f_line(21, 11, 21, 13, C_BLACK);
    /* headwear and item */
    if (rank == 12) {
        f_poly(7, kcrown, sec, 1);
        f_poly(7, kcrown, C_BLACK, 0);
        f_fill(14, 7, 15, 2, alt);
        f_pix(21, 3, C_RED);
        f_fill(37, 4, 2, 22, C_SILVER);
        f_line(36, 4, 36, 25, C_BLACK);
        f_line(39, 4, 39, 25, C_BLACK);
        f_fill(34, 23, 8, 2, sec);
        f_line(34, 22, 41, 22, C_BLACK);
    } else if (rank == 11) {
        f_poly(7, qcrown, sec, 1);
        f_poly(7, qcrown, C_BLACK, 0);
        f_line(35, 14, 34, 27, C_GREEN);
        f_ell(32, 8, 7, 7, alt, 1);
        f_ell(32, 8, 7, 7, C_BLACK, 0);
        f_pix(35, 11, sec);
        f_fill(36, 18, 3, 2, C_GREEN);
    } else {
        f_poly(4, jhat, prim, 1);
        f_poly(4, jhat, C_BLACK, 0);
        f_fill(13, 7, 18, 2, sec);
        f_line(27, 3, 34, 0, alt);
        f_line(27, 4, 35, 1, alt);
        f_line(6, 2, 6, 30, C_OLIVE);
        f_line(7, 2, 7, 30, C_BLACK);
        f_poly(4, axe, C_SILVER, 1);
        f_poly(4, axe, C_BLACK, 0);
    }
}

static void court(int x, int y, int rank, int suit, int col)
{
    fx0 = x + 14; fy0 = y + 10;
    if (!g_visible(fx0, fy0, FW, FH)) return;
    g_rect(fx0 - 1, fy0 - 1, FW + 2, FH + 2, C_BLACK);
    if (g_visible(fx0, fy0, FW, FH / 2)) { frot = 0; half_figure(rank, suit); }
    if (g_visible(fx0, fy0 + FH / 2, FW, FH - FH / 2)) { frot = 1; half_figure(rank, suit); }
    g_hline(fx0, fy0 + FH / 2, FW, C_BLACK);
    glyph(fx0 + 2, fy0 + 2, pipbm[suit], 12, 11, col, 0);
    glyph(fx0 + FW - 13, fy0 + FH - 14, pipbm[suit], 12, 11, col, 1);
}

/* ------------------------------------------------------------ face */
void sol_face(int x, int y, int card)
{
    int suit = card / 13, rank = card % 13;
    int col = (suit == 1 || suit == 2) ? C_RED : C_BLACK;
    int gw = rank == 9 ? 10 : 7, gx = rank == 9 ? 2 : 3;
    int i, n, k;
    const BYTE *p;
    sol_blank(x, y, C_WHITE);
    glyph(x + gx, y + 3, rankbm[rank], 10, gw, col, 0);
    glyph(x + 3, y + 14, smallbm[suit], 7, 7, col, 0);
    glyph(x + CW - gx - gw, y + CH - 13, rankbm[rank], 10, gw, col, 1);
    glyph(x + CW - 10, y + CH - 21, smallbm[suit], 7, 7, col, 1);
    if (!g_visible(x + 12, y + 8, CW - 24, CH - 16)) return;
    if (rank == 0) {
        if (suit == 3) {
            big_suit(x + 35, y + 44, 17, 3, C_BLACK);
            big_suit(x + 35, y + 45, 7, 3, C_WHITE);
            big_suit(x + 35, y + 46, 4, 3, C_BLACK);
        } else big_suit(x + 35, y + 46, 11, suit, col);
        return;
    }
    if (rank >= 10) { court(x, y, rank, suit, col); return; }
    p = piplay;
    for (k = 1; k < rank; k++) p += 1 + 2 * p[0];
    n = p[0];
    for (i = 0; i < n; i++) {
        int px = x + 15 + p[1 + i * 2] * 15;
        int cy = p[2 + i * 2];
        glyph(px, y + cy - 6, pipbm[suit], 12, 11, col, cy > 48);
    }
}

/* ------------------------------------------------------------ backs */
static const BYTE pat_lattice[8] = {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81};
static const BYTE pat_diam[8] = {0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00};
static const BYTE pat_weave[8] = {0xF0, 0xF0, 0xF0, 0x88, 0x0F, 0x0F, 0x0F, 0x88};
static const BYTE pat_brick[8] = {0xFF, 0x80, 0x80, 0x80, 0xFF, 0x08, 0x08, 0x08};
static const BYTE pat_dots[8] = {0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00, 0x88};

static void fish(int x, int y, int dir, int c)
{
    int p[6];
    g_ellipse(x, y, 14, 8, c, 1);
    if (dir > 0) { p[0] = x + 1; p[1] = y + 4; p[2] = x - 5; p[3] = y; p[4] = x - 5; p[5] = y + 8; }
    else { p[0] = x + 12; p[1] = y + 4; p[2] = x + 18; p[3] = y; p[4] = x + 18; p[5] = y + 8; }
    g_polygon(3, p, c, 1);
    g_pixel(dir > 0 ? x + 10 : x + 3, y + 3, C_BLACK);
}

void sol_back(int x, int y, int kind)
{
    GSTATE gs;
    int bx = x + 4, by = y + 4, bw = CW - 8, bh = CH - 8, i, j, p[12];
    sol_blank(x, y, C_WHITE);
    if (!g_visible(bx, by, bw, bh)) return;
    g_save(&gs);
    g_cliprel(bx, by, bw, bh);
    switch (kind) {
    default: /* blue lattice */
        g_pattern(bx, by, bw, bh, pat_lattice, C_WHITE, C_BLUE);
        break;
    case 1: /* red diamonds */
        g_pattern(bx, by, bw, bh, pat_diam, C_RED, C_MAROON);
        break;
    case 2: /* aquarium */
        g_fill(bx, by, bw, bh, C_BLUE);
        g_fill(bx, by + bh - 10, bw, 10, C_YELLOW);
        g_pattern(bx, by + bh - 10, bw, 10, pat_dots, C_OLIVE, C_YELLOW);
        for (i = 0; i < 4; i++) {
            g_line(bx + 8 + i * 15, by + bh - 10, bx + 5 + i * 15, by + bh - 28, C_GREEN);
            g_line(bx + 9 + i * 15, by + bh - 10, bx + 12 + i * 15, by + bh - 24, C_LIME);
        }
        fish(bx + 10, by + 12, 1, C_YELLOW);
        fish(bx + 36, by + 28, -1, C_RED);
        fish(bx + 14, by + 46, 1, C_LIME);
        fish(bx + 38, by + 58, -1, C_YELLOW);
        g_ellipse(bx + 50, by + 6, 4, 4, C_CYAN, 0);
        g_ellipse(bx + 53, by + 14, 3, 3, C_CYAN, 0);
        g_ellipse(bx + 6, by + 34, 3, 3, C_CYAN, 0);
        g_ellipse(bx + 28, by + 40, 4, 4, C_CYAN, 0);
        break;
    case 3: /* castle at night */
        g_fill(bx, by, bw, bh, C_NAVY);
        g_pattern(bx, by, bw, 40, pat_dots, C_WHITE, C_NAVY);
        g_ellipse(bx + 40, by + 6, 14, 14, C_YELLOW, 1);
        g_ellipse(bx + 45, by + 4, 14, 14, C_NAVY, 1);
        g_pattern(bx + 8, by + 44, 47, 44, pat_brick, C_GRAY, C_SILVER);
        g_pattern(bx + 2, by + 30, 14, 58, pat_brick, C_GRAY, C_SILVER);
        g_pattern(bx + 47, by + 30, 14, 58, pat_brick, C_GRAY, C_SILVER);
        for (i = 0; i < 3; i++) {
            g_fill(bx + 2 + i * 5, by + 26, 3, 4, C_SILVER);
            g_fill(bx + 47 + i * 5, by + 26, 3, 4, C_SILVER);
        }
        for (i = 0; i < 5; i++) g_fill(bx + 17 + i * 6, by + 40, 4, 4, C_SILVER);
        g_fill(bx + 7, by + 40, 4, 6, C_YELLOW);
        g_fill(bx + 52, by + 40, 4, 6, C_YELLOW);
        g_fill(bx + 27, by + 54, 9, 10, C_YELLOW);
        g_ellipse(bx + 24, by + 70, 15, 18, C_BLACK, 1);
        g_fill(bx + 24, by + 80, 15, 8, C_BLACK);
        break;
    case 4: /* shells */
        g_fill(bx, by, bw, bh, C_TEAL);
        for (j = -1; j < 12; j++)
            for (i = -1; i < 6; i++) {
                int ex = bx + i * 12 + ((j & 1) ? 6 : 0), ey = by + j * 8;
                g_ellipse(ex, ey, 13, 13, C_TEAL, 1);
                g_ellipse(ex, ey, 13, 13, C_CYAN, 0);
                g_ellipse(ex + 3, ey + 3, 7, 7, C_WHITE, 0);
            }
        break;
    case 5: /* roses */
        g_fill(bx, by, bw, bh, C_GREEN);
        for (j = 0; j < 6; j++)
            for (i = 0; i < 4; i++) {
                int ex = bx + 2 + i * 16 + ((j & 1) ? 8 : 0), ey = by + 2 + j * 15;
                g_fill(ex + 9, ey + 9, 5, 3, C_LIME);
                g_ellipse(ex, ey, 11, 11, C_RED, 1);
                g_ellipse(ex + 3, ey + 3, 5, 5, C_MAROON, 0);
                g_pixel(ex + 5, ey + 5, C_MAROON);
            }
        break;
    case 6: /* argyle */
        g_fill(bx, by, bw, bh, C_OLIVE);
        for (j = 0; j < 5; j++)
            for (i = 0; i < 3; i++) {
                int cx = bx + 10 + i * 22 + ((j & 1) ? 11 : 0), cy = by + 9 + j * 18;
                p[0] = cx; p[1] = cy - 9; p[2] = cx + 11; p[3] = cy; p[4] = cx; p[5] = cy + 9; p[6] = cx - 11; p[7] = cy;
                g_polygon(4, p, C_YELLOW, 1);
            }
        for (i = -6; i < 6; i++) {
            g_line(bx + i * 22, by, bx + i * 22 + 99, by + 81, C_MAROON);
            g_line(bx + i * 22 + 99, by, bx + i * 22, by + 81, C_MAROON);
        }
        break;
    case 7: /* palm beach */
        g_fill(bx, by, bw, 50, C_CYAN);
        g_ellipse(bx + 38, by + 6, 16, 16, C_YELLOW, 1);
        g_fill(bx, by + 50, bw, 18, C_BLUE);
        for (i = 0; i < 6; i++) g_hline(bx + 4 + i * 10, by + 55 + (i & 1) * 6, 5, C_WHITE);
        g_fill(bx, by + 68, bw, bh - 68, C_YELLOW);
        p[0] = bx + 16; p[1] = by + 80; p[2] = bx + 22; p[3] = by + 80; p[4] = bx + 26; p[5] = by + 26; p[6] = bx + 23; p[7] = by + 26;
        g_polygon(4, p, C_OLIVE, 1);
        g_thickline(bx + 24, by + 26, bx + 6, by + 34, C_GREEN, 3);
        g_thickline(bx + 24, by + 26, bx + 44, by + 32, C_GREEN, 3);
        g_thickline(bx + 24, by + 26, bx + 12, by + 16, C_GREEN, 3);
        g_thickline(bx + 24, by + 26, bx + 38, by + 16, C_GREEN, 3);
        g_thickline(bx + 24, by + 26, bx + 26, by + 12, C_GREEN, 3);
        g_ellipse(bx + 22, by + 26, 4, 4, C_MAROON, 1);
        break;
    case 8: /* tartan */
        g_fill(bx, by, bw, bh, C_NAVY);
        for (i = 0; i < 4; i++) g_fill(bx + 4 + i * 17, by, 8, bh, C_GREEN);
        for (j = 0; j < 6; j++) g_pattern(bx, by + 4 + j * 16, bw, 8, pat_dots, C_GREEN, C_NAVY);
        for (i = 0; i < 4; i++) g_vline(bx + 8 + i * 17, by, bh, C_RED);
        for (j = 0; j < 6; j++) g_hline(bx, by + 8 + j * 16, bw, C_RED);
        for (i = 0; i < 4; i++) g_vline(bx + 14 + i * 17, by, bh, C_YELLOW);
        break;
    case 9: /* basket weave */
        g_pattern(bx, by, bw, bh, pat_weave, C_MAGENTA, C_PURPLE);
        break;
    case 10: /* concentric frames */
        for (i = 0; i < 8; i++)
            g_fill(bx + i * 4, by + i * 4, bw - i * 8, bh - i * 8, (i & 1) ? C_YELLOW : C_RED);
        big_suit(bx + bw / 2, by + bh / 2, 6, 2, C_RED);
        break;
    case 11: /* robot */
        g_pattern(bx, by, bw, bh, pat_lattice, C_SILVER, C_GRAY);
        g_vline(bx + 31, by + 6, 10, C_BLACK);
        g_ellipse(bx + 28, by + 3, 7, 7, C_RED, 1);
        g_fill(bx + 16, by + 16, 31, 22, C_SILVER);
        g_rect(bx + 16, by + 16, 31, 22, C_BLACK);
        g_fill(bx + 21, by + 22, 6, 6, C_LIME);
        g_fill(bx + 36, by + 22, 6, 6, C_LIME);
        g_fill(bx + 23, by + 32, 17, 2, C_BLACK);
        g_fill(bx + 12, by + 42, 39, 30, C_BLUE);
        g_rect(bx + 12, by + 42, 39, 30, C_BLACK);
        g_fill(bx + 20, by + 48, 23, 10, C_SILVER);
        for (i = 0; i < 4; i++) g_fill(bx + 22 + i * 5, by + 51, 3, 4, (i & 1) ? C_RED : C_YELLOW);
        g_fill(bx + 4, by + 44, 7, 22, C_SILVER);
        g_fill(bx + 52, by + 44, 7, 22, C_SILVER);
        g_fill(bx + 17, by + 72, 9, 16, C_SILVER);
        g_fill(bx + 37, by + 72, 9, 16, C_SILVER);
        break;
    }
    g_restore(&gs);
    g_rect(bx, by, bw, bh, C_BLACK);
}

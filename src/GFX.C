/*
 * GFX.C - VGA mode 12h (640x480x16) graphics.
 *
 * Nothing is ever drawn directly on the visible screen.  The window manager
 * calls g_compose() for every dirty rectangle; the rectangle is rendered in
 * horizontal bands into an off-screen planar buffer and each finished band is
 * copied to video memory in one go.  The user therefore never sees partially
 * painted windows: no flicker.
 */
#include "wrld.h"

#define BAND_H 64
#define PLSZ   5120u                /* 80 bytes * BAND_H rows per plane */

static BYTE far *band;
static int band_y0;
static int composing;
int  g_readback;
int  g_ox, g_oy;
RECT g_clip;
IMAGE *g_tgt;
static RECT scr_clip;
static unsigned slo[16], shi[16];
static BYTE tmprow[648];

BYTE winpal[16][3] = {
    {0, 0, 0}, {0, 0, 128}, {0, 128, 0}, {0, 128, 128},
    {128, 0, 0}, {128, 0, 128}, {128, 128, 0}, {192, 192, 192},
    {128, 128, 128}, {0, 0, 255}, {0, 255, 0}, {0, 255, 255},
    {255, 0, 0}, {255, 0, 255}, {255, 255, 0}, {255, 255, 255}
};

#define OFS(x, y) ((unsigned)((y) - band_y0) * 80u + ((unsigned)(x) >> 3))

/* ------------------------------------------------------------ setup */
int g_init(void)
{
    union REGS r;
    int i;
    band = (BYTE far *)farmalloc(4L * PLSZ + 32L);
    if (!band) return 0;
    for (i = 0; i < 16; i++) {
        slo[i] = (i & 1) | ((i & 2) << 7);
        shi[i] = ((i >> 2) & 1) | ((i & 8) << 5);
    }
    r.x.ax = 0x0012;
    int86(0x10, &r, &r);
    for (i = 0; i < 16; i++) {
        r.x.ax = 0x1000; r.h.bl = i; r.h.bh = i;
        int86(0x10, &r, &r);
    }
    r.x.ax = 0x1001; r.h.bh = 0;
    int86(0x10, &r, &r);
    g_clip.l = g_clip.t = g_clip.r = g_clip.b = 0;
    g_tgt = NULL;
    return 1;
}

void g_done(void)
{
    union REGS r;
    r.x.ax = 0x0003;
    int86(0x10, &r, &r);
    if (band) farfree(band);
    band = NULL;
}

void g_setdac(int i, int r, int g, int b)
{
    outportb(0x3C8, i);
    outportb(0x3C9, r >> 2);
    outportb(0x3C9, g >> 2);
    outportb(0x3C9, b >> 2);
}

void g_setpal16(BYTE pal[16][3])
{
    int i;
    for (i = 0; i < 16; i++) g_setdac(i, pal[i][0], pal[i][1], pal[i][2]);
}

static void vsync(void)
{
    long t = 0;
    while ((inportb(0x3DA) & 8) && t < 200000L) t++;
    t = 0;
    while (!(inportb(0x3DA) & 8) && t < 200000L) t++;
}

void g_fadepal(BYTE from[16][3], BYTE to[16][3], int steps, int ms)
{
    int s, i, k;
    BYTE p[16][3];
    long t0;
    if (steps < 1) steps = 1;
    for (s = 0; s <= steps; s++) {
        t0 = tick_ms();
        for (i = 0; i < 16; i++)
            for (k = 0; k < 3; k++)
                p[i][k] = (BYTE)(from[i][k] + ((int)to[i][k] - (int)from[i][k]) * (long)s / steps);
        vsync();
        g_setpal16(p);
        if (ms > 0) delay(ms / steps);
        (void)t0;
    }
}

void g_vga_clear(int c)
{
    int p;
    for (p = 0; p < 4; p++) {
        outportb(0x3C4, 2); outportb(0x3C5, 1 << p);
        memset(MK_FP(0xA000, 0), (c >> p) & 1 ? 0xFF : 0, 38400u);
    }
    outportb(0x3C5, 0x0F);
}

void g_vga_row(int y, BYTE *idx, int x0, int n)
{
    static BYTE pl[4][80];
    int i, k, nb, c;
    unsigned lo, hi;
    nb = n >> 3;
    for (i = 0; i < nb; i++) {
        lo = hi = 0;
        for (k = 0; k < 8; k++) {
            c = idx[i * 8 + k] & 15;
            lo = (lo << 1) | slo[c];
            hi = (hi << 1) | shi[c];
        }
        pl[0][i] = lo; pl[1][i] = lo >> 8; pl[2][i] = hi; pl[3][i] = hi >> 8;
    }
    for (k = 0; k < 4; k++) {
        outportb(0x3C4, 2); outportb(0x3C5, 1 << k);
        memcpy(MK_FP(0xA000, (unsigned)y * 80u + (x0 >> 3)), pl[k], nb);
    }
    outportb(0x3C5, 0x0F);
}

/* ------------------------------------------------------------ state */
void g_save(GSTATE *s) { s->ox = g_ox; s->oy = g_oy; s->clip = g_clip; s->tgt = g_tgt; }
void g_restore(GSTATE *s) { g_ox = s->ox; g_oy = s->oy; g_clip = s->clip; g_tgt = s->tgt; }

void g_target(IMAGE *im)
{
    g_ox = g_oy = 0;
    g_tgt = im;
    if (im) { g_clip.l = 0; g_clip.t = 0; g_clip.r = im->w; g_clip.b = im->h; }
    else if (composing) g_clip = scr_clip;
    else { g_clip.l = g_clip.t = g_clip.r = g_clip.b = 0; }
}

void g_cliprel(int x, int y, int w, int h)
{
    RECT r;
    r_set(&r, x + g_ox, y + g_oy, w, h);
    r_inter(&g_clip, &g_clip, &r);
}

int g_visible(int x, int y, int w, int h)
{
    RECT r;
    r_set(&r, x + g_ox, y + g_oy, w, h);
    return r_inter(&r, &r, &g_clip);
}

/* ------------------------------------------------------------ screen primitives (clipped, screen coords) */
static void sp(int x, int y, int c)
{
    BYTE far *p = band + OFS(x, y);
    BYTE m = 0x80 >> (x & 7);
    if (c & 1) *p |= m; else *p &= ~m;
    p += PLSZ;
    if (c & 2) *p |= m; else *p &= ~m;
    p += PLSZ;
    if (c & 4) *p |= m; else *p &= ~m;
    p += PLSZ;
    if (c & 8) *p |= m; else *p &= ~m;
}

static int sg(int x, int y)
{
    BYTE far *p = band + OFS(x, y);
    BYTE m = 0x80 >> (x & 7);
    int c = 0;
    if (p[0] & m) c |= 1;
    if (p[PLSZ] & m) c |= 2;
    if (p[2 * PLSZ] & m) c |= 4;
    if (p[3 * PLSZ] & m) c |= 8;
    return c;
}

static void sx(int x, int y, int v)
{
    BYTE far *p = band + OFS(x, y);
    BYTE m = 0x80 >> (x & 7);
    if (v & 1) p[0] ^= m;
    if (v & 2) p[PLSZ] ^= m;
    if (v & 4) p[2 * PLSZ] ^= m;
    if (v & 8) p[3 * PLSZ] ^= m;
}

/* span x0..x1 inclusive: pattern bits set -> fg, clear -> bg */
static void pspan(int x0, int x1, int y, BYTE pat, int fg, int bg)
{
    BYTE far *p = band + OFS(x0, y);
    BYTE far *q;
    int b0 = x0 >> 3, b1 = x1 >> 3, n, pl;
    BYTE lm = 0xFF >> (x0 & 7), rm = (BYTE)(0xFF << (7 - (x1 & 7)));
    BYTE v;
    if (b0 == b1) lm &= rm;
    n = b1 - b0 - 1;
    for (pl = 0; pl < 4; pl++) {
        q = p + (unsigned)pl * PLSZ;
        v = (BYTE)((((fg >> pl) & 1) ? pat : 0) | (((bg >> pl) & 1) ? (BYTE)~pat : 0));
        q[0] = (q[0] & ~lm) | (v & lm);
        if (b0 != b1) {
            if (n > 0) memset(q + 1, v, n);
            q[n + 1] = (q[n + 1] & ~rm) | (v & rm);
        }
    }
}

static void xspan(int x0, int x1, int y, int v)
{
    BYTE far *p = band + OFS(x0, y);
    BYTE far *q;
    int b0 = x0 >> 3, b1 = x1 >> 3, n, pl, i;
    BYTE lm = 0xFF >> (x0 & 7), rm = (BYTE)(0xFF << (7 - (x1 & 7)));
    if (b0 == b1) lm &= rm;
    n = b1 - b0 - 1;
    for (pl = 0; pl < 4; pl++) {
        if (!((v >> pl) & 1)) continue;
        q = p + (unsigned)pl * PLSZ;
        q[0] ^= lm;
        if (b0 != b1) {
            for (i = 1; i <= n; i++) q[i] ^= 0xFF;
            q[n + 1] ^= rm;
        }
    }
}

static void put8(int x, int y, BYTE m, int c)
{
    BYTE far *p = band + OFS(x, y);
    int s = x & 7;
    BYTE m0 = m >> s, m1 = s ? (BYTE)(m << (8 - s)) : 0;
    if (c & 1) { p[0] |= m0; p[1] |= m1; } else { p[0] &= ~m0; p[1] &= ~m1; }
    p += PLSZ;
    if (c & 2) { p[0] |= m0; p[1] |= m1; } else { p[0] &= ~m0; p[1] &= ~m1; }
    p += PLSZ;
    if (c & 4) { p[0] |= m0; p[1] |= m1; } else { p[0] &= ~m0; p[1] &= ~m1; }
    p += PLSZ;
    if (c & 8) { p[0] |= m0; p[1] |= m1; } else { p[0] &= ~m0; p[1] &= ~m1; }
}

static void blit_row(int x, int y, BYTE far *s, int n)
{
    BYTE far *p;
    unsigned lo, hi;
    int k, c;
    while (n > 0 && (x & 7)) { if (*s != 255) sp(x, y, *s); x++; s++; n--; }
    p = band + OFS(x, y);
    while (n >= 8) {
        lo = hi = 0;
        for (k = 0; k < 8; k++) {
            c = s[k];
            if (c == 255) break;
            lo = (lo << 1) | slo[c & 15];
            hi = (hi << 1) | shi[c & 15];
        }
        if (k == 8) {
            p[0] = lo; p[PLSZ] = lo >> 8; p[2 * PLSZ] = hi; p[3 * PLSZ] = hi >> 8;
        } else {
            for (k = 0; k < 8; k++) if (s[k] != 255) sp(x + k, y, s[k]);
        }
        p++; x += 8; s += 8; n -= 8;
    }
    while (n > 0) { if (*s != 255) sp(x, y, *s); x++; s++; n--; }
}

/* ------------------------------------------------------------ compositor */
void g_compose(RECT *rin, void (*paint)(RECT *), void (*overlay)(RECT *))
{
    RECT r, b;
    int y, yy, p, xb, nb;
    if (!band) return;
    r = *rin;
    r.l &= ~7;
    r.r = (r.r + 7) & ~7;
    if (r.l < 0) r.l = 0;
    if (r.t < 0) r.t = 0;
    if (r.r > SCR_W) r.r = SCR_W;
    if (r.b > SCR_H) r.b = SCR_H;
    if (r_empty(&r)) return;
    xb = r.l >> 3;
    nb = (r.r - r.l) >> 3;
    for (y = r.t; y < r.b; y += BAND_H) {
        b = r;
        b.t = y;
        b.b = y + BAND_H;
        if (b.b > r.b) b.b = r.b;
        band_y0 = y;
        if (g_readback) {
            for (p = 0; p < 4; p++) {
                outportb(0x3CE, 4);
                outportb(0x3CF, p);
                for (yy = b.t; yy < b.b; yy++)
                    memcpy(band + (unsigned)p * PLSZ + OFS(r.l, yy),
                           MK_FP(0xA000, (unsigned)yy * 80u + xb), nb);
            }
            outportb(0x3CF, 0);
        }
        composing = 1;
        scr_clip = b;
        g_tgt = NULL; g_ox = g_oy = 0; g_clip = b;
        paint(&b);
        g_tgt = NULL; g_ox = g_oy = 0; g_clip = b;
        if (overlay) overlay(&b);
        composing = 0;
        for (p = 0; p < 4; p++) {
            outportb(0x3C4, 2);
            outportb(0x3C5, 1 << p);
            for (yy = b.t; yy < b.b; yy++)
                memcpy(MK_FP(0xA000, (unsigned)yy * 80u + xb),
                       band + (unsigned)p * PLSZ + OFS(r.l, yy), nb);
        }
        outportb(0x3C5, 0x0F);
    }
    g_tgt = NULL; g_ox = g_oy = 0;
    g_clip.l = g_clip.t = g_clip.r = g_clip.b = 0;
}

/* ------------------------------------------------------------ public primitives */
void g_pixel(int x, int y, int c)
{
    x += g_ox; y += g_oy;
    if (x < g_clip.l || x >= g_clip.r || y < g_clip.t || y >= g_clip.b || c == C_NONE) return;
    if (g_tgt) img_set(g_tgt, x, y, c); else sp(x, y, c);
}

int g_getpixel(int x, int y)
{
    x += g_ox; y += g_oy;
    if (x < g_clip.l || x >= g_clip.r || y < g_clip.t || y >= g_clip.b) return 0;
    if (g_tgt) return img_get(g_tgt, x, y);
    return sg(x, y);
}

static void fillrect(RECT *r, BYTE far *pat8, int fg, int bg, int mode)
{
    int x, y;
    BYTE pt;
    if (!r_inter(r, r, &g_clip)) return;
    for (y = r->t; y < r->b; y++) {
        pt = pat8 ? pat8[y & 7] : 0xFF;
        if (g_tgt) {
            for (x = r->l; x < r->r; x++) {
                if (mode) img_set(g_tgt, x, y, img_get(g_tgt, x, y) ^ fg);
                else img_set(g_tgt, x, y, (pt & (0x80 >> (x & 7))) ? fg : bg);
            }
        } else if (mode) xspan(r->l, r->r - 1, y, fg);
        else pspan(r->l, r->r - 1, y, pt, fg, bg);
    }
}

void g_fill(int x, int y, int w, int h, int c)
{
    RECT r;
    if (w <= 0 || h <= 0 || c == C_NONE) return;
    r_set(&r, x + g_ox, y + g_oy, w, h);
    fillrect(&r, NULL, c, c, 0);
}

void g_hline(int x, int y, int w, int c) { g_fill(x, y, w, 1, c); }
void g_vline(int x, int y, int h, int c) { g_fill(x, y, 1, h, c); }

void g_rect(int x, int y, int w, int h, int c)
{
    if (w <= 0 || h <= 0) return;
    g_fill(x, y, w, 1, c);
    g_fill(x, y + h - 1, w, 1, c);
    g_fill(x, y + 1, 1, h - 2, c);
    g_fill(x + w - 1, y + 1, 1, h - 2, c);
}

void g_pattern(int x, int y, int w, int h, const BYTE *pat8, int fg, int bg)
{
    RECT r;
    if (w <= 0 || h <= 0) return;
    r_set(&r, x + g_ox, y + g_oy, w, h);
    fillrect(&r, (BYTE far *)pat8, fg, bg, 0);
}

void g_dither(int x, int y, int w, int h, int c1, int c2)
{
    static BYTE chk[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};
    g_pattern(x, y, w, h, chk, c1, c2);
}

void g_invert(int x, int y, int w, int h)
{
    RECT r;
    if (w <= 0 || h <= 0) return;
    r_set(&r, x + g_ox, y + g_oy, w, h);
    fillrect(&r, NULL, 15, 15, 1);
}

static void xpix(int x, int y, int v)
{
    x += g_ox; y += g_oy;
    if (x < g_clip.l || x >= g_clip.r || y < g_clip.t || y >= g_clip.b) return;
    if (g_tgt) img_set(g_tgt, x, y, img_get(g_tgt, x, y) ^ v); else sx(x, y, v);
}

void g_xorframe(int x, int y, int w, int h, int t)
{
    int i, j;
    for (j = 0; j < t; j++) {
        for (i = x + j; i < x + w - j; i++) {
            if (((i + y + j) & 1) == 0) xpix(i, y + j, 15);
            if (((i + y + h - 1 - j) & 1) == 0) xpix(i, y + h - 1 - j, 15);
        }
        for (i = y + t; i < y + h - t; i++) {
            if (((x + j + i) & 1) == 0) xpix(x + j, i, 15);
            if (((x + w - 1 - j + i) & 1) == 0) xpix(x + w - 1 - j, i, 15);
        }
    }
}

void g_focusrect(int x, int y, int w, int h)
{
    int i;
    if (w <= 0 || h <= 0) return;
    for (i = 0; i < w; i += 2) { xpix(x + i, y, 15); xpix(x + i, y + h - 1, 15); }
    for (i = 2; i < h - 1; i += 2) { xpix(x, y + i, 15); xpix(x + w - 1, y + i, 15); }
}

void g_bevel(int x, int y, int w, int h, int raised, int depth)
{
    int i;
    if (raised) {
        g_hline(x, y, w - 1, SYSC(SC_BTNHIGHLIGHT));
        g_vline(x, y, h - 1, SYSC(SC_BTNHIGHLIGHT));
        for (i = 0; i < depth; i++) {
            g_hline(x + i, y + h - 1 - i, w - i, SYSC(SC_BTNSHADOW));
            g_vline(x + w - 1 - i, y + i, h - i, SYSC(SC_BTNSHADOW));
        }
    } else {
        for (i = 0; i < depth; i++) {
            g_hline(x, y + i, w - i, SYSC(SC_BTNSHADOW));
            g_vline(x + i, y, h - i, SYSC(SC_BTNSHADOW));
        }
    }
}

void g_button(int x, int y, int w, int h, int pressed)
{
    g_fill(x, y, w, h, SYSC(SC_BTNFACE));
    g_bevel(x, y, w, h, !pressed, pressed ? 1 : 2);
}

void g_bits(int x, int y, unsigned bits, int n, int c)
{
    int X = x + g_ox, Y = y + g_oy, i;
    if (Y < g_clip.t || Y >= g_clip.b || !bits) return;
    if (X >= g_clip.r || X + n <= g_clip.l) return;
    if (!g_tgt && X >= g_clip.l && X + n <= g_clip.r) {
        put8(X, Y, (BYTE)(bits >> 8), c);
        if (n > 8 && (bits & 0xFF)) put8(X + 8, Y, (BYTE)(bits & 0xFF), c);
        return;
    }
    for (i = 0; i < n; i++)
        if (bits & (0x8000u >> i)) g_pixel(x + i, y, c);
}

void g_rowpix(int x, int y, BYTE far *src, int n)
{
    int X = x + g_ox, Y = y + g_oy, i, sk;
    if (Y < g_clip.t || Y >= g_clip.b) return;
    sk = 0;
    if (X < g_clip.l) { sk = g_clip.l - X; X = g_clip.l; n -= sk; }
    if (X + n > g_clip.r) n = g_clip.r - X;
    if (n <= 0) return;
    if (g_tgt) {
        for (i = 0; i < n; i++) if (src[sk + i] != 255) img_set(g_tgt, X + i, Y, src[sk + i]);
    } else blit_row(X, Y, src + sk, n);
}

void g_imagepart(IMAGE *im, int sx0, int sy0, int w, int h, int dx, int dy)
{
    RECT r;
    int yy, xx, x0, n, i;
    BYTE far *srow;
    BYTE far *src;
    if (!im) return;
    if (sx0 < 0) { w += sx0; dx -= sx0; sx0 = 0; }
    if (sy0 < 0) { h += sy0; dy -= sy0; sy0 = 0; }
    if (sx0 + w > im->w) w = im->w - sx0;
    if (sy0 + h > im->h) h = im->h - sy0;
    if (w <= 0 || h <= 0) return;
    dx += g_ox; dy += g_oy;
    r_set(&r, dx, dy, w, h);
    if (!r_inter(&r, &r, &g_clip)) return;
    for (yy = r.t; yy < r.b; yy++) {
        srow = im->row[sy0 + (yy - dy)];
        x0 = sx0 + (r.l - dx);
        n = r.r - r.l;
        if (im->packed) {
            for (i = 0; i < n; i++) {
                xx = x0 + i;
                tmprow[i] = (xx & 1) ? (srow[xx >> 1] & 15) : (srow[xx >> 1] >> 4);
            }
            src = (BYTE far *)tmprow;
        } else src = srow + x0;
        if (g_tgt) {
            for (i = 0; i < n; i++) if (src[i] != 255) img_set(g_tgt, r.l + i, yy, src[i]);
        } else blit_row(r.l, yy, src, n);
    }
}

void g_image(IMAGE *im, int x, int y)
{
    if (im) g_imagepart(im, 0, 0, im->w, im->h, x, y);
}

void g_imagescaled(IMAGE *im, int x, int y, int w, int h)
{
    RECT r;
    int yy, xx, sy0, n;
    if (!im || w <= 0 || h <= 0) return;
    if (w == im->w && h == im->h) { g_image(im, x, y); return; }
    x += g_ox; y += g_oy;
    r_set(&r, x, y, w, h);
    if (!r_inter(&r, &r, &g_clip)) return;
    n = r.r - r.l;
    for (yy = r.t; yy < r.b; yy++) {
        sy0 = (int)((long)(yy - y) * im->h / h);
        for (xx = 0; xx < n; xx++)
            tmprow[xx] = img_get(im, (int)((long)(r.l + xx - x) * im->w / w), sy0);
        if (g_tgt) {
            for (xx = 0; xx < n; xx++) if (tmprow[xx] != 255) img_set(g_tgt, r.l + xx, yy, tmprow[xx]);
        } else blit_row(r.l, yy, (BYTE far *)tmprow, n);
    }
}

void g_imagegray(IMAGE *im, int x, int y)
{
    int i, j, c;
    if (!im) return;
    for (j = 0; j < im->h; j++)
        for (i = 0; i < im->w; i++) {
            c = img_get(im, i, j);
            if (c == 255) continue;
            g_pixel(x + i, y + j, (c == 15 || c == 7) ? 15 : 8);
        }
}

/* ------------------------------------------------------------ shapes */
void shape_line(int x0, int y0, int x1, int y1, void (*plot)(int, int))
{
    int dx = abs(x1 - x0), sx0 = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy0 = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    for (;;) {
        plot(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx0; }
        if (e2 <= dx) { err += dx; y0 += sy0; }
    }
}

void shape_ellipse(int x, int y, int w, int h, void (*plot)(int, int), void (*span)(int, int, int))
{
    long a, b, b1, dx, dy, err, e2;
    int x0 = x, y0 = y, x1 = x + w - 1, y1 = y + h - 1;
    if (w <= 0 || h <= 0) return;
    if (w == 1 || h == 1) {
        if (span) { for (y0 = y; y0 <= y1; y0++) span(x0, x1, y0); }
        else if (plot) { for (y0 = y; y0 <= y1; y0++) for (x0 = x; x0 <= x1; x0++) plot(x0, y0); }
        return;
    }
    a = x1 - x0; b = y1 - y0; b1 = b & 1;
    dx = 4 * (1 - a) * b * b;
    dy = 4 * (b1 + 1) * a * a;
    err = dx + dy + b1 * a * a;
    y0 += (int)((b + 1) / 2);
    y1 = y0 - (int)b1;
    a *= 8 * a;
    b1 = 8 * b * b;
    do {
        if (span) { span(x0, x1, y0); span(x0, x1, y1); }
        if (plot) { plot(x1, y0); plot(x0, y0); plot(x0, y1); plot(x1, y1); }
        e2 = 2 * err;
        if (e2 <= dy) { y0++; y1--; err += dy += a; }
        if (e2 >= dx || 2 * err > dy) { x0++; x1--; err += dx += b1; }
    } while (x0 <= x1);
    while (y0 - y1 < b) {
        if (span) { span(x0 - 1, x1 + 1, y0); span(x0 - 1, x1 + 1, y1); }
        if (plot) { plot(x0 - 1, y0); plot(x1 + 1, y0); plot(x0 - 1, y1); plot(x1 + 1, y1); }
        y0++; y1--;
    }
}

static int sh_c, sh_t;
static void sh_plot(int x, int y) { g_pixel(x, y, sh_c); }
static void sh_span(int x0, int x1, int y) { if (x1 >= x0) g_hline(x0, y, x1 - x0 + 1, sh_c); }
static void sh_thick(int x, int y) { g_fill(x - sh_t / 2, y - sh_t / 2, sh_t, sh_t, sh_c); }

void g_line(int x0, int y0, int x1, int y1, int c)
{
    if (y0 == y1) { if (x0 > x1) { int t = x0; x0 = x1; x1 = t; } g_hline(x0, y0, x1 - x0 + 1, c); return; }
    if (x0 == x1) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } g_vline(x0, y0, y1 - y0 + 1, c); return; }
    sh_c = c;
    shape_line(x0, y0, x1, y1, sh_plot);
}

void g_thickline(int x0, int y0, int x1, int y1, int c, int t)
{
    if (t <= 1) { g_line(x0, y0, x1, y1, c); return; }
    sh_c = c; sh_t = t;
    shape_line(x0, y0, x1, y1, sh_thick);
}

void g_ellipse(int x, int y, int w, int h, int c, int filled)
{
    sh_c = c;
    if (filled) shape_ellipse(x, y, w, h, NULL, sh_span);
    else shape_ellipse(x, y, w, h, sh_plot, NULL);
}

void g_polygon(int n, int *xy, int c, int filled)
{
    int i, j, y, ymin, ymax, k, xs[64], t, x0, y0, x1, y1;
    if (n < 2) return;
    if (filled && n >= 3) {
        ymin = ymax = xy[1];
        for (i = 1; i < n; i++) {
            if (xy[i * 2 + 1] < ymin) ymin = xy[i * 2 + 1];
            if (xy[i * 2 + 1] > ymax) ymax = xy[i * 2 + 1];
        }
        for (y = ymin; y <= ymax; y++) {
            k = 0;
            for (i = 0; i < n && k < 64; i++) {
                j = (i + 1) % n;
                x0 = xy[i * 2]; y0 = xy[i * 2 + 1]; x1 = xy[j * 2]; y1 = xy[j * 2 + 1];
                if (y0 == y1) continue;
                if (y0 > y1) { t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
                if (y < y0 || y >= y1) continue;
                xs[k++] = x0 + (int)((long)(y - y0) * (x1 - x0) / (y1 - y0));
            }
            for (i = 1; i < k; i++) {
                t = xs[i];
                for (j = i - 1; j >= 0 && xs[j] > t; j--) xs[j + 1] = xs[j];
                xs[j + 1] = t;
            }
            for (i = 0; i + 1 < k; i += 2) g_hline(xs[i], y, xs[i + 1] - xs[i] + 1, c);
        }
    }
    for (i = 0; i < n; i++) {
        j = (i + 1) % n;
        if (!filled && j == 0 && n == 2) break;
        g_line(xy[i * 2], xy[i * 2 + 1], xy[j * 2], xy[j * 2 + 1], c);
    }
}

void g_floodfill(int x, int y, int c)
{
    typedef struct { int x, y; } PT;
    PT far *st;
    int sp_ = 0, max = 8000, target, xl, xr, i, yy, d;
    IMAGE *im = g_tgt;
    if (!im) return;
    x += g_ox; y += g_oy;
    if (!r_in(&g_clip, x, y)) return;
    target = img_get(im, x, y);
    if (target == c) return;
    st = (PT far *)farmalloc((long)max * sizeof(PT));
    if (!st) return;
    st[sp_].x = x; st[sp_].y = y; sp_++;
    while (sp_ > 0) {
        sp_--;
        x = st[sp_].x; y = st[sp_].y;
        if (img_get(im, x, y) != target) continue;
        xl = x;
        while (xl - 1 >= g_clip.l && img_get(im, xl - 1, y) == target) xl--;
        xr = x;
        while (xr + 1 < g_clip.r && img_get(im, xr + 1, y) == target) xr++;
        for (i = xl; i <= xr; i++) img_set(im, i, y, c);
        for (d = -1; d <= 1; d += 2) {
            yy = y + d;
            if (yy < g_clip.t || yy >= g_clip.b) continue;
            for (i = xl; i <= xr; i++) {
                if (img_get(im, i, yy) == target && (i == xl || img_get(im, i - 1, yy) != target)) {
                    if (sp_ < max) { st[sp_].x = i; st[sp_].y = yy; sp_++; }
                }
            }
        }
    }
    farfree(st);
}

/* ------------------------------------------------------------ screenshot of the real VGA memory */
int g_screenshot(const char *path)
{
    FILE *f;
    static BYTE pl[4][80];
    static BYTE row[320];
    BYTE pal[16][3];
    long size = 14 + 40 + 64 + 320L * 480;
    int y, x, p, c, i;
    f = fopen(path, "wb");
    if (!f) return 0;
    for (i = 0; i < 16; i++) {
        outportb(0x3C7, i);
        pal[i][0] = inportb(0x3C9) * 255 / 63;
        pal[i][1] = inportb(0x3C9) * 255 / 63;
        pal[i][2] = inportb(0x3C9) * 255 / 63;
    }
    fputc('B', f); fputc('M', f);
    fwrite(&size, 4, 1, f);
    x = 0; fwrite(&x, 2, 1, f); fwrite(&x, 2, 1, f);
    size = 14 + 40 + 64; fwrite(&size, 4, 1, f);
    size = 40; fwrite(&size, 4, 1, f);
    size = 640; fwrite(&size, 4, 1, f);
    size = 480; fwrite(&size, 4, 1, f);
    x = 1; fwrite(&x, 2, 1, f);
    x = 4; fwrite(&x, 2, 1, f);
    size = 0; fwrite(&size, 4, 1, f);
    size = 320L * 480; fwrite(&size, 4, 1, f);
    size = 2835; fwrite(&size, 4, 1, f); fwrite(&size, 4, 1, f);
    size = 16; fwrite(&size, 4, 1, f); fwrite(&size, 4, 1, f);
    for (i = 0; i < 16; i++) { fputc(pal[i][2], f); fputc(pal[i][1], f); fputc(pal[i][0], f); fputc(0, f); }
    for (y = 479; y >= 0; y--) {
        for (p = 0; p < 4; p++) {
            outportb(0x3CE, 4); outportb(0x3CF, p);
            memcpy(pl[p], MK_FP(0xA000, (unsigned)y * 80u), 80);
        }
        for (x = 0; x < 640; x++) {
            c = 0;
            for (p = 0; p < 4; p++) if (pl[p][x >> 3] & (0x80 >> (x & 7))) c |= 1 << p;
            if (x & 1) row[x >> 1] |= c; else row[x >> 1] = c << 4;
        }
        fwrite(row, 320, 1, f);
    }
    outportb(0x3CE, 4); outportb(0x3CF, 0);
    fclose(f);
    return 1;
}

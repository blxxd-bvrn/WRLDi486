/*
 * PAINT2.C - Paint: drawing engine.
 * Every shape is plotted in canvas coordinates through pnt_fill(), which
 * either draws into the current g_target image (the canvas) or onto the
 * screen view with the current zoom.  The rubber-band preview and the
 * final result are therefore pixel-identical.
 */
#include "wrld.h"

#define SK_RECT  0
#define SK_ELL   1
#define SK_ROUND 2

static int pmode;                   /* 0 = g_target image, 1 = zoomed screen view */
static int pz = 1, pox, poy, pvx, pvy;
static int pc, plw;
static int *rl, *rr, rbase, rn;
static int el[40], er[40];

void pnt_pen_canvas(void) { pmode = 0; }

void pnt_pen_view(int z, int ox, int oy, int vx, int vy)
{
    pmode = 1; pz = z < 1 ? 1 : z; pox = ox; poy = oy; pvx = vx; pvy = vy;
}

void pnt_fill(int x, int y, int w, int h, int c)
{
    if (w <= 0 || h <= 0) return;
    if (!pmode) g_fill(x, y, w, h, c);
    else g_fill(pvx + (x - pox) * pz, pvy + (y - poy) * pz, w * pz, h * pz, c);
}

static void span(int x0, int x1, int y, int c)
{
    if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
    pnt_fill(x0, y, x1 - x0 + 1, 1, c);
}

static void stamp(int x, int y) { pnt_fill(x - plw / 2, y - plw / 2, plw, plw, pc); }
static void plot1(int x, int y) { pnt_fill(x, y, 1, 1, pc); }

void pnt_line(int x0, int y0, int x1, int y1, int lw, int c)
{
    pc = c; plw = lw < 1 ? 1 : lw;
    if (y0 == y1) { if (x0 > x1) { int t = x0; x0 = x1; x1 = t; } pnt_fill(x0 - plw / 2, y0 - plw / 2, x1 - x0 + plw, plw, c); return; }
    if (x0 == x1) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } pnt_fill(x0 - plw / 2, y0 - plw / 2, plw, y1 - y0 + plw, c); return; }
    shape_line(x0, y0, x1, y1, stamp);
}

/* ------------------------------------------------------------ row extents of the closed shapes */
static void col_span(int x0, int x1, int y)
{
    int j = y - rbase;
    if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
    if (j < 0 || j >= rn) return;
    if (x0 < rl[j]) rl[j] = x0;
    if (x1 > rr[j]) rr[j] = x1;
}

static int round_rad(int w, int h)
{
    int m = w < h ? w : h, r = m / 4;
    if (r > 12) r = 12;
    return r;
}

static void rows(int kind, int x, int y, int w, int h, int rad, int *L, int *R)
{
    int j, jj, d;
    if (kind == SK_ROUND && rad < 2) kind = SK_RECT;
    if (kind == SK_RECT) { for (j = 0; j < h; j++) { L[j] = x; R[j] = x + w - 1; } return; }
    if (kind == SK_ELL) {
        for (j = 0; j < h; j++) { L[j] = 32767; R[j] = -32767; }
        rl = L; rr = R; rbase = y; rn = h;
        shape_ellipse(x, y, w, h, NULL, col_span);
        return;
    }
    d = 2 * rad;
    if (d > 40) d = 40;
    rad = d / 2;
    for (j = 0; j < d; j++) { el[j] = 32767; er[j] = -32767; }
    rl = el; rr = er; rbase = 0; rn = d;
    shape_ellipse(0, 0, d, d, NULL, col_span);
    for (j = 0; j < h; j++) {
        if (j < rad) jj = j;
        else if (j >= h - rad) jj = j - (h - d);
        else { L[j] = x; R[j] = x + w - 1; continue; }
        if (jj < 0 || jj >= d || el[jj] > er[jj]) { L[j] = x; R[j] = x + w - 1; continue; }
        L[j] = x + el[jj];
        R[j] = x + w - d + er[jj];
    }
}

/* closed shape from corner (x0,y0) to (x1,y1) inclusive; lc = outline colour, fc = fill colour or -1 */
void pnt_shape(int kind, int x0, int y0, int x1, int y1, int lw, int lc, int fc)
{
    int x, y, w, h, j, iw, ih, rad, *L, *R, *IL, *IR, inner;
    if (x0 > x1) { j = x0; x0 = x1; x1 = j; }
    if (y0 > y1) { j = y0; y0 = y1; y1 = j; }
    x = x0; y = y0; w = x1 - x0 + 1; h = y1 - y0 + 1;
    if (lw < 1) lw = 1;
    if (kind == SK_RECT) {
        if (fc >= 0) pnt_fill(x, y, w, h, fc);
        if (2 * lw >= w || 2 * lw >= h) { pnt_fill(x, y, w, h, lc); return; }
        pnt_fill(x, y, w, lw, lc);
        pnt_fill(x, y + h - lw, w, lw, lc);
        pnt_fill(x, y + lw, lw, h - 2 * lw, lc);
        pnt_fill(x + w - lw, y + lw, lw, h - 2 * lw, lc);
        return;
    }
    if (kind == SK_ELL && lw == 1 && fc < 0) {
        pc = lc;
        shape_ellipse(x, y, w, h, plot1, NULL);
        return;
    }
    L = (int *)malloc(h * 4 * sizeof(int));
    if (!L) return;
    R = L + h; IL = R + h; IR = IL + h;
    rad = round_rad(w, h);
    rows(kind, x, y, w, h, rad, L, R);
    if (fc >= 0)
        for (j = 0; j < h; j++) if (L[j] <= R[j]) span(L[j], R[j], y + j, fc);
    if (kind == SK_ELL && lw == 1) {
        pc = lc;
        shape_ellipse(x, y, w, h, plot1, NULL);
        free(L);
        return;
    }
    iw = w - 2 * lw; ih = h - 2 * lw;
    inner = iw > 0 && ih > 0;
    if (inner) rows(kind, x + lw, y + lw, iw, ih, rad - lw, IL, IR);
    for (j = 0; j < h; j++) {
        if (L[j] > R[j]) continue;
        if (inner && j >= lw && j < h - lw && IL[j - lw] <= IR[j - lw]) {
            int a = IL[j - lw], b = IR[j - lw];
            if (a > L[j]) span(L[j], a - 1, y + j, lc);
            if (b < R[j]) span(b + 1, R[j], y + j, lc);
        } else span(L[j], R[j], y + j, lc);
    }
    free(L);
}

/* polygon / polyline through n points (xy pairs) */
void pnt_poly(int n, int *xy, int closed, int lw, int lc, int fc)
{
    int i, j, y, ymin, ymax, k, xs[66], t, x0, y0, x1, y1;
    if (n < 1) return;
    if (fc >= 0 && n >= 3) {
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
            for (i = 0; i + 1 < k; i += 2) span(xs[i], xs[i + 1], y, fc);
        }
    }
    if (n == 1) { pnt_line(xy[0], xy[1], xy[0], xy[1], lw, lc); return; }
    for (i = 0; i + 1 < n; i++) pnt_line(xy[i * 2], xy[i * 2 + 1], xy[i * 2 + 2], xy[i * 2 + 3], lw, lc);
    if (closed && n > 2) pnt_line(xy[n * 2 - 2], xy[n * 2 - 1], xy[0], xy[1], lw, lc);
}

/* cubic Bezier through p[0..7] = P0, P1, P2, P3 */
void pnt_bezier(int *p, int lw, int c)
{
    int i, px = p[0], py = p[1], nx, ny;
    long u, t, a, b, cc, d, den = 32L * 32L * 32L;
    for (i = 1; i <= 32; i++) {
        t = i; u = 32 - i;
        a = u * u * u; b = 3 * u * u * t; cc = 3 * u * t * t; d = t * t * t;
        /* offset keeps the sums positive so the rounding is symmetric */
        nx = (int)((a * (p[0] + 4096L) + b * (p[2] + 4096L) + cc * (p[4] + 4096L) + d * (p[6] + 4096L) + den / 2) / den) - 4096;
        ny = (int)((a * (p[1] + 4096L) + b * (p[3] + 4096L) + cc * (p[5] + 4096L) + d * (p[7] + 4096L) + den / 2) / den) - 4096;
        if (nx != px || ny != py || i == 32) pnt_line(px, py, nx, ny, lw, c);
        px = nx; py = ny;
    }
}

/* image with its top-left corner at canvas (cx,cy); C_NONE pixels are transparent */
void pnt_image(IMAGE *im, int cx, int cy)
{
    int cl, cr, ct, cb, i0, i1, j0, j1, i, j, c, run;
    if (!im) return;
    if (!pmode) { g_image(im, cx, cy); return; }
    if (pz == 1) { g_image(im, pvx + cx - pox, pvy + cy - poy); return; }
    cl = g_clip.l - g_ox; cr = g_clip.r - g_ox; ct = g_clip.t - g_oy; cb = g_clip.b - g_oy;
    /* screen x of image pixel i = pvx + (cx + i - pox) * pz */
    i0 = 0; i1 = im->w;
    j0 = 0; j1 = im->h;
    while (i0 < i1 && pvx + (cx + i0 - pox + 1) * pz <= cl) i0++;
    while (i1 > i0 && pvx + (cx + i1 - 1 - pox) * pz >= cr) i1--;
    while (j0 < j1 && pvy + (cy + j0 - poy + 1) * pz <= ct) j0++;
    while (j1 > j0 && pvy + (cy + j1 - 1 - poy) * pz >= cb) j1--;
    for (j = j0; j < j1; j++) {
        i = i0;
        while (i < i1) {
            c = img_get(im, i, j);
            run = 1;
            while (i + run < i1 && img_get(im, i + run, j) == c) run++;
            if (c != C_NONE) pnt_fill(cx + i, cy + j, run, 1, c);
            i += run;
        }
    }
}

/* the visible part of the canvas inside the view (vw x vh screen pixels at pvx,pvy) */
void pnt_canvas(IMAGE *cv, BYTE far *buf, int vw, int vh, int grid)
{
    int x0, x1, y0, y1, ex, ey, px, py, sx, k, n, r, sy, gc = C_GRAY;
    int cl = g_clip.l - g_ox, cr = g_clip.r - g_ox, ct = g_clip.t - g_oy, cb = g_clip.b - g_oy;
    BYTE c;
    if (!cv) return;
    if (pz == 1) { g_imagepart(cv, pox, poy, vw, vh, pvx, pvy); return; }
    ex = pvx + (cv->w - pox) * pz;           /* end of the image on screen */
    ey = pvy + (cv->h - poy) * pz;
    x0 = pvx; x1 = pvx + vw; y0 = pvy; y1 = pvy + vh;
    if (x1 > ex) x1 = ex;
    if (y1 > ey) y1 = ey;
    if (x0 < cl) x0 = cl;
    if (x1 > cr) x1 = cr;
    if (y0 < ct) y0 = ct;
    if (y1 > cb) y1 = cb;
    if (x0 >= x1 || y0 >= y1) return;
    n = x1 - x0;
    if (n > 640) n = 640;
    py = -1;
    for (sy = y0; sy < y1; sy++) {
        r = (sy - pvy) % pz;
        if (grid && r == pz - 1) { g_hline(x0, sy, n, gc); continue; }
        if ((sy - pvy) / pz + poy != py || sy == y0) {
            py = (sy - pvy) / pz + poy;
            px = (x0 - pvx) / pz + pox;
            k = (x0 - pvx) % pz;
            c = (BYTE)img_get(cv, px, py);
            for (sx = 0; sx < n; sx++) {
                buf[sx] = (grid && k == pz - 1) ? (BYTE)gc : c;
                if (++k == pz) { k = 0; px++; c = (BYTE)img_get(cv, px, py); }
            }
        }
        g_rowpix(x0, sy, buf, n);
    }
}

/* GFX.C - palette, 64x64 drawing canvas and procedural wall textures */
#include "WOLF.H"
#include <math.h>

byte far *cv;
static byte far *cv2;
byte far *tex[NUMTEX];
sprite_t sprites[NUMSPRITES];

static byte rampbase[15][3] = {
    {255, 255, 255}, {230, 30, 30},  {160, 96, 44},  {236, 176, 136},
    {252, 204, 40},  {40, 170, 40},  {150, 118, 64}, {40, 56, 220},
    {0, 160, 160},   {150, 60, 170}, {90, 110, 150}, {150, 0, 0},
    {140, 150, 165}, {176, 72, 40},  {255, 140, 0}
};
static byte greyvals[16] = { 0, 16, 32, 56, 68, 84, 98, 112, 128, 144, 160, 176, 192, 212, 232, 252 };
static byte miscpal[16][3] = {
    {0, 64, 64},    {136, 0, 0},    {96, 0, 0},     {200, 48, 48},
    {52, 0, 0},     {0, 0, 148},    {64, 64, 212},  {0, 0, 72},
    {176, 176, 176},{255, 255, 255},{150, 40, 40},  {252, 236, 84},
    {0, 64, 64},    {0, 40, 40},    {0, 0, 0},      {255, 0, 255}
};

void BuildPalette(void)
{
    int r, l, k, c, nl;
    long v;
    for (r = 0; r < 15; r++) {
        for (l = 0; l < 16; l++) {
            for (k = 0; k < 3; k++) {
                if (r == 0) c = greyvals[l];
                else {
                    if (l <= 11) v = (long)rampbase[r][k] * (l + 1) / 12;
                    else v = rampbase[r][k] + (long)(255 - rampbase[r][k]) * (l - 11) / 6;
                    c = (int)v;
                }
                if (c > 255) c = 255;
                basepal[(r * 16 + l) * 3 + k] = (byte)(c >> 2);
            }
            nl = ((l + 1) * 3 + 2) / 4 - 1;
            if (nl < 0) nl = 0;
            shade[r * 16 + l] = (byte)(r * 16 + nl);
        }
    }
    for (l = 0; l < 16; l++) {
        for (k = 0; k < 3; k++) basepal[(240 + l) * 3 + k] = (byte)(miscpal[l][k] >> 2);
        shade[240 + l] = (byte)(240 + l);
    }
    if (!cv) {
        cv = (byte far *)FarAlloc(4096L);
        cv2 = (byte far *)FarAlloc(4096L);
    }
}

/* ------------------------------------------------------------------ */
byte Lev(byte c, int d)
{
    int l;
    if (c >= 240) return c;
    l = (c & 15) + d;
    if (l < 0) l = 0;
    if (l > 15) l = 15;
    return (byte)((c & 0xF0) | l);
}

void CClear(byte c) { memset(cv, c, 4096); }

void CPix(int x, int y, byte c)
{
    if ((unsigned)x < 64 && (unsigned)y < 64) cv[(y << 6) + x] = c;
}

byte CGet(int x, int y)
{
    if ((unsigned)x < 64 && (unsigned)y < 64) return cv[(y << 6) + x];
    return TRANSP;
}

void CRect(int x0, int y0, int x1, int y1, byte c)
{
    int x, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 63) x1 = 63;
    if (y1 > 63) y1 = 63;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) cv[(y << 6) + x] = c;
}

void CEllipse(int cx, int cy, int rx, int ry, byte c)
{
    int x, y;
    long rr, ax, ay;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    rr = (long)rx * rx * ry * ry;
    for (y = -ry; y <= ry; y++) {
        ay = (long)y * y * rx * rx;
        for (x = -rx; x <= rx; x++) {
            ax = (long)x * x * ry * ry;
            if (ax + ay <= rr + (rr >> 3)) CPix(cx + x, cy + y, c);
        }
    }
}

void CLine(int x0, int y0, int x1, int y1, byte c)
{
    int dx, dy, sx, sy, err, e2;
    dx = abs(x1 - x0); dy = -abs(y1 - y0);
    sx = x0 < x1 ? 1 : -1; sy = y0 < y1 ? 1 : -1;
    err = dx + dy;
    for (;;) {
        CPix(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void CThick(int x0, int y0, int x1, int y1, int r, byte c)
{
    int i, n, x, y;
    n = abs(x1 - x0);
    if (abs(y1 - y0) > n) n = abs(y1 - y0);
    if (n == 0) n = 1;
    for (i = 0; i <= n; i++) {
        x = x0 + (x1 - x0) * i / n;
        y = y0 + (y1 - y0) * i / n;
        if (r <= 0) CPix(x, y, c);
        else CEllipse(x, y, r, r, c);
    }
}

void CQuad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, byte c)
{
    int xs[4], ys[4];
    int y, i, j, miny, maxy, lx, rx, xa;
    xs[0] = x0; ys[0] = y0; xs[1] = x1; ys[1] = y1;
    xs[2] = x2; ys[2] = y2; xs[3] = x3; ys[3] = y3;
    miny = maxy = y0;
    for (i = 1; i < 4; i++) {
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    for (y = miny; y <= maxy; y++) {
        lx = 999; rx = -999;
        for (i = 0; i < 4; i++) {
            j = (i + 1) & 3;
            if ((ys[i] <= y && ys[j] >= y) || (ys[j] <= y && ys[i] >= y)) {
                if (ys[i] == ys[j]) {
                    if (xs[i] < lx) lx = xs[i];
                    if (xs[j] < lx) lx = xs[j];
                    if (xs[i] > rx) rx = xs[i];
                    if (xs[j] > rx) rx = xs[j];
                } else {
                    xa = xs[i] + (int)((long)(xs[j] - xs[i]) * (y - ys[i]) / (ys[j] - ys[i]));
                    if (xa < lx) lx = xa;
                    if (xa > rx) rx = xa;
                }
            }
        }
        for (xa = lx; xa <= rx; xa++) CPix(xa, y, c);
    }
}

void CShade(void)
{
    int x, y, a, b;
    byte c;
    memcpy(cv2, cv, 4096);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            c = cv2[(y << 6) + x];
            if (c == TRANSP) continue;
            a = (y == 0 || cv2[((y - 1) << 6) + x] == TRANSP) ||
                (x == 0 || cv2[(y << 6) + x - 1] == TRANSP);
            b = (y == 63 || cv2[((y + 1) << 6) + x] == TRANSP) ||
                (x == 63 || cv2[(y << 6) + x + 1] == TRANSP);
            if (a && !b) cv[(y << 6) + x] = Lev(c, 2);
            else if (b && !a) cv[(y << 6) + x] = Lev(c, -2);
        }
}

void COutline(byte c)
{
    int x, y;
    memcpy(cv2, cv, 4096);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            if (cv2[(y << 6) + x] != TRANSP) continue;
            if ((x > 0 && cv2[(y << 6) + x - 1] != TRANSP) ||
                (x < 63 && cv2[(y << 6) + x + 1] != TRANSP) ||
                (y > 0 && cv2[((y - 1) << 6) + x] != TRANSP) ||
                (y < 63 && cv2[((y + 1) << 6) + x] != TRANSP))
                cv[(y << 6) + x] = c;
        }
}

void CNoise(int x0, int y0, int x1, int y1, int amt)
{
    int x, y, r;
    byte c;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            c = CGet(x, y);
            if (c == TRANSP) continue;
            r = Rnd();
            if (r < amt) CPix(x, y, Lev(c, -1));
            else if (r > 255 - amt) CPix(x, y, Lev(c, 1));
        }
}

void CToSprite(int idx)
{
    int x, y, x0 = 64, y0 = 64, x1 = -1, y1 = -1, w, h;
    sprite_t *s;
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++)
            if (cv[(y << 6) + x] != TRANSP) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) { x0 = y0 = 0; x1 = y1 = 0; }
    w = x1 - x0 + 1;
    h = y1 - y0 + 1;
    s = &sprites[idx];
    s->x0 = (byte)x0; s->y0 = (byte)y0; s->w = (byte)w; s->h = (byte)h;
    s->data = (byte far *)FarAlloc((long)w * h);
    for (x = 0; x < w; x++)
        for (y = 0; y < h; y++)
            s->data[x * h + y] = cv[((y0 + y) << 6) + x0 + x];
}

static void CToTex(int n)
{
    int x, y;
    byte far *t;
    if (!tex[n]) tex[n] = (byte far *)FarAlloc(4096L);
    t = tex[n];
    for (x = 0; x < 64; x++)
        for (y = 0; y < 64; y++) t[(x << 6) + y] = cv[(y << 6) + x];
}

/* ------------------------------------------------------------------ */
static void StoneWall(int ramp, int lo, int hi, word seed, int rows, int minw, int maxw, byte mortar)
{
    int r, y0, y1, x0, cov, w, x, y, xx, lvl, l, q;
    SeedRnd(seed);
    CClear(mortar);
    y0 = 0;
    for (r = 0; r < rows; r++) {
        y1 = (r + 1) * 64 / rows;
        x0 = Rnd() & 63;
        cov = 0;
        while (cov < 64) {
            w = minw + Rnd() % (maxw - minw + 1);
            if (cov + w > 64 - minw / 2) w = 64 - cov;
            lvl = lo + Rnd() % (hi - lo + 1);
            for (x = 0; x < w - 1; x++) {
                xx = (x0 + cov + x) & 63;
                for (y = y0; y < y1 - 1; y++) {
                    l = lvl;
                    if (y == y0) l += 2;
                    else if (y == y1 - 2) l -= 2;
                    if (x == 0) l += 1;
                    else if (x == w - 2) l -= 1;
                    q = Rnd();
                    if (q < 40) l--;
                    else if (q > 225) l++;
                    if (q < 4) l -= 2;
                    if (l < 1) l = 1;
                    if (l > 15) l = 15;
                    cv[(y << 6) + xx] = CL(ramp, l);
                }
            }
            cov += w;
        }
        y0 = y1;
    }
}

static void Bricks(void)
{
    int r, x, y, l, base, off, bx;
    SeedRnd(311);
    CClear(CL(R_GREY, 6));
    for (r = 0; r < 8; r++) {
        off = (r & 1) ? 8 : 0;
        for (bx = 0; bx < 4; bx++) {
            base = 7 + Rnd() % 3;
            for (x = 0; x < 15; x++)
                for (y = r * 8; y < r * 8 + 7; y++) {
                    l = base;
                    if (y == r * 8) l++;
                    if (y == r * 8 + 6) l -= 2;
                    if (x == 14) l--;
                    if (Rnd() < 50) l--;
                    if (Rnd() > 230) l++;
                    cv[(y << 6) + ((bx * 16 + off + x) & 63)] = CL(R_BRICK, l);
                }
        }
    }
}

static void Wood(void)
{
    int x, y, l, p, g;
    SeedRnd(99);
    for (x = 0; x < 64; x++) {
        p = x / 8;
        g = (Rnd() % 3) - 1;
        for (y = 0; y < 64; y++) {
            l = 7 + (p & 1) + g;
            if (((y + x * 5 + p * 13) % 23) == 0) l--;
            if ((x & 7) == 0) l -= 2;
            if ((x & 7) == 1) l++;
            if (Rnd() < 30) l--;
            cv[(y << 6) + x] = CL(R_WOOD, l);
        }
    }
    /* recessed panels */
    for (p = 0; p < 2; p++) {
        int px0 = 5 + p * 30, px1 = 28 + p * 30;
        for (y = 5; y <= 58; y++)
            for (x = px0; x <= px1; x++) {
                byte c = cv[(y << 6) + x];
                if (y == 5 || x == px0) c = Lev(c, -3);
                else if (y == 58 || x == px1) c = Lev(c, 2);
                else if (y == 6 || x == px0 + 1) c = Lev(c, -1);
                else c = Lev(c, 1);
                cv[(y << 6) + x] = c;
            }
    }
    for (x = 0; x < 64; x++) {
        cv[x] = CL(R_WOOD, 4);
        cv[(63 << 6) + x] = CL(R_WOOD, 3);
    }
}

static void Steel(int ramp, int base)
{
    int x, y, l;
    SeedRnd(55);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            l = base;
            if ((x & 31) == 0 || (y & 31) == 0) l = base - 4;
            else if ((x & 31) == 1 || (y & 31) == 1) l = base + 2;
            else if ((x & 31) == 31 || (y & 31) == 31) l = base - 2;
            if (Rnd() < 25) l--;
            if (((x & 31) == 4 || (x & 31) == 27) && ((y & 31) == 4 || (y & 31) == 27)) l = base + 4;
            if (((x & 31) == 5 || (x & 31) == 28) && ((y & 31) == 5 || (y & 31) == 28)) l = base - 3;
            cv[(y << 6) + x] = CL(ramp, l);
        }
}

static void ElevWall(void)
{
    int x, y, l;
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            l = 8;
            if ((x & 7) == 0) l = 11;
            else if ((x & 7) == 1) l = 10;
            else if ((x & 7) == 7) l = 5;
            else if ((x & 7) == 6) l = 6;
            if (y < 3 || y > 60) l = 4;
            if (y == 3 || y == 30) l = 11;
            if (y == 31 || y == 32) l = 5;
            cv[(y << 6) + x] = CL(R_STEEL, l);
        }
}

static void SwitchPanel(int on)
{
    int x, y;
    ElevWall();
    for (y = 14; y <= 49; y++)
        for (x = 18; x <= 45; x++) {
            byte c = CL(R_STEEL, 5);
            if (y == 14 || x == 18) c = CL(R_STEEL, 10);
            if (y == 49 || x == 45) c = CL(R_STEEL, 2);
            cv[(y << 6) + x] = c;
        }
    CRect(28, 22, 35, 41, CL(R_GREY, 1));
    CRect(29, 23, 34, 40, CL(R_GREY, 2));
    if (on) {
        CThick(31, 32, 31, 18, 1, CL(R_STEEL, 12));
        CEllipse(31, 17, 3, 3, CL(R_GREEN, 11));
        CPix(30, 16, CL(R_GREEN, 15));
        CRect(22, 44, 25, 46, CL(R_GREEN, 13));
    } else {
        CThick(31, 32, 31, 45, 1, CL(R_STEEL, 12));
        CEllipse(31, 46, 3, 3, CL(R_RED, 10));
        CPix(30, 45, CL(R_RED, 14));
        CRect(22, 17, 25, 19, CL(R_RED, 11));
    }
}

static void Door(int lock)
{
    int x, y, l;
    SeedRnd(17);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            l = 9;
            if ((y & 7) == 0) l = 12;
            else if ((y & 7) == 7) l = 6;
            if (x < 2 || y < 2) l = 12;
            if (x > 61 || y > 61) l = 4;
            if (Rnd() < 20) l--;
            cv[(y << 6) + x] = CL(R_STEEL, l);
        }
    /* central raised plate */
    for (y = 10; y <= 54; y++)
        for (x = 14; x <= 49; x++) {
            l = 10;
            if (y == 10 || x == 14) l = 13;
            if (y == 54 || x == 49) l = 5;
            cv[(y << 6) + x] = CL(R_STEEL, l);
        }
    CRect(22, 15, 41, 21, CL(R_GREY, 2));
    CRect(23, 16, 40, 20, CL(R_TEAL, 3));
    /* handle */
    CRect(53, 28, 56, 38, CL(R_GREY, 3));
    CRect(54, 29, 55, 37, CL(R_STEEL, 13));
    if (lock) {
        CEllipse(32, 34, 6, 6, CL(R_GOLD, 9));
        CEllipse(32, 34, 5, 5, CL(R_GOLD, 12));
        CEllipse(32, 32, 1, 1, CL(R_GREY, 0));
        CRect(32, 33, 32, 37, CL(R_GREY, 0));
    }
}

static void DoorSide(void)
{
    int x, y, l;
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            l = 7;
            if (x >= 24 && x <= 39) l = 9;
            if (x == 24) l = 12;
            if (x == 39) l = 4;
            if (x == 0 || x == 63) l = 4;
            if ((y & 15) == 0 && (x < 24 || x > 39)) l = 10;
            if ((y & 15) == 1 && (x < 24 || x > 39)) l = 5;
            cv[(y << 6) + x] = CL(R_STEEL, l);
        }
}

static void ElevDoor(void)
{
    int x, y, l;
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            l = 9;
            if ((x % 12) == 0) l = 12;
            if ((x % 12) == 11) l = 5;
            if (x == 31) l = 2;
            if (x == 32) l = 3;
            if (y < 2) l = 12;
            if (y > 61) l = 4;
            cv[(y << 6) + x] = CL(R_STEEL, l);
        }
    CRect(26, 6, 37, 12, CL(R_GREY, 1));
    CLine(29, 11, 31, 7, CL(R_GOLD, 12));
    CLine(31, 7, 33, 11, CL(R_GOLD, 12));
    CLine(34, 7, 36, 11, CL(R_RED, 11));
}

static void Banner(void)
{
    int x, y, l;
    StoneWall(R_GREY, 8, 11, 1001, 5, 12, 26, CL(R_GREY, 3));
    for (y = 4; y <= 60; y++)
        for (x = 19; x <= 44; x++) {
            int bot = 52 + (x < 32 ? (x - 19) / 2 : (44 - x) / 2);
            if (y > bot) continue;
            l = 9;
            if (((x - 19) % 6) == 0) l = 7;
            if (((x - 19) % 6) == 3) l = 10;
            if (x == 19 || x == 44) l = 6;
            cv[(y << 6) + x] = CL(R_RED, l);
        }
    CRect(14, 3, 49, 4, CL(R_GOLD, 10));
    CRect(13, 2, 14, 5, CL(R_GOLD, 13));
    CRect(49, 2, 50, 5, CL(R_GOLD, 13));
    CRect(19, 9, 44, 10, CL(R_GOLD, 9));
    CRect(19, 46, 44, 47, CL(R_GOLD, 9));
    CEllipse(32, 27, 9, 9, CL(R_GOLD, 10));
    CEllipse(32, 27, 7, 7, CL(R_GREY, 1));
    CLine(27, 23, 29, 31, CL(R_GOLD, 13));
    CLine(29, 31, 32, 25, CL(R_GOLD, 13));
    CLine(32, 25, 35, 31, CL(R_GOLD, 13));
    CLine(35, 31, 37, 23, CL(R_GOLD, 13));
}

static void Portrait(int ox, int oy)
{
    int x, y;
    for (y = oy; y <= oy + 49; y++)
        for (x = ox; x <= ox + 39; x++) {
            byte c = CL(R_GOLD, 9);
            if (x == ox || y == oy) c = CL(R_GOLD, 13);
            else if (x == ox + 39 || y == oy + 49) c = CL(R_GOLD, 5);
            else if (x < ox + 4 || y < oy + 4 || x > ox + 35 || y > oy + 45) c = CL(R_GOLD, 8 + ((x + y) & 1));
            else c = CL(R_GREEN, 2 + ((x * 3 + y) % 5 == 0));
            cv[(y << 6) + x] = c;
        }
    x = ox + 20;
    y = oy + 22;
    CQuad(x - 13, y + 23, x - 8, y + 11, x + 8, y + 11, x + 13, y + 23, CL(R_SLATE, 6));
    CRect(x - 2, y + 11, x + 2, y + 15, CL(R_GREY, 13));
    CRect(x - 1, y + 13, x + 1, y + 23, CL(R_RED, 6));
    CRect(x - 9, y + 15, x - 6, y + 17, CL(R_GOLD, 12));
    CRect(x + 6, y + 15, x + 9, y + 16, CL(R_GOLD, 12));
    CEllipse(x, y, 6, 8, CL(R_SKIN, 9));
    CRect(x - 7, y - 8, x + 7, y - 5, CL(R_SLATE, 4));
    CRect(x - 9, y - 5, x + 9, y - 4, CL(R_GREY, 1));
    CRect(x - 3, y - 7, x + 3, y - 6, CL(R_GOLD, 11));
    CPix(x - 3, y - 1, CL(R_GREY, 1)); CPix(x + 3, y - 1, CL(R_GREY, 1));
    CRect(x - 4, y - 2, x - 2, y - 2, CL(R_GREY, 3));
    CRect(x + 2, y - 2, x + 4, y - 2, CL(R_GREY, 3));
    CPix(x, y + 1, CL(R_SKIN, 6)); CPix(x, y + 2, CL(R_SKIN, 6));
    CRect(x - 3, y + 2, x + 3, y + 2, CL(R_WOOD, 3));
    CRect(x - 2, y + 4, x + 2, y + 4, CL(R_SKIN, 5));
    CNoise(ox + 4, oy + 4, ox + 35, oy + 45, 20);
}

static void BlueCell(int skel)
{
    int x, y;
    StoneWall(R_BLUE, 6, 9, 2002, 4, 20, 34, CL(R_BLUE, 2));
    CRect(9, 8, 54, 63, CL(R_BLUE, 0));
    for (x = 9; x <= 54; x++) { CPix(x, 7, CL(R_BLUE, 11)); }
    CRect(10, 56, 53, 63, CL(R_GREY, 2));
    if (skel) {
        byte b = CL(R_GREY, 13), d = CL(R_GREY, 9);
        CEllipse(32, 20, 4, 5, b);
        CPix(30, 20, CL(R_GREY, 0)); CPix(34, 20, CL(R_GREY, 0));
        CRect(31, 23, 33, 23, CL(R_GREY, 4));
        CLine(32, 25, 32, 44, b);
        for (y = 28; y <= 38; y += 3) CLine(27, y, 37, y, d);
        CLine(27, 27, 20, 14, b); CLine(37, 27, 44, 14, b);
        CRect(18, 11, 21, 13, CL(R_STEEL, 6)); CRect(43, 11, 46, 13, CL(R_STEEL, 6));
        CLine(32, 44, 27, 58, b); CLine(32, 44, 37, 58, b);
        CLine(24, 59, 28, 59, d); CLine(36, 59, 40, 59, d);
    }
    for (x = 13; x <= 51; x += 7) {
        CRect(x, 8, x + 1, 63, CL(R_STEEL, 10));
        CRect(x + 2, 8, x + 2, 63, CL(R_STEEL, 4));
        CPix(x, 8, CL(R_STEEL, 14));
    }
    CRect(9, 18, 54, 19, CL(R_STEEL, 9));
    CRect(9, 20, 54, 20, CL(R_STEEL, 3));
}

static void Crest(void)
{
    Wood();
    CQuad(20, 14, 43, 14, 43, 34, 32, 48, CL(R_GOLD, 9));
    CQuad(20, 14, 32, 14, 32, 48, 20, 34, CL(R_GOLD, 9));
    CQuad(23, 17, 40, 17, 40, 33, 32, 44, CL(R_BLUE, 7));
    CQuad(23, 17, 32, 17, 32, 44, 23, 33, CL(R_BLUE, 7));
    CThick(24, 18, 39, 38, 1, CL(R_GOLD, 12));
    CEllipse(32, 27, 3, 3, CL(R_RED, 10));
    CRect(17, 12, 46, 13, CL(R_GOLD, 13));
}

static void Wreath(void)
{
    int i;
    Bricks();
    for (i = 0; i < 24; i++) {
        int a = i * 15;
        double s, c;
        s = (double)a * 3.14159 / 180.0;
        c = cos(s); s = sin(s);
        CEllipse(32 + (int)(c * 13), 30 + (int)(s * 13), 2, 2, CL(R_GREEN, 6 + (i & 1) * 2));
    }
    CEllipse(32, 30, 7, 7, CL(R_GOLD, 10));
    CEllipse(32, 30, 5, 5, CL(R_GOLD, 7));
    CRect(31, 25, 33, 35, CL(R_GOLD, 13));
    CRect(27, 29, 37, 31, CL(R_GOLD, 13));
    CRect(28, 44, 36, 47, CL(R_RED, 10));
}

static void Moss(void)
{
    int i, x, y;
    StoneWall(R_GREY, 7, 10, 3003, 5, 12, 26, CL(R_GREY, 3));
    SeedRnd(5150);
    for (i = 0; i < 260; i++) {
        x = Rnd() & 63;
        y = (Rnd() * Rnd()) >> 10;
        if (y > 63) y = 63;
        if (CGet(x, y) != CL(R_GREY, 3)) CPix(x, y, CL(R_GREEN, 3 + (Rnd() & 3)));
        else CPix(x, y, CL(R_GREEN, 2));
    }
}

void GenTextures(void)
{
    StoneWall(R_GREY, 8, 11, 1001, 5, 12, 26, CL(R_GREY, 3)); CToTex(T_GREY);
    Banner(); CToTex(T_GREYBAN);
    StoneWall(R_GREY, 8, 11, 1001, 5, 12, 26, CL(R_GREY, 3)); Portrait(12, 6); CToTex(T_GREYPIC);
    StoneWall(R_BLUE, 6, 9, 2002, 4, 20, 34, CL(R_BLUE, 2)); CToTex(T_BLUE);
    BlueCell(0); CToTex(T_BLUECELL);
    BlueCell(1); CToTex(T_BLUESKEL);
    Wood(); CToTex(T_WOOD);
    Crest(); CToTex(T_WOODCREST);
    Wood(); Portrait(12, 7); CToTex(T_WOODPIC);
    Bricks(); CToTex(T_BRICK);
    Wreath(); CToTex(T_BRICKWR);
    Steel(R_STEEL, 8); CToTex(T_STEEL);
    ElevWall(); CToTex(T_ELEV);
    SwitchPanel(0); CToTex(T_SWITCH);
    SwitchPanel(1); CToTex(T_SWITCHON);
    Moss(); CToTex(T_MOSS);
    Door(0); CToTex(T_DOOR);
    DoorSide(); CToTex(T_DOORSIDE);
    Door(1); CToTex(T_LOCKDOOR);
    ElevDoor(); CToTex(T_ELEVDOOR);
    tex[0] = tex[T_GREY];
}

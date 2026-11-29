/* SPR.C - procedural sprites: enemies, static objects, pickups,
   first person weapons, status bar faces and weapon pictures */
#include "WOLF.H"
#include <math.h>

byte far *faceimg[23];
byte far *wpic[4];

static byte far *tmp;

/* enemy colour set */
static byte U, UD, UL, HEL, SKIN, SKIND, BOOT, BELT, GUN, GUND, STOCK;
static int officer;

static void SetColors(int type)
{
    officer = type;
    SKIN = CL(R_SKIN, 9); SKIND = CL(R_SKIN, 6);
    BOOT = CL(R_GREY, 2);
    GUN = CL(R_GREY, 4); GUND = CL(R_GREY, 2);
    STOCK = CL(R_WOOD, 6);
    if (type == AT_GUARD) {
        U = CL(R_KHAKI, 8); UD = CL(R_KHAKI, 6); UL = CL(R_KHAKI, 10);
        HEL = CL(R_GREEN, 4);
        BELT = CL(R_WOOD, 3);
    } else {
        U = CL(R_BLUE, 6); UD = CL(R_BLUE, 4); UL = CL(R_BLUE, 8);
        HEL = CL(R_SLATE, 3);
        BELT = CL(R_GREY, 1);
    }
}

static void Head(int x, int y, int view, int tilt)
{
    /* view 0 front, 1 side(right), 2 back */
    x += tilt;
    CRect(x - 2, y + 4, x + 2, y + 7, SKIND);
    CEllipse(x, y, 5, 6, SKIN);
    if (view == 0) {
        CPix(x - 2, y + 1, CL(R_GREY, 1)); CPix(x + 2, y + 1, CL(R_GREY, 1));
        CPix(x - 2, y, CL(R_GREY, 13)); CPix(x + 2, y, CL(R_GREY, 13));
        CRect(x - 3, y - 1, x - 1, y - 1, CL(R_WOOD, 3));
        CRect(x + 1, y - 1, x + 3, y - 1, CL(R_WOOD, 3));
        CPix(x, y + 2, SKIND); CPix(x, y + 3, SKIND);
        CRect(x - 1, y + 4, x + 1, y + 4, CL(R_RED, 5));
    } else if (view == 1) {
        CPix(x + 5, y + 2, SKIN); CPix(x + 6, y + 2, SKIND);
        CPix(x + 3, y + 1, CL(R_GREY, 1));
        CPix(x + 4, y + 4, CL(R_RED, 5));
        CPix(x - 1, y + 1, SKIND);
    }
    if (!officer) {
        CEllipse(x, y - 5, 6, 4, HEL);
        CRect(x - 7, y - 3, x + 7, y - 2, Lev(HEL, -1));
        if (view == 1) {
            CRect(x - 7, y - 2, x - 3, y + 3, HEL);
            CRect(x + 5, y - 2, x + 7, y - 2, HEL);
        } else if (view == 2) {
            CRect(x - 7, y - 2, x + 7, y + 3, HEL);
        } else {
            CRect(x - 7, y - 2, x - 6, y + 2, HEL);
            CRect(x + 6, y - 2, x + 7, y + 2, HEL);
        }
        CPix(x - 2, y - 7, Lev(HEL, 3));
        CPix(x - 1, y - 8, Lev(HEL, 3));
    } else {
        CEllipse(x, y - 5, 7, 3, HEL);
        CRect(x - 6, y - 4, x + 6, y - 3, Lev(HEL, -2));
        if (view == 0) {
            CRect(x - 5, y - 2, x + 5, y - 2, CL(R_GREY, 1));
            CPix(x, y - 6, CL(R_GOLD, 13));
            CPix(x - 1, y - 6, CL(R_GOLD, 10)); CPix(x + 1, y - 6, CL(R_GOLD, 10));
        } else if (view == 1) {
            CRect(x + 2, y - 2, x + 8, y - 2, CL(R_GREY, 1));
        } else {
            CRect(x - 5, y - 2, x + 5, y + 1, CL(R_WOOD, 4));
        }
    }
}

static void Torso(int cx, int top, int half, int view)
{
    CQuad(cx - half, top, cx + half, top, cx + half - 3, top + 20, cx - half + 3, top + 20, U);
    CRect(cx - half + 3, top + 16, cx + half - 3, top + 18, BELT);
    if (view == 0) {
        CRect(cx - 2, top, cx + 2, top + 2, UD);
        CPix(cx, top + 5, CL(R_GOLD, 10)); CPix(cx, top + 9, CL(R_GOLD, 10));
        CPix(cx, top + 13, CL(R_GOLD, 10));
        CRect(cx - 1, top + 16, cx + 1, top + 18, CL(R_GOLD, 11));
        CRect(cx - 7, top + 6, cx - 4, top + 7, UD);
        CRect(cx + 4, top + 6, cx + 7, top + 7, UD);
        if (officer) {
            CRect(cx - half, top, cx - half + 3, top + 1, CL(R_GREY, 12));
            CRect(cx + half - 3, top, cx + half, top + 1, CL(R_GREY, 12));
            CRect(cx - 7, top + 4, cx - 5, top + 5, CL(R_GREY, 13));
        }
    }
}

static void Leg(int hx, int hy, int kx, int ky, int fx, int fy, byte c, int side)
{
    CThick(hx, hy, kx, ky, 2, c);
    CThick(kx, ky, fx, fy - 4, 2, c);
    CRect(fx - 3, fy - 5, fx + 3, fy, BOOT);
    if (side) CRect(fx, fy - 2, fx + 5, fy, BOOT);
    CPix(fx - 2, fy - 5, CL(R_GREY, 5));
}

static void Arm(int sx, int sy, int ex, int ey, int hx, int hy, byte c)
{
    CThick(sx, sy, ex, ey, 2, c);
    CThick(ex, ey, hx, hy, 2, c);
    CEllipse(hx, hy, 2, 2, SKIN);
}

static void Rifle(int x0, int y0, int x1, int y1)
{
    /* stock at x0,y0 ; muzzle at x1,y1 */
    int mx, my;
    mx = x0 + (x1 - x0) / 3;
    my = y0 + (y1 - y0) / 3;
    if (officer) {
        CThick(x0, y0, x1, y1, 1, GUND);
        CThick(mx, my, mx + 1, my + 6, 1, GUND);
    } else {
        CThick(x0, y0, mx, my, 2, STOCK);
        CThick(mx, my, x1, y1, 1, GUN);
        CLine(mx, my, x1, y1, GUND);
    }
}

/* walking / standing figure: view 0 front, 1 side, 2 back ; f = 0..3 */
static void Walker(int view, int f)
{
    int lk = 0, rk = 0, sw;
    CClear(TRANSP);
    sw = (f == 1) ? 2 : (f == 3) ? -2 : 0;
    if (view == 0 || view == 2) {
        if (f == 1) lk = 3;
        if (f == 3) rk = 3;
        Leg(29, 40, 28 - (lk ? 1 : 0), 51 - lk, 28 - (lk ? 1 : 0), 63 - lk, UD, 0);
        Leg(35, 40, 36 + (rk ? 1 : 0), 51 - rk, 36 + (rk ? 1 : 0), 63 - rk, UD, 0);
        Torso(32, 21, 10, view);
        if (view == 0) {
            Arm(23, 23, 20, 31, 24, 39 + sw / 2, U);
            Arm(41, 23, 43, 30, 38, 31, U);
            Rifle(20, 45, 45, 22);
            CEllipse(24, 39 + sw / 2, 2, 2, SKIN);
            CEllipse(38, 31, 2, 2, SKIN);
        } else {
            CRect(26, 22, 38, 23, UD);
            Rifle(22, 42, 41, 13);
            Arm(23, 23, 21, 31, 22, 39 - sw, U);
            Arm(41, 23, 43, 31, 42, 39 + sw, U);
        }
        Head(32, 14, view, 0);
    } else {
        /* side view, facing right */
        int fa, fb;
        fa = (f == 1) ? 7 : (f == 3) ? -7 : 0;
        fb = -fa;
        Leg(32, 40, 32 + fb / 2, 51, 32 + fb, 63, Lev(UD, -1), 1);
        Arm(31, 24, 30 - sw, 32, 33, 36, Lev(U, -1));
        CQuad(27, 21, 37, 21, 36, 41, 28, 41, U);
        CRect(28, 37, 36, 39, BELT);
        Leg(32, 40, 32 + fa / 2 + (fa > 0 ? 1 : 0), 51, 32 + fa, 63, UD, 1);
        Rifle(25, 39, 53, 33);
        Arm(32, 23, 34 + sw / 2, 31, 40, 35, U);
        Head(32, 14, 1, 0);
    }
    CShade();
}

static void Shooter(int flash)
{
    CClear(TRANSP);
    Leg(29, 40, 27, 51, 27, 63, UD, 0);
    Leg(35, 40, 37, 51, 37, 63, UD, 0);
    Torso(32, 21, 10, 0);
    Arm(23, 23, 22, 30, 30, 32, U);
    Arm(41, 23, 42, 30, 34, 33, U);
    if (officer) {
        CRect(29, 27, 35, 35, GUND);
        CRect(31, 35, 33, 42, GUND);
    } else {
        CRect(28, 31, 36, 40, STOCK);
        CRect(29, 25, 35, 33, GUN);
    }
    CEllipse(32, 28, 2, 2, CL(R_GREY, 0));
    CEllipse(30, 32, 2, 2, SKIN);
    CEllipse(34, 33, 2, 2, SKIN);
    Head(32, 14, 0, 0);
    if (flash) {
        CEllipse(32, 27, 6, 5, CL(R_ORANGE, 11));
        CEllipse(32, 27, 4, 3, CL(R_GOLD, 13));
        CEllipse(32, 27, 2, 1, CL(R_GREY, 15));
        CLine(32, 27, 24, 20, CL(R_ORANGE, 12));
        CLine(32, 27, 40, 20, CL(R_ORANGE, 12));
        CLine(32, 27, 22, 30, CL(R_GOLD, 12));
        CLine(32, 27, 42, 30, CL(R_GOLD, 12));
    }
    CShade();
}

static void Splat(int x, int y, int n)
{
    int i;
    for (i = 0; i < n; i++)
        CPix(x + (Rnd() % 7) - 3, y + (Rnd() % 7) - 3, CL(R_BLOOD, 6 + (Rnd() & 3)));
    CEllipse(x, y, 1, 1, CL(R_BLOOD, 8));
}

static void Pained(void)
{
    CClear(TRANSP);
    Leg(29, 41, 26, 52, 26, 63, UD, 0);
    Leg(35, 41, 37, 52, 38, 63, UD, 0);
    Torso(32, 22, 10, 0);
    Arm(23, 24, 16, 22, 13, 15, U);
    Arm(41, 24, 47, 21, 50, 14, U);
    Head(32, 15, 0, 2);
    CShade();
    Splat(30, 30, 18);
}

static void Dying(void)
{
    CClear(TRANSP);
    Leg(29, 41, 27, 52, 27, 63, UD, 0);
    Leg(35, 41, 38, 52, 39, 63, UD, 0);
    Torso(32, 22, 10, 0);
    Arm(23, 24, 17, 18, 15, 11, U);
    Arm(41, 24, 47, 18, 50, 12, U);
    Head(32, 15, 0, 0);
    CShade();
    Splat(31, 29, 25);
    Splat(35, 34, 12);
}

static void CRotate(int deg, int px, int py, int tx, int ty)
{
    int x, y, sx, sy;
    long c, s, xr, yr;
    double a;
    a = (double)deg * 3.14159265 / 180.0;
    c = (long)(cos(a) * 256.0);
    s = (long)(sin(a) * 256.0);
    memcpy(tmp, cv, 4096);
    CClear(TRANSP);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            xr = x - tx - px;
            yr = y - ty - py;
            sx = px + (int)((xr * c + yr * s) >> 8);
            sy = py + (int)((-xr * s + yr * c) >> 8);
            if ((unsigned)sx < 64 && (unsigned)sy < 64) cv[(y << 6) + x] = tmp[(sy << 6) + sx];
        }
}

static void Enemy(int type)
{
    int base, v, f;
    base = type == AT_GUARD ? SPR_GUARD : SPR_OFFICER;
    SetColors(type);
    SeedRnd(type ? 900 : 800);
    for (v = 0; v < 3; v++)
        for (f = 0; f < 4; f++) {
            Walker(v, f);
            CToSprite(base + v * 4 + f);
        }
    Shooter(0); CToSprite(base + EF_SHOOT1);
    Shooter(1); CToSprite(base + EF_SHOOT2);
    Pained(); CToSprite(base + EF_PAIN);
    Dying(); CRotate(20, 32, 62, -4, 1); CToSprite(base + EF_DIE1);
    Dying(); CRotate(48, 32, 62, -12, 3); Splat(36, 50, 20); CToSprite(base + EF_DIE2);
    Dying(); CRotate(74, 32, 62, -20, 2); Splat(36, 56, 30); CToSprite(base + EF_DIE3);
    Dying(); CRotate(90, 32, 62, -24, 0);
    memcpy(tmp, cv, 4096);
    CClear(TRANSP);
    CEllipse(30, 61, 18, 2, CL(R_BLOOD, 5));
    CEllipse(26, 61, 10, 1, CL(R_BLOOD, 7));
    for (f = 0; f < 4096; f++) if (tmp[f] != TRANSP) cv[f] = tmp[f];
    Splat(20, 58, 20);
    CToSprite(base + EF_DEAD);
}

/* ------------------------------------------------------------------ */
static void Barrel(void)
{
    int y;
    CClear(TRANSP);
    CRect(21, 34, 42, 62, CL(R_GREEN, 6));
    CEllipse(31, 62, 10, 1, CL(R_GREEN, 4));
    for (y = 34; y <= 62; y++) {
        CPix(24, y, CL(R_GREEN, 9)); CPix(25, y, CL(R_GREEN, 8));
        CPix(40, y, CL(R_GREEN, 4)); CPix(41, y, CL(R_GREEN, 3));
    }
    CRect(21, 41, 42, 42, CL(R_GREEN, 3));
    CRect(21, 54, 42, 55, CL(R_GREEN, 3));
    CEllipse(31, 34, 10, 3, CL(R_GREEN, 8));
    CEllipse(31, 34, 8, 2, CL(R_GREEN, 5));
    CEllipse(27, 34, 1, 0, CL(R_GREY, 2));
    CShade();
}

static void Table(void)
{
    CClear(TRANSP);
    /* chairs behind */
    CRect(4, 30, 8, 60, CL(R_WOOD, 5));
    CRect(4, 46, 14, 49, CL(R_WOOD, 6));
    CRect(13, 49, 14, 61, CL(R_WOOD, 4));
    CRect(55, 30, 59, 60, CL(R_WOOD, 5));
    CRect(49, 46, 59, 49, CL(R_WOOD, 6));
    CRect(49, 49, 50, 61, CL(R_WOOD, 4));
    CQuad(15, 39, 48, 39, 54, 45, 9, 45, CL(R_WOOD, 9));
    CRect(9, 46, 54, 48, CL(R_WOOD, 6));
    CRect(11, 48, 13, 63, CL(R_WOOD, 5));
    CRect(50, 48, 52, 63, CL(R_WOOD, 5));
    CRect(18, 46, 19, 59, CL(R_WOOD, 3));
    CRect(44, 46, 45, 59, CL(R_WOOD, 3));
    CEllipse(26, 42, 3, 1, CL(R_GREY, 13));
    CRect(38, 39, 39, 42, CL(R_GREEN, 8));
    CShade();
}

static void Lamp(void)
{
    CClear(TRANSP);
    CLine(32, 0, 32, 5, CL(R_GREY, 5));
    CEllipse(32, 9, 7, 4, CL(R_GREEN, 6));
    CRect(25, 9, 39, 13, TRANSP);
    CRect(25, 9, 39, 10, CL(R_GREEN, 4));
    CEllipse(32, 12, 4, 3, CL(R_GOLD, 14));
    CEllipse(32, 12, 2, 1, CL(R_GREY, 15));
    CShade();
}

static void Chandelier(void)
{
    int i, x;
    CClear(TRANSP);
    CLine(32, 0, 32, 6, CL(R_GOLD, 7));
    CEllipse(32, 9, 4, 3, CL(R_GOLD, 10));
    CEllipse(32, 14, 2, 2, CL(R_GOLD, 8));
    for (i = 0; i < 4; i++) {
        x = 16 + i * 11 - (i >= 2 ? 0 : 0);
        if (i >= 2) x += 0;
        CLine(32, 10, x, 14, CL(R_GOLD, 9));
        CRect(x - 1, 10, x + 1, 14, CL(R_GREY, 14));
        CPix(x, 8, CL(R_GOLD, 15));
        CPix(x, 9, CL(R_ORANGE, 12));
        CRect(x - 2, 14, x + 2, 15, CL(R_GOLD, 9));
    }
    CShade();
}

static void Plant(void)
{
    int i;
    CClear(TRANSP);
    SeedRnd(4);
    for (i = 0; i < 9; i++) {
        int tx = 18 + (Rnd() % 28), ty = 26 + (Rnd() % 18);
        CThick(32, 50, tx, ty, 1, CL(R_GREEN, 5 + (i % 3)));
        CEllipse(tx, ty, 3, 2, CL(R_GREEN, 7 + (i % 3)));
    }
    CQuad(23, 49, 41, 49, 38, 63, 26, 63, CL(R_BRICK, 7));
    CRect(22, 48, 42, 50, CL(R_BRICK, 9));
    CShade();
}

static void Pillar(void)
{
    int x, y, l;
    CClear(TRANSP);
    for (y = 0; y < 64; y++)
        for (x = 22; x <= 41; x++) {
            l = 12 - (x - 22) / 3;
            if (x == 23) l = 14;
            if (((x - 22) % 5) == 4) l -= 2;
            CPix(x, y, CL(R_GREY, l));
        }
    CRect(18, 0, 45, 4, CL(R_GREY, 12));
    CRect(18, 5, 45, 6, CL(R_GREY, 8));
    CRect(18, 57, 45, 58, CL(R_GREY, 13));
    CRect(18, 59, 45, 63, CL(R_GREY, 9));
}

static void Bones(int blood)
{
    byte b = CL(R_GREY, 13);
    CClear(TRANSP);
    if (blood) {
        CEllipse(32, 60, 16, 3, CL(R_BLOOD, 5));
        CEllipse(28, 60, 8, 2, CL(R_BLOOD, 8));
    }
    CEllipse(24, 56, 4, 3, b);
    CPix(23, 56, CL(R_GREY, 1)); CPix(26, 56, CL(R_GREY, 1));
    CRect(22, 59, 27, 59, CL(R_GREY, 10));
    CThick(30, 60, 44, 57, 0, b); CEllipse(30, 60, 1, 1, b); CEllipse(44, 57, 1, 1, b);
    CThick(33, 56, 46, 61, 0, CL(R_GREY, 11)); CEllipse(46, 61, 1, 1, b);
    CThick(14, 61, 20, 61, 0, b);
    CShade();
}

static void Flag(void)
{
    int x, y, w;
    CClear(TRANSP);
    CRect(30, 6, 31, 60, CL(R_WOOD, 5));
    CEllipse(30, 5, 2, 2, CL(R_GOLD, 12));
    CRect(25, 60, 36, 63, CL(R_GOLD, 8));
    for (x = 32; x <= 52; x++) {
        w = (x - 32) / 7;
        for (y = 8; y <= 32; y++)
            CPix(x, y + ((x / 5) & 1), CL(R_RED, 8 + ((x / 5) & 1) * 2 - (w > 1)));
    }
    CEllipse(42, 20, 5, 5, CL(R_GOLD, 11));
    CEllipse(42, 20, 3, 3, CL(R_RED, 6));
    CShade();
}

static void Vase(void)
{
    CClear(TRANSP);
    CEllipse(32, 50, 9, 11, CL(R_BLUE, 8));
    CRect(29, 33, 35, 41, CL(R_BLUE, 7));
    CEllipse(32, 33, 5, 2, CL(R_BLUE, 9));
    CRect(25, 46, 39, 47, CL(R_GREY, 14));
    CRect(26, 52, 38, 52, CL(R_GREY, 13));
    CRect(27, 61, 37, 63, CL(R_BLUE, 5));
    CShade();
}

static void Armor(void)
{
    byte s = CL(R_STEEL, 10), sd = CL(R_STEEL, 7);
    CClear(TRANSP);
    CRect(22, 59, 42, 63, CL(R_WOOD, 5));
    CThick(29, 40, 28, 58, 2, sd);
    CThick(35, 40, 36, 58, 2, sd);
    CQuad(23, 18, 41, 18, 38, 40, 26, 40, s);
    CThick(23, 20, 20, 38, 2, sd);
    CThick(41, 20, 44, 38, 2, sd);
    CEllipse(32, 11, 6, 7, s);
    CRect(28, 10, 36, 11, CL(R_GREY, 1));
    CRect(46, 6, 47, 58, CL(R_WOOD, 5));
    CQuad(44, 4, 49, 4, 47, 0, 46, 0, CL(R_STEEL, 13));
    CShade();
}

static void Puddle(void)
{
    CClear(TRANSP);
    CEllipse(32, 61, 17, 2, CL(R_BLUE, 5));
    CEllipse(28, 61, 8, 1, CL(R_BLUE, 8));
}

static void Food(void)
{
    CClear(TRANSP);
    CEllipse(32, 59, 13, 3, CL(R_GREY, 14));
    CEllipse(32, 59, 10, 2, CL(R_GREY, 12));
    CEllipse(29, 56, 6, 3, CL(R_WOOD, 8));
    CEllipse(28, 55, 3, 1, CL(R_WOOD, 11));
    CThick(34, 55, 37, 52, 0, CL(R_GREY, 13));
    CPix(38, 58, CL(R_GREEN, 9)); CPix(40, 59, CL(R_GREEN, 8)); CPix(37, 60, CL(R_GREEN, 9));
    CShade();
}

static void Medkit(void)
{
    CClear(TRANSP);
    CRect(21, 48, 43, 63, CL(R_GREY, 14));
    CRect(28, 44, 36, 47, CL(R_GREY, 9));
    CRect(29, 45, 35, 47, TRANSP);
    CRect(29, 50, 35, 61, CL(R_RED, 10));
    CRect(25, 53, 39, 58, CL(R_RED, 10));
    CShade();
}

static void Clip(void)
{
    CClear(TRANSP);
    CQuad(27, 50, 36, 50, 38, 63, 29, 63, CL(R_GREY, 5));
    CRect(28, 47, 35, 49, CL(R_GOLD, 9));
    CPix(30, 46, CL(R_GOLD, 12)); CPix(33, 46, CL(R_GOLD, 12));
    CRect(29, 54, 34, 55, CL(R_GREY, 8));
    CShade();
}

static void MGun(void)
{
    CClear(TRANSP);
    CRect(14, 54, 46, 57, CL(R_GREY, 4));
    CRect(46, 55, 54, 56, CL(R_GREY, 3));
    CRect(26, 57, 29, 63, CL(R_GREY, 3));
    CRect(36, 57, 38, 62, CL(R_WOOD, 5));
    CRect(8, 53, 15, 58, CL(R_WOOD, 6));
    CRect(18, 52, 44, 53, CL(R_GREY, 7));
    CShade();
}

static void Chain(void)
{
    CClear(TRANSP);
    CRect(12, 50, 40, 58, CL(R_GREY, 5));
    CRect(40, 51, 56, 52, CL(R_GREY, 8));
    CRect(40, 54, 56, 55, CL(R_GREY, 7));
    CRect(40, 57, 56, 57, CL(R_GREY, 6));
    CRect(56, 50, 58, 58, CL(R_GREY, 4));
    CRect(20, 58, 24, 63, CL(R_GREY, 3));
    CRect(30, 45, 34, 50, CL(R_GREY, 6));
    CRect(14, 48, 38, 49, CL(R_GREY, 9));
    CShade();
}

static void Cross(void)
{
    byte g = CL(R_GOLD, 10);
    CClear(TRANSP);
    CRect(30, 40, 34, 62, g);
    CRect(23, 46, 41, 50, g);
    CRect(26, 61, 38, 63, CL(R_GOLD, 7));
    CPix(32, 48, CL(R_RED, 12));
    CPix(26, 48, CL(R_BLUE, 12)); CPix(38, 48, CL(R_BLUE, 12));
    CPix(32, 43, CL(R_GREEN, 12)); CPix(32, 56, CL(R_GREEN, 12));
    CShade();
}

static void Chalice(void)
{
    byte g = CL(R_GOLD, 10);
    CClear(TRANSP);
    CEllipse(32, 46, 8, 6, g);
    CRect(24, 40, 40, 45, TRANSP);
    CEllipse(32, 45, 8, 2, CL(R_GOLD, 6));
    CRect(31, 51, 33, 58, g);
    CEllipse(32, 54, 2, 1, CL(R_GOLD, 12));
    CEllipse(32, 61, 6, 2, g);
    CPix(29, 48, CL(R_RED, 12)); CPix(35, 48, CL(R_BLUE, 12));
    CShade();
}

static void Chest(void)
{
    int i;
    CClear(TRANSP);
    CRect(18, 50, 46, 63, CL(R_WOOD, 7));
    CQuad(18, 42, 46, 42, 44, 37, 20, 37, CL(R_WOOD, 9));
    CRect(18, 42, 46, 49, CL(R_GOLD, 10));
    SeedRnd(21);
    for (i = 0; i < 30; i++) CPix(20 + Rnd() % 25, 43 + Rnd() % 6, CL(R_GOLD, 11 + (Rnd() & 3)));
    CRect(18, 50, 46, 51, CL(R_GOLD, 8));
    CRect(18, 61, 46, 62, CL(R_GOLD, 8));
    CRect(30, 53, 34, 57, CL(R_GOLD, 11));
    CRect(22, 50, 23, 63, CL(R_GOLD, 7));
    CRect(41, 50, 42, 63, CL(R_GOLD, 7));
    CShade();
}

static void Crown(void)
{
    byte g = CL(R_GOLD, 11);
    CClear(TRANSP);
    CRect(21, 53, 43, 62, g);
    CQuad(21, 53, 25, 53, 23, 43, 21, 45, g);
    CQuad(30, 53, 34, 53, 32, 41, 32, 41, g);
    CQuad(39, 53, 43, 53, 43, 45, 41, 43, g);
    CEllipse(23, 42, 1, 1, CL(R_GREY, 15));
    CEllipse(32, 40, 1, 1, CL(R_GREY, 15));
    CEllipse(41, 42, 1, 1, CL(R_GREY, 15));
    CEllipse(27, 57, 2, 2, CL(R_RED, 11));
    CEllipse(32, 57, 2, 2, CL(R_BLUE, 11));
    CEllipse(37, 57, 2, 2, CL(R_GREEN, 11));
    CShade();
}

static void Life(void)
{
    CClear(TRANSP);
    CEllipse(32, 49, 11, 11, CL(R_BLUE, 7));
    CEllipse(30, 46, 8, 8, CL(R_BLUE, 9));
    CEllipse(28, 43, 3, 3, CL(R_BLUE, 13));
    CLine(25, 46, 28, 55, CL(R_GREY, 15));
    CLine(28, 55, 32, 48, CL(R_GREY, 15));
    CLine(32, 48, 36, 55, CL(R_GREY, 15));
    CLine(36, 55, 39, 46, CL(R_GREY, 15));
    CEllipse(32, 62, 7, 1, CL(R_BLUE, 4));
}

static void Key(int silver)
{
    byte k = silver ? CL(R_STEEL, 12) : CL(R_GOLD, 11);
    byte kd = silver ? CL(R_STEEL, 7) : CL(R_GOLD, 7);
    CClear(TRANSP);
    CEllipse(24, 56, 5, 5, k);
    CEllipse(24, 56, 2, 2, TRANSP);
    CRect(29, 55, 44, 57, k);
    CRect(38, 58, 39, 61, kd);
    CRect(42, 58, 43, 62, kd);
    CShade();
}

/* ------------------------------------------------------------------ */
static void Hand(int x, int y, int w)
{
    int i;
    CRect(x - w + 1, y + 3, x + w - 1, 63, CL(R_SKIN, 8));
    CEllipse(x, y, w, w + 1, CL(R_SKIN, 9));
    for (i = 1; i <= 3; i++)
        CLine(x - w + 1, y - w / 2 + i * (w / 2 + 1), x + w - 1, y - w / 2 + i * (w / 2 + 1), CL(R_SKIN, 6));
    CRect(x - w - 1, 61, x + w + 1, 63, CL(R_KHAKI, 6));
}

static void Flash(int x, int y, int r)
{
    CEllipse(x, y, r + 1, r, CL(R_ORANGE, 11));
    CEllipse(x, y, r - 1, r - 2, CL(R_GOLD, 13));
    CEllipse(x, y, r / 3, r / 3, CL(R_GREY, 15));
    CLine(x - 1, y - r, x - 3, y - r - 4, CL(R_ORANGE, 12));
    CLine(x + 1, y - r, x + 3, y - r - 4, CL(R_ORANGE, 12));
    CLine(x, y - r, x, y - r - 5, CL(R_GOLD, 14));
}

static void Pistol(int f)
{
    int dy = (f == 1) ? -4 : (f == 2) ? -2 : (f == 3) ? 1 : 0;
    CClear(TRANSP);
    CQuad(30, 32 + dy, 34, 32 + dy, 37, 50 + dy, 27, 50 + dy, CL(R_GREY, 5));
    CLine(30, 32 + dy, 27, 50 + dy, CL(R_GREY, 9));
    CLine(34, 32 + dy, 37, 50 + dy, CL(R_GREY, 3));
    CRect(31, 30 + dy, 33, 31 + dy, CL(R_GREY, 7));
    CRect(31, 35 + dy, 33, 35 + dy, CL(R_GREY, 3));
    CRect(29, 44 + dy, 35, 46 + dy, CL(R_GREY, 3));
    CRect(30, 45 + dy, 31, 45 + dy, CL(R_GREY, 8));
    CRect(28, 50 + dy, 36, 56 + dy, CL(R_GREY, 2));
    Hand(32, 56 + dy, 7);
    CEllipse(26, 52 + dy, 2, 3, CL(R_SKIN, 10));
    if (f == 1) Flash(32, 26 + dy, 4);
    if (f == 2) { CPix(31, 27 + dy, CL(R_GREY, 9)); CPix(33, 25 + dy, CL(R_GREY, 8)); }
}

static void Knife(int f)
{
    int bx0, by0, bx1, by1, hx, hy;
    CClear(TRANSP);
    if (f == 0) { hx = 38; hy = 56; bx1 = 31; by1 = 38; }
    else if (f == 1) { hx = 36; hy = 50; bx1 = 30; by1 = 32; }
    else if (f == 2) { hx = 33; hy = 44; bx1 = 32; by1 = 24; }
    else { hx = 40; hy = 54; bx1 = 36; by1 = 36; }
    bx0 = hx - 1; by0 = hy - 5;
    CThick(bx0, by0, bx1, by1, 1, CL(R_STEEL, 12));
    CLine(bx0 + 1, by0, bx1 + 1, by1, CL(R_STEEL, 7));
    CLine(bx0 - 1, by0, bx1 - 1, by1, CL(R_GREY, 15));
    CPix(bx1, by1 - 1, CL(R_GREY, 15));
    CRect(hx - 5, hy - 5, hx + 4, hy - 4, CL(R_GOLD, 8));
    CRect(hx - 2, hy - 3, hx + 1, hy + 3, CL(R_WOOD, 4));
    Hand(hx, hy + 3, 7);
}

static void MGunFP(int f)
{
    int dy = (f == 1) ? -3 : (f == 2) ? -1 : 0, y;
    CClear(TRANSP);
    CQuad(30, 18 + dy, 34, 18 + dy, 35, 34 + dy, 29, 34 + dy, CL(R_GREY, 4));
    for (y = 22; y < 33; y += 3) CRect(31, y + dy, 33, y + dy, CL(R_GREY, 1));
    CRect(31, 16 + dy, 33, 17 + dy, CL(R_GREY, 7));
    CQuad(28, 34 + dy, 36, 34 + dy, 40, 56 + dy, 24, 56 + dy, CL(R_GREY, 5));
    CLine(28, 34 + dy, 24, 56 + dy, CL(R_GREY, 9));
    CLine(36, 34 + dy, 40, 56 + dy, CL(R_GREY, 3));
    CRect(29, 40 + dy, 35, 41 + dy, CL(R_GREY, 2));
    CQuad(24, 44 + dy, 28, 44 + dy, 22, 60 + dy, 16, 58 + dy, CL(R_GREY, 3));
    CLine(24, 44 + dy, 16, 58 + dy, CL(R_GREY, 6));
    Hand(19, 56 + dy, 6);
    Hand(36, 58 + dy, 7);
    if (f == 1) Flash(32, 12 + dy, 4);
}

static void ChainFP(int f)
{
    int dy = (f == 1 || f == 2) ? -2 : 0, i, rot;
    CClear(TRANSP);
    rot = f & 1;
    for (i = 0; i < 3; i++) {
        int bx = 27 + i * 5 + (rot ? 1 : 0);
        CQuad(bx - 1, 14 + dy, bx + 1, 14 + dy, bx + 2 + (i - 1) * 2, 34 + dy, bx - 2 + (i - 1) * 2, 34 + dy,
              CL(R_GREY, i == 1 ? 7 : 5));
        CPix(bx, 14 + dy, CL(R_GREY, 0));
    }
    CRect(25, 20 + dy, 39, 21 + dy, CL(R_GREY, 9));
    CRect(24, 28 + dy, 40, 29 + dy, CL(R_GREY, 9));
    CQuad(24, 34 + dy, 40, 34 + dy, 46, 58 + dy, 18, 58 + dy, CL(R_GREY, 5));
    CLine(24, 34 + dy, 18, 58 + dy, CL(R_GREY, 10));
    CLine(40, 34 + dy, 46, 58 + dy, CL(R_GREY, 3));
    CRect(26, 42 + dy, 38, 44 + dy, CL(R_GOLD, 8));
    CRect(28, 48 + dy, 36, 52 + dy, CL(R_GREY, 3));
    Hand(17, 56 + dy, 6);
    Hand(47, 56 + dy, 6);
    if (f == 1 || f == 2) Flash(32 + (f == 2 ? 2 : -2), 9 + dy, 4);
}
/* ------------------------------------------------------------------ */
static void FaceDraw(int lvl, int look, int dead, int grin)
{
    int x, y, i, dx;
    byte sk = CL(R_SKIN, 9 - (lvl > 4) - dead * 2);
    byte skd = Lev(sk, -3);
    CClear(TRANSP);
    dx = (look == 0) ? -1 : (look == 2) ? 1 : 0;
    CEllipse(12, 17, 9, 12, sk);
    CRect(4, 22, 20, 26, sk);
    CEllipse(12, 26, 7, 4, sk);
    CRect(1, 14, 3, 19, skd);
    CRect(21, 14, 23, 19, skd);
    CEllipse(12, 6, 9, 5, CL(R_GOLD, 7));
    CRect(3, 6, 21, 9, CL(R_GOLD, 7));
    for (x = 4; x < 21; x += 3) CPix(x, 8, CL(R_GOLD, 10));
    CRect(3, 10, 4, 13, CL(R_GOLD, 6));
    CRect(20, 10, 21, 13, CL(R_GOLD, 6));
    /* brows */
    CRect(5 + dx, 12, 9 + dx, 12, CL(R_WOOD, 3));
    CRect(15 + dx, 12, 19 + dx, 12, CL(R_WOOD, 3));
    if (dead) {
        CLine(6, 14, 8, 16, CL(R_GREY, 1)); CLine(8, 14, 6, 16, CL(R_GREY, 1));
        CLine(16, 14, 18, 16, CL(R_GREY, 1)); CLine(18, 14, 16, 16, CL(R_GREY, 1));
    } else {
        CRect(6 + dx, 14, 8 + dx, 15, CL(R_GREY, 15));
        CRect(16 + dx, 14, 18 + dx, 15, CL(R_GREY, 15));
        CRect(7 + dx * 2, 14, 7 + dx * 2 + 1, 15, CL(R_BLUE, 6));
        CRect(17 + dx * 2, 14, 17 + dx * 2 + 1, 15, CL(R_BLUE, 6));
    }
    CRect(12 + dx, 15, 12 + dx, 20, skd);
    CRect(11 + dx, 20, 13 + dx, 20, skd);
    if (grin) {
        CRect(7 + dx, 23, 17 + dx, 25, CL(R_GREY, 1));
        CRect(8 + dx, 23, 16 + dx, 24, CL(R_GREY, 15));
        CPix(6 + dx, 22, skd); CPix(18 + dx, 22, skd);
    } else if (dead) {
        CRect(9, 24, 15, 25, CL(R_GREY, 2));
    } else {
        CRect(9 + dx, 24, 15 + dx, 24, CL(R_RED, 6));
        CRect(10 + dx, 25, 14 + dx, 25, skd);
    }
    CRect(5, 28, 19, 28, skd);
    /* damage */
    SeedRnd(lvl * 31 + 5);
    if (lvl >= 1) { CPix(18, 19, CL(R_PURPLE, 5)); CPix(19, 20, CL(R_PURPLE, 4)); }
    if (lvl >= 2) for (y = 9; y < 15 + lvl * 2; y++) CPix(15 + (y & 1), y, CL(R_BLOOD, 9));
    if (lvl >= 3) { CEllipse(7 + dx, 15, 3, 2, CL(R_PURPLE, 4)); CRect(6 + dx, 14, 8 + dx, 15, CL(R_GREY, 13)); }
    if (lvl >= 4) for (i = 0; i < lvl * 6; i++) CPix(3 + Rnd() % 18, 9 + Rnd() % 20, CL(R_BLOOD, 7 + (Rnd() & 3)));
    if (lvl >= 5) { CRect(9, 25, 10, 29, CL(R_BLOOD, 9)); CRect(5, 18, 6, 26, CL(R_BLOOD, 8)); }
    if (lvl >= 6 || dead) for (i = 0; i < 40; i++) CPix(2 + Rnd() % 20, 5 + Rnd() % 24, CL(R_BLOOD, 6 + (Rnd() & 3)));
}

static void CopyRect(byte far *dst, int x0, int y0, int w, int h)
{
    int x, y;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) dst[y * w + x] = cv[((y0 + y) << 6) + x0 + x];
}

static void WeaponPic(int n)
{
    /* 48x24 drawn into canvas rows 0..23 */
    CClear(TRANSP);
    if (n == 0) {
        CRect(6, 11, 30, 13, CL(R_STEEL, 12));
        CLine(6, 11, 30, 11, CL(R_GREY, 15));
        CQuad(30, 10, 33, 10, 33, 14, 30, 14, CL(R_GOLD, 9));
        CRect(33, 11, 44, 13, CL(R_WOOD, 5));
        CLine(2, 12, 6, 12, CL(R_STEEL, 12));
    } else if (n == 1) {
        CRect(12, 6, 38, 11, CL(R_GREY, 6));
        CRect(12, 6, 38, 7, CL(R_GREY, 10));
        CQuad(28, 11, 36, 11, 38, 21, 31, 21, CL(R_WOOD, 5));
        CRect(24, 12, 27, 14, CL(R_GREY, 4));
        CPix(13, 5, CL(R_GREY, 9));
    } else if (n == 2) {
        CRect(2, 8, 30, 12, CL(R_GREY, 5));
        CRect(30, 9, 44, 11, CL(R_GREY, 4));
        CRect(2, 8, 30, 8, CL(R_GREY, 9));
        CRect(14, 12, 18, 22, CL(R_GREY, 3));
        CRect(30, 12, 32, 18, CL(R_WOOD, 5));
        CRect(40, 11, 46, 15, CL(R_WOOD, 6));
    } else {
        CRect(14, 6, 40, 16, CL(R_GREY, 5));
        CRect(1, 7, 14, 8, CL(R_GREY, 9));
        CRect(1, 10, 14, 11, CL(R_GREY, 8));
        CRect(1, 13, 14, 14, CL(R_GREY, 7));
        CRect(26, 16, 30, 22, CL(R_GREY, 3));
        CRect(40, 8, 46, 14, CL(R_GREY, 4));
        CRect(14, 6, 40, 6, CL(R_GREY, 10));
    }
    COutline(CL(R_GREY, 1));
}

void GenSprites(void)
{
    int i, l, k;
    tmp = (byte far *)FarAlloc(4096L);
    Enemy(AT_GUARD);
    Enemy(AT_OFFICER);
    Barrel(); CToSprite(SPR_STAT + S_BARREL);
    Table(); CToSprite(SPR_STAT + S_TABLE);
    Lamp(); CToSprite(SPR_STAT + S_LAMP);
    Chandelier(); CToSprite(SPR_STAT + S_CHANDELIER);
    Plant(); CToSprite(SPR_STAT + S_PLANT);
    Pillar(); CToSprite(SPR_STAT + S_PILLAR);
    Bones(0); CToSprite(SPR_STAT + S_BONES);
    Flag(); CToSprite(SPR_STAT + S_FLAG);
    Vase(); CToSprite(SPR_STAT + S_VASE);
    Armor(); CToSprite(SPR_STAT + S_ARMOR);
    Puddle(); CToSprite(SPR_STAT + S_PUDDLE);
    Bones(1); CToSprite(SPR_STAT + S_BLOODBONES);
    Food(); CToSprite(SPR_STAT + S_FOOD);
    Medkit(); CToSprite(SPR_STAT + S_MEDKIT);
    Clip(); CToSprite(SPR_STAT + S_CLIP);
    MGun(); CToSprite(SPR_STAT + S_MGUN);
    Chain(); CToSprite(SPR_STAT + S_CHAIN);
    Cross(); CToSprite(SPR_STAT + S_CROSS);
    Chalice(); CToSprite(SPR_STAT + S_CHALICE);
    Chest(); CToSprite(SPR_STAT + S_CHEST);
    Crown(); CToSprite(SPR_STAT + S_CROWN);
    Life(); CToSprite(SPR_STAT + S_LIFE);
    Key(0); CToSprite(SPR_STAT + S_GOLDKEY);
    Key(1); CToSprite(SPR_STAT + S_SILVERKEY);
    for (i = 0; i < 4; i++) {
        Knife(i); CToSprite(SPR_WEAPON + i);
        Pistol(i); CToSprite(SPR_WEAPON + 4 + i);
        MGunFP(i); CToSprite(SPR_WEAPON + 8 + i);
        ChainFP(i); CToSprite(SPR_WEAPON + 12 + i);
    }
    k = 0;
    for (l = 0; l < 7; l++)
        for (i = 0; i < 3; i++) {
            FaceDraw(l, i, 0, 0);
            faceimg[k] = (byte far *)FarAlloc(24L * 32L);
            CopyRect(faceimg[k], 0, 0, 24, 32);
            k++;
        }
    FaceDraw(6, 1, 1, 0);
    faceimg[21] = (byte far *)FarAlloc(24L * 32L);
    CopyRect(faceimg[21], 0, 0, 24, 32);
    FaceDraw(0, 1, 0, 1);
    faceimg[22] = (byte far *)FarAlloc(24L * 32L);
    CopyRect(faceimg[22], 0, 0, 24, 32);
    for (i = 0; i < 4; i++) {
        WeaponPic(i);
        wpic[i] = (byte far *)FarAlloc(48L * 24L);
        CopyRect(wpic[i], 0, 0, 48, 24);
    }
    farfree(tmp);
}

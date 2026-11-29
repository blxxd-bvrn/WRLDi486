/* RENDER.C - grid raycaster with sliding doors, pushwalls, scaled sprites */
#include "WOLF.H"
#include <math.h>

fixed far *sintab;
fixed zbuf[VIEWW];
static fixed camx[VIEWW];

#define PLANEK  52429L          /* 0.8 -> about 77 degree field of view */
#define MAXVIS  128

typedef struct { fixed depth; int sx; int spr; int mirror; } vis_t;
static vis_t vis[MAXVIS];
static int numvis;

static fixed rpx, rpy, rdirx, rdiry, rplx, rply;

fixed FixMul(fixed a, fixed b)
{
    int neg = 0;
    word ah, al, bh, bl;
    unsigned long r;
    if (a < 0) { a = -a; neg = 1; }
    if (b < 0) { b = -b; neg ^= 1; }
    ah = (word)(a >> 16); al = (word)a;
    bh = (word)(b >> 16); bl = (word)b;
    r = (((unsigned long)ah * bh) << 16) + (unsigned long)ah * bl + (unsigned long)al * bh +
        (((unsigned long)al * bl) >> 16);
    return neg ? -(fixed)r : (fixed)r;
}

void InitRender(void)
{
    int i;
    sintab = (fixed far *)FarAlloc((long)ANGLES * 4L);
    for (i = 0; i < ANGLES; i++)
        sintab[i] = (fixed)(sin((double)i * 2.0 * 3.14159265358979 / ANGLES) * 65536.0);
    for (i = 0; i < VIEWW; i++)
        camx[i] = (fixed)(((2.0 * (i + 0.5)) / VIEWW - 1.0) * 65536.0);
}

static fixed Recip(fixed r)
{
    if (r < 64) return 0x4000000L;
    return (0x7FFFFFFFL / r) << 1;
}

static void SetupView(void)
{
    rpx = pl.x;
    rpy = pl.y;
    rdirx = COSF(pl.angle);
    rdiry = SINF(pl.angle);
    rplx = -FixMul(rdiry, PLANEK);
    rply = FixMul(rdirx, PLANEK);
}

static void CastColumn(int x)
{
    fixed rdx, rdy, ddx, ddy, sdx, sdy, tenter, thit, texit, coord;
    fixed lo, hi, tc, c0, c1, e, ra, pa, dda, tface;
    int mapx, mapy, stepx, stepy, side, hside, t, texn, a, sa, gen;
    int h, top, y0, y1, n;
    word fx, fy, uu, step, pos;
    byte far *d;
    byte far *col;
    door_t *dr;

    rdx = rdirx + FixMul(rplx, camx[x]);
    rdy = rdiry + FixMul(rply, camx[x]);
    mapx = (int)(rpx >> 16);
    mapy = (int)(rpy >> 16);
    fx = (word)rpx;
    fy = (word)rpy;
    if (rdx < 0) { stepx = -1; ddx = Recip(-rdx); sdx = FixMul((fixed)fx, ddx); }
    else { stepx = 1; ddx = Recip(rdx); sdx = FixMul(65536L - fx, ddx); }
    if (rdy < 0) { stepy = -1; ddy = Recip(-rdy); sdy = FixMul((fixed)fy, ddy); }
    else { stepy = 1; ddy = Recip(rdy); sdy = FixMul(65536L - fy, ddy); }

    texn = T_GREY; hside = 0; thit = 0x10000L; uu = 0; gen = 1;
    for (;;) {
        if (sdx < sdy) { tenter = sdx; sdx += ddx; mapx += stepx; side = 0; }
        else { tenter = sdy; sdy += ddy; mapy += stepy; side = 1; }
        if ((unsigned)mapx >= MAPSIZE || (unsigned)mapy >= MAPSIZE) {
            thit = tenter; hside = side; texn = T_GREY; break;
        }
        t = tilemap[mapy][mapx];
        if (!t) continue;
        if (t < PWTILE) {
            thit = tenter;
            hside = side;
            texn = t;
            if (side == 0) { if (tilemap[mapy][mapx - stepx] & DOORBIT) texn = T_DOORSIDE; }
            else if (tilemap[mapy - stepy][mapx] & DOORBIT) texn = T_DOORSIDE;
            break;
        }
        texit = sdx < sdy ? sdx : sdy;
        if (t & DOORBIT) {
            dr = &doors[t & 0x3F];
            if (dr->vertical) {
                lo = ((fixed)mapx << 16) + HALFUNIT;
                if (stepx > 0) { if (lo < rpx) continue; thit = FixMul(lo - rpx, ddx); }
                else { if (lo > rpx) continue; thit = FixMul(rpx - lo, ddx); }
                if (thit < tenter || thit > texit) continue;
                coord = rpy + FixMul(thit, rdy);
                hside = 0;
            } else {
                lo = ((fixed)mapy << 16) + HALFUNIT;
                if (stepy > 0) { if (lo < rpy) continue; thit = FixMul(lo - rpy, ddy); }
                else { if (lo > rpy) continue; thit = FixMul(rpy - lo, ddy); }
                if (thit < tenter || thit > texit) continue;
                coord = rpx + FixMul(thit, rdx);
                hside = 1;
            }
            uu = (word)coord;
            if (uu < dr->pos) continue;
            uu -= dr->pos;
            texn = dr->tex;
            gen = 0;
            break;
        }
        if (t == PWTILE) {
            a = pwdir & 1;
            lo = ((fixed)(a ? pwy : pwx)) << 16;
            if (pwdir < 2) lo += pwpos; else lo -= pwpos;
            hi = lo + 65536L;
            tc = ((fixed)(a ? mapy : mapx)) << 16;
            c0 = lo > tc ? lo : tc;
            c1 = hi < tc + 65536L ? hi : tc + 65536L;
            if (c0 >= c1) continue;
            ra = a ? rdy : rdx;
            pa = a ? rpy : rpx;
            dda = a ? ddy : ddx;
            sa = a ? stepy : stepx;
            if (side == a) e = (sa > 0) ? tc : tc + 65536L;
            else e = pa + FixMul(tenter, ra);
            if (e >= c0 && e <= c1) {
                thit = tenter;
                hside = side;
                texn = pwtex;
                if (side != a) { uu = (word)(e - lo); gen = 0; }
                break;
            }
            if (sa > 0 && e < c0) tface = tenter + FixMul(c0 - e, dda);
            else if (sa < 0 && e > c1) tface = tenter + FixMul(e - c1, dda);
            else continue;
            if (tface > texit) continue;
            thit = tface;
            hside = a;
            texn = pwtex;
            break;
        }
    }
    if (gen) {
        if (hside == 0) {
            uu = (word)(rpy + FixMul(thit, rdy));
            if (rdx < 0) uu = ~uu;
        } else {
            uu = (word)(rpx + FixMul(thit, rdx));
            if (rdy > 0) uu = ~uu;
        }
    }
    if (thit < 2048) thit = 2048;
    zbuf[x] = thit;

    h = (int)((HSCALE << 16) / thit);
    step = (word)(thit / HSCALE);
    top = CENTERY - (h >> 1);
    y0 = top < 0 ? 0 : top;
    y1 = top + h;
    if (y1 > VIEWH) y1 = VIEWH;
    pos = (word)((long)(y0 - top) * step);
    d = screen + (VIEWY * 320 + VIEWX) + x;
    for (n = y0; n > 0; n--) { *d = C_CEIL; d += 320; }
    col = tex[texn] + ((uu >> 10) << 6);
    n = y1 - y0;
    if (hside == 0) {
        for (; n > 0; n--) { *d = shade[col[pos >> 10]]; d += 320; pos += step; }
    } else {
        for (; n > 0; n--) { *d = col[pos >> 10]; d += 320; pos += step; }
    }
    for (n = VIEWH - y1; n > 0; n--) { *d = C_FLOOR; d += 320; }
}

/* ------------------------------------------------------------------ */
int ProjectPoint(fixed x, fixed y, fixed *depth, int *scrx)
{
    fixed dx, dy, dep, lat, c, s;
    long sx;
    c = COSF(pl.angle);
    s = SINF(pl.angle);
    dx = x - pl.x;
    dy = y - pl.y;
    dep = FixMul(dx, c) + FixMul(dy, s);
    if (dep < 0x2000L) return 0;
    lat = FixMul(dy, c) - FixMul(dx, s);
    if (lat > dep * 8 || lat < -dep * 8) return 0;
    sx = (lat * HSCALE) / dep;
    *depth = dep;
    *scrx = CENTERX + (int)sx;
    return 1;
}

static void DrawScaled(int spr, int left, int top, int size, fixed depth, int mirror, int usez)
{
    sprite_t *s;
    int xs, xe, x, y0, y1, n, u, h, sh;
    word step, pos, r;
    long lpos;
    byte far *d;
    byte far *colp;
    byte c;
    s = &sprites[spr];
    if (size < 1) return;
    step = (word)(65536L / size);
    sh = s->h;
    if (mirror) {
        xs = left + (int)(((long)(64 - s->x0 - s->w) * size) >> 6);
        xe = left + (int)(((long)(64 - s->x0) * size) >> 6);
    } else {
        xs = left + (int)(((long)s->x0 * size) >> 6);
        xe = left + (int)(((long)(s->x0 + s->w) * size) >> 6);
    }
    if (xs < 0) xs = 0;
    if (xe > VIEWW) xe = VIEWW;
    y0 = top + (int)(((long)s->y0 * size) >> 6);
    y1 = top + (int)(((long)(s->y0 + s->h) * size) >> 6) + 1;
    if (y0 < 0) y0 = 0;
    if (y1 > VIEWH) y1 = VIEWH;
    if (y0 >= y1) return;
    lpos = (long)(y0 - top) * step - ((long)s->y0 << 10);
    while (lpos < 0 && y0 < y1) { lpos += step; y0++; }
    h = y1 - y0;
    for (x = xs; x < xe; x++) {
        if (usez && depth >= zbuf[x]) continue;
        u = (int)(((long)(x - left) * step) >> 10);
        if (mirror) u = 63 - u;
        u -= s->x0;
        if (u < 0 || u >= s->w) continue;
        colp = s->data + u * sh;
        pos = (word)lpos;
        d = screen + (word)(VIEWY + y0) * 320u + VIEWX + x;
        for (n = h; n > 0; n--) {
            r = pos >> 10;
            if (r >= (word)sh) break;
            c = colp[r];
            if (c != TRANSP) *d = c;
            d += 320;
            pos += step;
        }
    }
}

static void AddVis(fixed x, fixed y, int spr, int mirror)
{
    fixed dep;
    int sx, i;
    if (numvis >= MAXVIS) return;
    if (!ProjectPoint(x, y, &dep, &sx)) return;
    if (sx < -300 || sx > VIEWW + 300) return;
    i = numvis++;
    while (i > 0 && vis[i - 1].depth < dep) { vis[i] = vis[i - 1]; i--; }
    vis[i].depth = dep;
    vis[i].sx = sx;
    vis[i].spr = spr;
    vis[i].mirror = mirror;
}

static void DrawSprites(void)
{
    int i, m, size;
    static_t *st;
    actor_t *a;
    numvis = 0;
    for (i = 0, st = statics; i < numstatics; i++, st++)
        if (st->active)
            AddVis(((fixed)st->tx << 16) + HALFUNIT, ((fixed)st->ty << 16) + HALFUNIT,
                   statinfo[st->type].sprite, 0);
    for (i = 0, a = actors; i < numactors; i++, a++)
        if (a->active) {
            int spr = ActorSprite(a, &m);
            AddVis(a->x, a->y, spr, m);
        }
    for (i = 0; i < numvis; i++) {
        size = (int)((HSCALE << 16) / vis[i].depth);
        DrawScaled(vis[i].spr, vis[i].sx - size / 2, CENTERY - size / 2, size, vis[i].depth, vis[i].mirror, 1);
    }
}

static void DrawWeapon(void)
{
    int spr;
    WeaponSprite(&spr);
    if (spr < 0) return;
    DrawScaled(spr, CENTERX - VIEWH / 2, 0, VIEWH, 0L, 0, 0);
}

void RenderView(void)
{
    int x;
    SetupView();
    for (x = 0; x < VIEWW; x++) CastColumn(x);
    DrawSprites();
    DrawWeapon();
}

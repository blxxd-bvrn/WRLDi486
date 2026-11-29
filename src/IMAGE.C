/* IMAGE.C - in-memory images and Windows BMP reading/writing */
#include "wrld.h"

static BYTE far *nearcache;         /* 16x16x16 nearest-colour cache */
static const BYTE bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

/* ------------------------------------------------------------ EMS page frame (64 KB) */
int img_alloc_ems;
static unsigned ems_seg;
static int ems_handle = -1;
static unsigned ems_lo;             /* icon arena grows up from 0 */
static long ems_wall = 65536L;      /* wallpaper slot sits at the top */

int ems_init(void)
{
    union REGS r;
    char far *dev;
    static char emm[] = "EMMXXXX0";
    int i;
    void interrupt (*v)(void) = getvect(0x67);
    if (ems_handle >= 0) {
        for (i = 0; i < 4; i++) { r.h.ah = 0x44; r.h.al = i; r.x.bx = i; r.x.dx = ems_handle; int86(0x67, &r, &r); }
        return 1;
    }
    if (!v) return 0;
    dev = (char far *)MK_FP(FP_SEG(v), 10);
    for (i = 0; i < 8; i++) if (dev[i] != emm[i]) return 0;
    r.h.ah = 0x40; int86(0x67, &r, &r);
    if (r.h.ah) return 0;
    r.h.ah = 0x41; int86(0x67, &r, &r);
    if (r.h.ah) return 0;
    ems_seg = r.x.bx;
    r.h.ah = 0x43; r.x.bx = 4; int86(0x67, &r, &r);
    if (r.h.ah) return 0;
    ems_handle = r.x.dx;
    for (i = 0; i < 4; i++) {
        r.h.ah = 0x44; r.h.al = i; r.x.bx = i; r.x.dx = ems_handle;
        int86(0x67, &r, &r);
        if (r.h.ah) { ems_done(); return 0; }
    }
    ems_lo = 0;
    ems_wall = 65536L;
    return 1;
}

void ems_done(void)
{
    union REGS r;
    if (ems_handle < 0) return;
    r.h.ah = 0x45; r.x.dx = ems_handle;
    int86(0x67, &r, &r);
    ems_handle = -1;
}

static BYTE far *ems_alloc(long size, int kind)
{
    long start;
    size = (size + 15) & ~15L;
    if (ems_handle < 0 || size <= 0) return NULL;
    if (kind == 2) {
        start = 65536L - size;
        if (start < (long)ems_lo) return NULL;
        ems_wall = start;
    } else {
        if ((long)ems_lo + size > ems_wall) return NULL;
        start = ems_lo;
        ems_lo += (unsigned)size;
    }
    return (BYTE far *)MK_FP(ems_seg + (unsigned)(start >> 4), 0);
}

static IMAGE *img_new_ems(int w, int h, int packed, int fill, int bpr, BYTE fv)
{
    IMAGE *im;
    BYTE far *blk;
    long size = (long)bpr * h;
    unsigned seg;
    int j;
    if (size > 65520L) return NULL;
    im = (IMAGE *)malloc(sizeof(IMAGE));
    if (!im) return NULL;
    im->row = (BYTE far * far *)farmalloc((long)h * sizeof(BYTE far *));
    if (!im->row) { free(im); return NULL; }
    blk = ems_alloc(size, img_alloc_ems);
    if (!blk) { farfree(im->row); free(im); return NULL; }
    im->w = w; im->h = h; im->packed = packed; im->trans = (!packed && fill == C_NONE);
    im->rpc = h; im->ems = 1;
    seg = FP_SEG(blk);
    for (j = 0; j < h; j++) {
        long o = (long)j * bpr;
        im->row[j] = (BYTE far *)MK_FP(seg + (unsigned)(o >> 4), (unsigned)(o & 15));
        memset(im->row[j], fv, bpr);
    }
    return im;
}

IMAGE *img_new(int w, int h, int packed, int fill)
{
    IMAGE *im;
    int bpr, i, j, rpc;
    BYTE far *blk;
    BYTE fv;
    if (w <= 0 || h <= 0) return NULL;
    bpr = packed ? (w + 1) / 2 : w;
    if (img_alloc_ems) {
        im = img_new_ems(w, h, packed, fill, bpr, packed ? (BYTE)((fill & 15) * 0x11) : (BYTE)fill);
        if (im) return im;
    }
    im = (IMAGE *)malloc(sizeof(IMAGE));
    if (!im) return NULL;
    im->w = w; im->h = h; im->packed = packed; im->trans = 0; im->ems = 0;
    im->row = (BYTE far * far *)farmalloc((long)h * sizeof(BYTE far *));
    if (!im->row) { free(im); return NULL; }
    rpc = (int)(60000L / bpr);
    if (rpc < 1) rpc = 1;
    if (rpc > h) rpc = h;
    im->rpc = rpc;
    fv = packed ? (BYTE)((fill & 15) * 0x11) : (BYTE)fill;
    for (i = 0; i < h; i += rpc) {
        int n = (h - i < rpc) ? h - i : rpc;
        blk = (BYTE far *)farmalloc((long)n * bpr);
        if (!blk) {
            for (j = 0; j < i; j += rpc) farfree(im->row[j]);
            farfree(im->row); free(im);
            return NULL;
        }
        memset(blk, fv, (unsigned)((long)n * bpr));
        for (j = 0; j < n; j++) im->row[i + j] = blk + (unsigned)j * bpr;
    }
    if (!packed && fill == C_NONE) im->trans = 1;
    return im;
}

void img_free(IMAGE *im)
{
    int i;
    if (!im) return;
    if (!im->ems) for (i = 0; i < im->h; i += im->rpc) farfree(im->row[i]);
    farfree(im->row);
    free(im);
}

int img_get(IMAGE *im, int x, int y)
{
    BYTE v;
    if (x < 0 || y < 0 || x >= im->w || y >= im->h) return C_NONE;
    if (!im->packed) return im->row[y][x];
    v = im->row[y][x >> 1];
    return (x & 1) ? (v & 15) : (v >> 4);
}

void img_set(IMAGE *im, int x, int y, int c)
{
    BYTE far *p;
    if (x < 0 || y < 0 || x >= im->w || y >= im->h) return;
    if (!im->packed) { im->row[y][x] = (BYTE)c; return; }
    if (c == C_NONE) return;
    p = &im->row[y][x >> 1];
    if (x & 1) *p = (*p & 0xF0) | (c & 15);
    else *p = (*p & 0x0F) | ((c & 15) << 4);
}

IMAGE *img_copy(IMAGE *s, int x, int y, int w, int h)
{
    IMAGE *d;
    int i, j;
    if (!s) return NULL;
    d = img_new(w, h, s->packed, 0);
    if (!d) return NULL;
    d->trans = s->trans;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) img_set(d, i, j, img_get(s, x + i, y + j));
    return d;
}

/* ------------------------------------------------------------ colour matching */
int pal_nearest(int r, int g, int b)
{
    int i, best = 0;
    long d, bd = 0x7FFFFFFFL, dr, dg, db;
    for (i = 0; i < 16; i++) {
        dr = r - winpal[i][0]; dg = g - winpal[i][1]; db = b - winpal[i][2];
        d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int exact(int r, int g, int b)
{
    int i;
    for (i = 0; i < 16; i++)
        if (winpal[i][0] == r && winpal[i][1] == g && winpal[i][2] == b) return i;
    return -1;
}

static int dith(int r, int g, int b, int x, int y)
{
    int o, i;
    if (!nearcache) {
        nearcache = (BYTE far *)farmalloc(4096L);
        if (!nearcache) return pal_nearest(r, g, b);
        for (i = 0; i < 4096; i++)
            nearcache[i] = pal_nearest(((i >> 8) & 15) * 17, ((i >> 4) & 15) * 17, (i & 15) * 17);
    }
    o = ((int)bayer[(y & 3) * 4 + (x & 3)] - 8) * 5;
    r += o; g += o; b += o;
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return nearcache[((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)];
}

/* ------------------------------------------------------------ BMP reader */
static WORD rd16(BYTE *p) { return p[0] | (p[1] << 8); }
static long rd32(BYTE *p) { return (long)rd16(p) | ((long)rd16(p + 2) << 16); }

int bmp_open(BMPREAD *b, const char *path)
{
    BYTE h[64];
    long hs, comp, used;
    int i, esz;
    memset(b, 0, sizeof(BMPREAD));
    b->f = fopen(path, "rb");
    if (!b->f) return 0;
    if (fread(h, 1, 18, b->f) != 18 || h[0] != 'B' || h[1] != 'M') goto bad;
    b->dataofs = rd32(h + 10);
    hs = rd32(h + 14);
    if (hs == 12) {
        if (fread(h + 18, 1, 8, b->f) != 8) goto bad;
        b->w = rd16(h + 18); b->h = rd16(h + 20); b->bpp = rd16(h + 24);
        comp = 0; used = 0; esz = 3;
    } else if (hs >= 40) {
        if (fread(h + 18, 1, 36, b->f) != 36) goto bad;
        b->w = (int)rd32(h + 18);
        b->h = (int)rd32(h + 22);
        b->bpp = rd16(h + 28);
        comp = rd32(h + 30);
        used = rd32(h + 46);
        esz = 4;
    } else goto bad;
    if (comp != 0) goto bad;
    if (b->h < 0) { b->h = -b->h; b->topdown = 1; }
    if (b->w <= 0 || b->h <= 0 || b->w > 1024 || b->h > 1024) goto bad;
    if (b->bpp != 1 && b->bpp != 4 && b->bpp != 8 && b->bpp != 24 && b->bpp != 32) goto bad;
    b->stride = (int)((((long)b->w * b->bpp + 31) / 32) * 4);
    if (b->bpp <= 8) {
        b->ncol = used ? (int)used : (1 << b->bpp);
        if (b->ncol > 256) b->ncol = 256;
        fseek(b->f, 14L + hs, SEEK_SET);
        for (i = 0; i < b->ncol; i++) {
            if (fread(h, 1, esz, b->f) != (unsigned)esz) goto bad;
            b->pal[i][0] = h[2]; b->pal[i][1] = h[1]; b->pal[i][2] = h[0];
        }
    }
    return 1;
bad:
    fclose(b->f);
    b->f = NULL;
    return 0;
}

int bmp_row(BMPREAD *b, int y, BYTE *out)
{
    static BYTE buf[4100];
    long fr;
    int x, n;
    if (!b->f || y < 0 || y >= b->h || b->stride > 4096) return 0;
    fr = b->topdown ? y : (b->h - 1 - y);
    fseek(b->f, b->dataofs + fr * b->stride, SEEK_SET);
    n = fread(buf, 1, b->stride, b->f);
    if (n < b->stride) memset(buf + n, 0, b->stride - n);
    switch (b->bpp) {
    case 1: for (x = 0; x < b->w; x++) out[x] = (buf[x >> 3] >> (7 - (x & 7))) & 1; break;
    case 4: for (x = 0; x < b->w; x++) out[x] = (x & 1) ? (buf[x >> 1] & 15) : (buf[x >> 1] >> 4); break;
    case 8: memcpy(out, buf, b->w); break;
    case 24:
        for (x = 0; x < b->w; x++) { out[x * 3] = buf[x * 3 + 2]; out[x * 3 + 1] = buf[x * 3 + 1]; out[x * 3 + 2] = buf[x * 3]; }
        break;
    case 32:
        for (x = 0; x < b->w; x++) { out[x * 3] = buf[x * 4 + 2]; out[x * 3 + 1] = buf[x * 4 + 1]; out[x * 3 + 2] = buf[x * 4]; }
        break;
    }
    return 1;
}

void bmp_close(BMPREAD *b)
{
    if (b->f) fclose(b->f);
    b->f = NULL;
}

IMAGE *img_load(const char *path)
{
    BMPREAD b;
    IMAGE *im;
    BYTE *row;
    int map[256], x, y, i, ex, alle = 1, packed, c;
    if (!bmp_open(&b, path)) return NULL;
    packed = ((long)b.w * b.h > 20000L);
    row = (BYTE *)malloc(b.w * 3 + 8);
    if (!row) { bmp_close(&b); return NULL; }
    im = img_new(b.w, b.h, packed, 0);
    if (!im) { free(row); bmp_close(&b); return NULL; }
    for (i = 0; i < 256; i++) map[i] = 0;
    if (b.bpp <= 8) {
        for (i = 0; i < b.ncol; i++) {
            if (b.bpp == 8 && i == 255 && b.pal[i][0] == 255 && b.pal[i][1] == 0 && b.pal[i][2] == 255) {
                map[i] = packed ? C_WHITE : C_NONE;
                continue;
            }
            ex = exact(b.pal[i][0], b.pal[i][1], b.pal[i][2]);
            if (ex < 0) { alle = 0; ex = pal_nearest(b.pal[i][0], b.pal[i][1], b.pal[i][2]); }
            map[i] = ex;
        }
    }
    for (y = 0; y < b.h; y++) {
        bmp_row(&b, y, row);
        for (x = 0; x < b.w; x++) {
            if (b.bpp <= 8) {
                i = row[x];
                if (alle || map[i] == C_NONE) c = map[i];
                else c = dith(b.pal[i][0], b.pal[i][1], b.pal[i][2], x, y);
            } else {
                ex = exact(row[x * 3], row[x * 3 + 1], row[x * 3 + 2]);
                c = ex >= 0 ? ex : dith(row[x * 3], row[x * 3 + 1], row[x * 3 + 2], x, y);
            }
            if (c == C_NONE) im->trans = 1;
            img_set(im, x, y, c);
        }
    }
    free(row);
    bmp_close(&b);
    return im;
}

static void wr16(FILE *f, WORD v) { fputc(v & 255, f); fputc(v >> 8, f); }
static void wr32(FILE *f, long v) { wr16(f, (WORD)(v & 0xFFFF)); wr16(f, (WORD)(v >> 16)); }

int img_save(IMAGE *im, const char *path)
{
    FILE *f;
    int stride, x, y, c, i;
    BYTE *row;
    if (!im) return 0;
    stride = (int)((((long)im->w * 4 + 31) / 32) * 4);
    row = (BYTE *)malloc(stride);
    if (!row) return 0;
    f = fopen(path, "wb");
    if (!f) { free(row); return 0; }
    fputc('B', f); fputc('M', f);
    wr32(f, 118L + (long)stride * im->h);
    wr32(f, 0);
    wr32(f, 118);
    wr32(f, 40); wr32(f, im->w); wr32(f, im->h);
    wr16(f, 1); wr16(f, 4);
    wr32(f, 0); wr32(f, (long)stride * im->h);
    wr32(f, 2835); wr32(f, 2835); wr32(f, 16); wr32(f, 16);
    for (i = 0; i < 16; i++) { fputc(winpal[i][2], f); fputc(winpal[i][1], f); fputc(winpal[i][0], f); fputc(0, f); }
    for (y = im->h - 1; y >= 0; y--) {
        memset(row, 0, stride);
        for (x = 0; x < im->w; x++) {
            c = img_get(im, x, y);
            if (c == C_NONE) c = C_WHITE;
            if (x & 1) row[x >> 1] |= c; else row[x >> 1] = c << 4;
        }
        fwrite(row, 1, stride, f);
    }
    i = ferror(f);
    fclose(f);
    free(row);
    return !i;
}

/* ------------------------------------------------------------ cached icons / system bitmaps */
#define NCACHE 128
static struct { char key[14]; IMAGE *im; } cache[NCACHE];
static int ncache;

static IMAGE *cached(const char *dir, const char *name)
{
    char key[14], path[96], fn[16];
    int i;
    IMAGE *im;
    if (!name || !*name) return NULL;
    key[0] = dir[0];
    str_ncpy(key + 1, name, 13);
    str_upper(key);
    for (i = 0; i < ncache; i++) if (!strcmp(cache[i].key, key)) return cache[i].im;
    str_ncpy(fn, name, 9);
    strcat(fn, ".BMP");
    path_join(path, g_home, dir);
    path_join(path, path, fn);
    img_alloc_ems = 1;
    im = img_load(path);
    img_alloc_ems = 0;
    if (ncache < NCACHE) { strcpy(cache[ncache].key, key); cache[ncache].im = im; ncache++; }
    return im;
}

IMAGE *icon_get(const char *name)
{
    IMAGE *im = cached("ICONS", name);
    if (!im) im = cached("ICONS", "APP");
    return im;
}

IMAGE *sysbmp(const char *name) { return cached("SYSTEM", name); }

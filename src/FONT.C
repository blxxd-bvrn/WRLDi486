/*
 * FONT.C - bitmap fonts (VGA ROM fonts, WRLD .WFN fonts) and scalable
 * stroked fonts (Borland .CHR).
 */
#include "wrld.h"

typedef struct {
    int h, asc, fixed, stride;
    BYTE far *bits;                 /* 256 * h * stride */
    BYTE w[256], ofs[256];
} BFONT;

typedef struct {
    int loaded, nch, first, cap, base, desc;
    BYTE far *data;                 /* whole file */
    unsigned far *offs;
    BYTE far *wid;
    BYTE far *strokes;
} SFONT;

const char *font_names[FNT_COUNT] = {
    "System", "Fixedsys", "Terminal", "Helv", "Small Fonts",
    "Triplex", "Sans Serif", "Gothic", "Script"
};
static const char *chr_files[4] = {"TRIP.CHR", "SANS.CHR", "GOTH.CHR", "LITT.CHR"};

static BFONT bf[5];
static SFONT sf[4];

static BYTE far *rom_font(int bh, int h)
{
    struct REGPACK r;
    BYTE far *src;
    BYTE far *d;
    r.r_ax = 0x1130;
    r.r_bx = bh << 8;
    intr(0x10, &r);
    src = (BYTE far *)MK_FP(r.r_es, r.r_bp);
    d = (BYTE far *)farmalloc(256L * h);
    if (d) memcpy(d, src, 256 * h);
    return d;
}

static void make_prop(BFONT *f, int space)
{
    int c, y, x, l, r;
    BYTE v;
    for (c = 0; c < 256; c++) {
        v = 0;
        for (y = 0; y < f->h; y++) v |= f->bits[c * f->h + y];
        if (!v) { f->ofs[c] = 0; f->w[c] = space; continue; }
        l = 0; while (!(v & (0x80 >> l))) l++;
        r = 7; while (!(v & (0x80 >> r))) r--;
        x = r - l + 1;
        f->ofs[c] = l;
        f->w[c] = x + 1;
    }
    f->ofs[' '] = 0; f->w[' '] = space;
}

/* characters missing from a .WFN font are taken from a ROM font (proportionally trimmed) */
static void wfn_fallback(BFONT *f, BYTE far *rom, int romh)
{
    int c, y, l, r, n = f->h * f->stride, off;
    BYTE v;
    off = (f->h - romh) / 2;
    if (off < 0) off = 0;
    for (c = 0; c < 256; c++) {
        BYTE far *g = f->bits + (unsigned)c * n;
        if (f->w[c]) continue;
        v = 0;
        for (y = 0; y < romh && y + off < f->h; y++) {
            g[(y + off) * f->stride] = rom[c * romh + y];
            v |= rom[c * romh + y];
        }
        if (!v) { f->w[c] = 4; continue; }
        l = 0; while (!(v & (0x80 >> l))) l++;
        r = 7; while (!(v & (0x80 >> r))) r--;
        for (y = 0; y < f->h; y++) g[y * f->stride] <<= l;
        f->w[c] = r - l + 2;
    }
}

static int load_wfn(BFONT *f, const char *name)
{
    char path[96];
    FILE *fp;
    BYTE hd[9];
    int i, first, count, n;
    path_join(path, g_home, "FONTS");
    path_join(path, path, name);
    fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fread(hd, 1, 9, fp) != 9 || memcmp(hd, "WFN1", 4)) { fclose(fp); return 0; }
    f->h = hd[4]; f->asc = hd[5]; first = hd[6]; count = hd[7]; f->stride = hd[8];
    if (count == 0) count = 256;
    n = f->h * f->stride;
    f->bits = (BYTE far *)farmalloc(256L * n);
    if (!f->bits) { fclose(fp); return 0; }
    memset(f->bits, 0, 256 * n);
    for (i = 0; i < 256; i++) { f->w[i] = 0; f->ofs[i] = 0; }
    for (i = 0; i < count && first + i < 256; i++) {
        int c = fgetc(fp);
        if (c == EOF) break;
        f->w[first + i] = c;
        fread(f->bits + (unsigned)(first + i) * n, 1, n, fp);
    }
    f->fixed = 0;
    fclose(fp);
    return 1;
}

int font_init(void)
{
    BYTE far *f16 = rom_font(6, 16);
    BYTE far *f14 = rom_font(2, 14);
    BYTE far *f8 = rom_font(3, 8);
    if (!f16 || !f14 || !f8) return 0;
    if (load_wfn(&bf[FNT_SYSTEM], "SYSTEM.WFN")) wfn_fallback(&bf[FNT_SYSTEM], f16, 16);
    else {
        bf[FNT_SYSTEM].h = 16; bf[FNT_SYSTEM].asc = 12; bf[FNT_SYSTEM].stride = 1;
        bf[FNT_SYSTEM].bits = f16;
        make_prop(&bf[FNT_SYSTEM], 5);
    }
    bf[FNT_FIXED].h = 16; bf[FNT_FIXED].asc = 12; bf[FNT_FIXED].fixed = 1; bf[FNT_FIXED].stride = 1;
    bf[FNT_FIXED].bits = f16;
    bf[FNT_TERMINAL].h = 14; bf[FNT_TERMINAL].asc = 11; bf[FNT_TERMINAL].fixed = 1; bf[FNT_TERMINAL].stride = 1;
    bf[FNT_TERMINAL].bits = f14;
    if (load_wfn(&bf[FNT_SANS], "SANS.WFN")) wfn_fallback(&bf[FNT_SANS], f14, 14);
    else {
        bf[FNT_SANS].h = 14; bf[FNT_SANS].asc = 11; bf[FNT_SANS].stride = 1;
        bf[FNT_SANS].bits = f14;
        make_prop(&bf[FNT_SANS], 4);
    }
    bf[FNT_SMALL].h = 8; bf[FNT_SMALL].asc = 7; bf[FNT_SMALL].fixed = 1; bf[FNT_SMALL].stride = 1;
    bf[FNT_SMALL].bits = f8;
    return 1;
}

static SFONT *get_sf(int id)
{
    SFONT *s = &sf[id - FNT_TRIPLEX];
    char path[96];
    FILE *fp;
    long len;
    BYTE far *d;
    unsigned hs;
    if (s->loaded) return s->data ? s : NULL;
    s->loaded = 1;
    path_join(path, g_home, "FONTS");
    path_join(path, path, chr_files[id - FNT_TRIPLEX]);
    fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0L, SEEK_END);
    len = ftell(fp);
    fseek(fp, 0L, SEEK_SET);
    if (len < 0x90 || len > 30000L) { fclose(fp); return NULL; }
    d = (BYTE far *)farmalloc(len);
    if (!d) { fclose(fp); return NULL; }
    fread(d, 1, (unsigned)len, fp);
    fclose(fp);
    hs = 0x80;
    if (d[hs] != '+') { farfree(d); return NULL; }
    s->data = d;
    s->nch = d[hs + 1] | (d[hs + 2] << 8);
    s->first = d[hs + 4];
    s->cap = (signed char)d[hs + 8];
    s->base = (signed char)d[hs + 9];
    s->desc = (signed char)d[hs + 10];
    s->offs = (unsigned far *)(d + hs + 16);
    s->wid = d + hs + 16 + s->nch * 2;
    s->strokes = d + hs + (d[hs + 5] | (d[hs + 6] << 8));
    return s;
}

static int sf_size(int font)
{
    int sz = (font >> 8) & 0xFF;
    return sz ? sz : 24;
}

/* scale factor * 256 */
static long sf_scale(SFONT *s, int font)
{
    int span = s->cap - s->desc;
    if (span <= 0) span = 1;
    return (long)sf_size(font) * 256L / span;
}

int font_stroked(int font) { return (font & 31) >= FNT_TRIPLEX && (font & 31) < FNT_COUNT; }
int font_isfixed(int font) { int id = font & 31; return id < 5 && bf[id].fixed; }

int t_height(int font)
{
    int id = font & 31;
    if (id >= FNT_TRIPLEX) return sf_size(font) + 2;
    return bf[id].h;
}

int t_ascent(int font)
{
    int id = font & 31;
    SFONT *s;
    if (id >= FNT_TRIPLEX) {
        s = get_sf(id);
        if (!s) return sf_size(font);
        return (int)(((long)s->cap * sf_scale(s, font)) >> 8) + 1;
    }
    return bf[id].asc;
}

int t_charw(int font, int ch)
{
    int id = font & 31, w;
    SFONT *s;
    ch &= 255;
    if (id >= FNT_TRIPLEX) {
        s = get_sf(id);
        if (!s) return 8;
        if (ch < s->first || ch >= s->first + s->nch) return (int)((10L * sf_scale(s, font)) >> 8);
        w = (int)(((long)s->wid[ch - s->first] * sf_scale(s, font)) >> 8);
        if (font & FS_BOLD) w++;
        return w;
    }
    w = bf[id].fixed ? 8 : bf[id].w[ch];
    if ((font & FS_BOLD) && !bf[id].fixed) w++;
    return w;
}

int t_widthn(int font, const char *s, int n)
{
    int w = 0;
    while (n-- > 0 && *s) w += t_charw(font, (unsigned char)*s++);
    return w;
}

int t_width(int font, const char *s) { return t_widthn(font, s, 32767); }

int t_width_amp(int font, const char *s)
{
    int w = 0;
    while (*s) {
        if (*s == '&' && s[1] && s[1] != '&') { s++; continue; }
        if (*s == '&' && s[1] == '&') s++;
        w += t_charw(font, (unsigned char)*s++);
    }
    return w;
}

static int st_c, st_bold;
static long st_sc;

static void stroke_char(SFONT *s, int x, int y, int ch)
{
    BYTE far *p;
    int op, sx0, sy0, cx = 0, cy = 0, nx, ny, guard = 0;
    if (ch < s->first || ch >= s->first + s->nch) return;
    p = s->strokes + s->offs[ch - s->first];
    for (;;) {
        op = ((p[0] & 0x80) ? 2 : 0) | ((p[1] & 0x80) ? 1 : 0);
        sx0 = p[0] & 0x7F; if (sx0 & 0x40) sx0 -= 128;
        sy0 = p[1] & 0x7F; if (sy0 & 0x40) sy0 -= 128;
        p += 2;
        if (op == 0 || ++guard > 400) break;
        nx = x + (int)(((long)sx0 * st_sc) >> 8);
        ny = y - (int)(((long)sy0 * st_sc) >> 8);
        if (op == 3) {
            g_line(cx, cy, nx, ny, st_c);
            if (st_bold) g_line(cx + 1, cy, nx + 1, ny, st_c);
        }
        cx = nx; cy = ny;
    }
}

void g_char(int x, int y, int ch, int font, int c)
{
    int id = font & 31, row, w, sh;
    unsigned bits;
    BFONT *f;
    BYTE far *g;
    SFONT *s;
    ch &= 255;
    if (id >= FNT_TRIPLEX) {
        s = get_sf(id);
        if (!s) return;
        st_sc = sf_scale(s, font);
        st_c = c; st_bold = (font & FS_BOLD) != 0;
        stroke_char(s, x, y + t_ascent(font), ch);
        return;
    }
    f = &bf[id];
    w = f->fixed ? 8 : f->w[ch];
    if (!g_visible(x, y, w + 2, f->h)) return;
    g = f->bits + (unsigned)ch * f->h * f->stride;
    for (row = 0; row < f->h; row++) {
        if (f->stride == 2) bits = (g[row * 2] << 8) | g[row * 2 + 1];
        else bits = g[row] << 8;
        if (!bits) continue;
        if (!f->fixed) bits <<= f->ofs[ch];
        sh = (font & FS_ITALIC) ? (f->asc - row) / 4 : 0;
        if (font & FS_BOLD) bits |= bits >> 1;
        g_bits(x + sh, y + row, bits, w + 1, c);
    }
}

void g_textn(int x, int y, const char *s, int n, int font, int c)
{
    int x0 = x, w;
    while (n-- > 0 && *s) {
        w = t_charw(font, (unsigned char)*s);
        g_char(x, y, (unsigned char)*s, font, c);
        x += w;
        s++;
    }
    if (font & FS_ULINE) g_hline(x0, y + t_ascent(font) + 1, x - x0, c);
}

void g_text(int x, int y, const char *s, int font, int c) { g_textn(x, y, s, 32767, font, c); }

void g_text_amp(int x, int y, const char *s, int font, int c)
{
    int w, ul;
    while (*s) {
        ul = 0;
        if (*s == '&' && s[1] && s[1] != '&') { s++; ul = 1; }
        else if (*s == '&' && s[1] == '&') s++;
        w = t_charw(font, (unsigned char)*s);
        g_char(x, y, (unsigned char)*s, font, c);
        if (ul) g_hline(x, y + t_ascent(font) + 1, w - ((font & 31) == FNT_SYSTEM ? 1 : 0), c);
        x += w;
        s++;
    }
}

void g_textc(int x, int y, int w, const char *s, int font, int c)
{
    g_text(x + (w - t_width(font, s)) / 2, y, s, font, c);
}

/* word-wrapped text; returns total height */
int g_textwrap(int x, int y, int w, const char *s, int font, int c, int draw)
{
    int h = t_height(font), yy = y, n, last, lw;
    const char *p;
    while (*s) {
        n = 0; last = -1; lw = 0;
        p = s;
        while (p[n] && p[n] != '\n') {
            lw += t_charw(font, (unsigned char)p[n]);
            if (p[n] == ' ') last = n;
            if (lw > w && n > 0) break;
            n++;
        }
        if (p[n] && p[n] != '\n' && last > 0) n = last;
        if (draw) g_textn(x, yy, s, n, font, c);
        yy += h;
        s += n;
        if (*s == '\n' || *s == ' ') s++;
    }
    return yy - y;
}

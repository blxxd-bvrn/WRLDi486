/* UTIL.C - rectangles, strings, paths, time, logging */
#include "wrld.h"
#include <stdarg.h>
#include <ctype.h>

char g_home[80] = "C:\\WRLD";

void r_set(RECT *r, int l, int t, int w, int h)
{
    r->l = l; r->t = t; r->r = l + w; r->b = t + h;
}

int r_inter(RECT *d, const RECT *a, const RECT *b)
{
    RECT t;
    t.l = a->l > b->l ? a->l : b->l;
    t.t = a->t > b->t ? a->t : b->t;
    t.r = a->r < b->r ? a->r : b->r;
    t.b = a->b < b->b ? a->b : b->b;
    if (t.r <= t.l || t.b <= t.t) { t.r = t.l; t.b = t.t; *d = t; return 0; }
    *d = t;
    return 1;
}

void r_union(RECT *d, const RECT *a, const RECT *b)
{
    RECT t;
    if (r_empty(a)) { *d = *b; return; }
    if (r_empty(b)) { *d = *a; return; }
    t.l = a->l < b->l ? a->l : b->l;
    t.t = a->t < b->t ? a->t : b->t;
    t.r = a->r > b->r ? a->r : b->r;
    t.b = a->b > b->b ? a->b : b->b;
    *d = t;
}

int r_in(const RECT *r, int x, int y)
{
    return x >= r->l && x < r->r && y >= r->t && y < r->b;
}

int r_empty(const RECT *r)
{
    return r->r <= r->l || r->b <= r->t;
}

void r_off(RECT *r, int dx, int dy)
{
    r->l += dx; r->r += dx; r->t += dy; r->b += dy;
}

int r_contains(const RECT *o, const RECT *i)
{
    return i->l >= o->l && i->t >= o->t && i->r <= o->r && i->b <= o->b;
}

long tick_ms(void)
{
    static long lastraw = 0, wrap = 0;
    long raw = *(long far *)MK_FP(0x40, 0x6C);
    if (raw < lastraw) wrap += 1573040L;          /* midnight roll-over */
    lastraw = raw;
    return (raw + wrap) * 55L;
}

char *str_ncpy(char *d, const char *s, int n)
{
    int i = 0;
    if (n <= 0) return d;
    if (s) while (s[i] && i < n - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
    return d;
}

int str_icmp(const char *a, const char *b)
{
    int ca, cb;
    for (;;) {
        ca = toupper((unsigned char)*a); cb = toupper((unsigned char)*b);
        if (ca != cb) return ca - cb;
        if (!ca) return 0;
        a++; b++;
    }
}

void str_upper(char *s)
{
    while (*s) { *s = toupper((unsigned char)*s); s++; }
}

void path_join(char *out, const char *dir, const char *name)
{
    int n;
    char tmp[128];
    str_ncpy(tmp, dir, 100);
    n = strlen(tmp);
    if (n > 0 && tmp[n - 1] != '\\' && tmp[n - 1] != ':') { tmp[n++] = '\\'; tmp[n] = 0; }
    strncat(tmp, name, 127 - n);
    strcpy(out, tmp);
}

const char *path_file(const char *p)
{
    const char *s = p, *q;
    for (q = p; *q; q++) if (*q == '\\' || *q == ':' || *q == '/') s = q + 1;
    return s;
}

void path_ext(char *out, const char *p)
{
    const char *f = path_file(p);
    const char *d = strrchr(f, '.');
    if (!d) { out[0] = 0; return; }
    str_ncpy(out, d + 1, 4);
    str_upper(out);
}

void wlog(const char *fmt, ...)
{
    FILE *f;
    va_list ap;
    char path[96];
    path_join(path, g_home, "WRLD.LOG");
    f = fopen(path, "a");
    if (!f) return;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

int key_altletter(int key)
{
    static char row1[] = "QWERTYUIOP";
    static char row2[] = "ASDFGHJKL";
    static char row3[] = "ZXCVBNM";
    int sc;
    if (key < K_EXT) return 0;
    sc = key - K_EXT;
    if (sc >= 0x10 && sc <= 0x19) return row1[sc - 0x10];
    if (sc >= 0x1E && sc <= 0x26) return row2[sc - 0x1E];
    if (sc >= 0x2C && sc <= 0x32) return row3[sc - 0x2C];
    if (sc >= 0x78 && sc <= 0x80) return '1' + (sc - 0x78);
    if (sc == 0x81) return '0';
    return 0;
}

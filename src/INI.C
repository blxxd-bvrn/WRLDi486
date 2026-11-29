/* INI.C - Windows style .INI profile files */
#include "wrld.h"
#include <ctype.h>

INI *cfg;

static int add_line(INI *ini, int at, const char *s)
{
    char *d;
    int i;
    if (ini->n >= ini->cap) {
        int nc = ini->cap ? ini->cap * 2 : 64;
        char **nl = (char **)realloc(ini->line, nc * sizeof(char *));
        if (!nl) return 0;
        ini->line = nl; ini->cap = nc;
    }
    d = (char *)malloc(strlen(s) + 1);
    if (!d) return 0;
    strcpy(d, s);
    for (i = ini->n; i > at; i--) ini->line[i] = ini->line[i - 1];
    ini->line[at] = d;
    ini->n++;
    ini->dirty = 1;
    return 1;
}

static void del_line(INI *ini, int at)
{
    int i;
    free(ini->line[at]);
    for (i = at; i < ini->n - 1; i++) ini->line[i] = ini->line[i + 1];
    ini->n--;
    ini->dirty = 1;
}

INI *ini_open(const char *path)
{
    INI *ini = (INI *)calloc(1, sizeof(INI));
    FILE *f;
    char buf[256];
    int n;
    if (!ini) return NULL;
    str_ncpy(ini->path, path, sizeof(ini->path));
    f = fopen(path, "r");
    if (f) {
        while (fgets(buf, sizeof(buf), f)) {
            n = strlen(buf);
            while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
            add_line(ini, ini->n, buf);
        }
        fclose(f);
    }
    ini->dirty = 0;
    return ini;
}

void ini_save(INI *ini)
{
    FILE *f;
    int i;
    if (!ini) return;
    f = fopen(ini->path, "w");
    if (!f) return;
    for (i = 0; i < ini->n; i++) { fputs(ini->line[i], f); fputc('\n', f); }
    fclose(f);
    ini->dirty = 0;
}

void ini_close(INI *ini)
{
    int i;
    if (!ini) return;
    if (ini->dirty) ini_save(ini);
    for (i = 0; i < ini->n; i++) free(ini->line[i]);
    if (ini->line) free(ini->line);
    free(ini);
}

static int is_sec(const char *l, const char *sec)
{
    int n = strlen(sec), i;
    while (*l == ' ') l++;
    if (*l != '[') return 0;
    l++;
    for (i = 0; i < n; i++) if (toupper((unsigned char)l[i]) != toupper((unsigned char)sec[i])) return 0;
    return l[n] == ']';
}

static int find_sec(INI *ini, const char *sec)
{
    int i;
    for (i = 0; i < ini->n; i++) if (is_sec(ini->line[i], sec)) return i;
    return -1;
}

static int key_match(const char *l, const char *key)
{
    int n = strlen(key), i;
    for (i = 0; i < n; i++) if (toupper((unsigned char)l[i]) != toupper((unsigned char)key[i])) return 0;
    while (l[i] == ' ') i++;
    return l[i] == '=' ? i + 1 : 0;
}

static int find_key(INI *ini, const char *sec, const char *key, int *valofs)
{
    int s = find_sec(ini, sec), i, k;
    if (s < 0) return -1;
    for (i = s + 1; i < ini->n; i++) {
        const char *l = ini->line[i];
        while (*l == ' ') l++;
        if (*l == '[') break;
        k = key_match(l, key);
        if (k) { *valofs = k + (int)(l - ini->line[i]); return i; }
    }
    return -1;
}

const char *ini_get(INI *ini, const char *sec, const char *key, const char *def)
{
    int vo, i;
    if (!ini) return def;
    i = find_key(ini, sec, key, &vo);
    if (i < 0) return def;
    return ini->line[i] + vo;
}

int ini_getint(INI *ini, const char *sec, const char *key, int def)
{
    const char *v = ini_get(ini, sec, key, NULL);
    if (!v || !*v) return def;
    return atoi(v);
}

void ini_set(INI *ini, const char *sec, const char *key, const char *val)
{
    char buf[256];
    int vo, i, s;
    if (!ini) return;
    sprintf(buf, "%.60s=%.180s", key, val ? val : "");
    i = find_key(ini, sec, key, &vo);
    if (i >= 0) {
        if (!strcmp(ini->line[i] + vo, val ? val : "")) return;
        del_line(ini, i);
        add_line(ini, i, buf);
        return;
    }
    s = find_sec(ini, sec);
    if (s < 0) {
        char h[80];
        if (ini->n && ini->line[ini->n - 1][0]) add_line(ini, ini->n, "");
        sprintf(h, "[%.70s]", sec);
        add_line(ini, ini->n, h);
        add_line(ini, ini->n, buf);
        return;
    }
    for (i = s + 1; i < ini->n; i++) {
        const char *l = ini->line[i];
        while (*l == ' ') l++;
        if (*l == '[') break;
    }
    while (i > s + 1 && !ini->line[i - 1][0]) i--;
    add_line(ini, i, buf);
}

void ini_setint(INI *ini, const char *sec, const char *key, int v)
{
    char b[16];
    sprintf(b, "%d", v);
    ini_set(ini, sec, key, b);
}

void ini_delsec(INI *ini, const char *sec)
{
    int s = find_sec(ini, sec);
    if (s < 0) return;
    del_line(ini, s);
    while (s < ini->n) {
        const char *l = ini->line[s];
        while (*l == ' ') l++;
        if (*l == '[') break;
        del_line(ini, s);
    }
}

void ini_delkey(INI *ini, const char *sec, const char *key)
{
    int vo, i = find_key(ini, sec, key, &vo);
    if (i >= 0) del_line(ini, i);
}

int ini_keys(INI *ini, const char *sec, char **keys, int max)
{
    int s = find_sec(ini, sec), i, n = 0;
    if (s < 0) return 0;
    for (i = s + 1; i < ini->n && n < max; i++) {
        const char *l = ini->line[i];
        while (*l == ' ') l++;
        if (*l == '[') break;
        if (!*l || *l == ';' || !strchr(l, '=')) continue;
        keys[n++] = ini->line[i];
    }
    return n;
}

/* ------------------------------------------------------------ clipboard */
static char far *clip_txt;
static unsigned clip_len;
static IMAGE *clip_img;

void clip_settext(const char far *s, unsigned n)
{
    if (clip_txt) farfree(clip_txt);
    clip_txt = NULL; clip_len = 0;
    if (!s || !n) return;
    clip_txt = (char far *)farmalloc((long)n + 1);
    if (!clip_txt) return;
    memcpy(clip_txt, s, n);
    clip_txt[n] = 0;
    clip_len = n;
}

char far *clip_gettext(unsigned *n)
{
    *n = clip_len;
    return clip_txt;
}

void clip_setimage(IMAGE *im)
{
    if (clip_img) img_free(clip_img);
    clip_img = im;
}

IMAGE *clip_getimage(void) { return clip_img; }

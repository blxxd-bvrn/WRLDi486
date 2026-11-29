/*
 * MUSIC.C - Classic WRLD Music Maker engine: song model, .WMM project
 * files, Standard MIDI File import/export, FM presets and the playback
 * sequencer with routing to MIDI (MPU-401), FM (OPL2) or the PC speaker.
 */
#include "wrld.h"
#include "music.h"
#include <ctype.h>

MPLAY mp;
int mm_device;
char *gm_names[128];
char *drum_names[128];

/* ------------------------------------------------------------ FM presets */
typedef struct { char *name; BYTE r[11]; BYTE fixed, fixkey; } PRESET;
static PRESET presets[] = {
    {"Grand Piano",  {0x01, 0x01, 0x4F, 0x00, 0xF1, 0xD2, 0x53, 0x74, 0x00, 0x00, 0x06}, 0, 0},
    {"E-Piano",      {0x01, 0x01, 0x22, 0x00, 0xF2, 0xF3, 0x34, 0x45, 0x00, 0x00, 0x04}, 0, 0},
    {"Organ",        {0x31, 0x21, 0x1C, 0x00, 0xF0, 0xF0, 0x0F, 0x0F, 0x00, 0x00, 0x01}, 0, 0},
    {"Guitar",       {0x03, 0x01, 0x12, 0x00, 0xF3, 0xF2, 0x25, 0x36, 0x00, 0x00, 0x06}, 0, 0},
    {"Bass",         {0x21, 0x21, 0x15, 0x00, 0xF3, 0xF4, 0x14, 0x26, 0x00, 0x00, 0x0A}, 0, 0},
    {"Acid Bass",    {0x22, 0x21, 0x0B, 0x00, 0xF6, 0xF3, 0x36, 0x37, 0x01, 0x00, 0x0C}, 0, 0},
    {"Strings",      {0x61, 0x21, 0x1B, 0x00, 0x71, 0x81, 0x25, 0x15, 0x00, 0x00, 0x0C}, 0, 0},
    {"Brass",        {0x21, 0x21, 0x1A, 0x00, 0x75, 0x85, 0x15, 0x16, 0x00, 0x00, 0x0C}, 0, 0},
    {"Flute",        {0x62, 0x61, 0x2D, 0x00, 0x75, 0x76, 0x07, 0x07, 0x00, 0x00, 0x0E}, 0, 0},
    {"Bell",         {0x07, 0x01, 0x20, 0x00, 0xF5, 0xF5, 0x23, 0x24, 0x00, 0x00, 0x06}, 0, 0},
    {"Chip Lead",    {0x22, 0x21, 0x12, 0x00, 0xF2, 0xF2, 0x23, 0x24, 0x02, 0x02, 0x0A}, 0, 0},
    {"Square Lead",  {0x21, 0x21, 0x0E, 0x00, 0xF0, 0xF1, 0x0F, 0x1F, 0x03, 0x01, 0x0E}, 0, 0},
    {"Warm Pad",     {0x21, 0x22, 0x18, 0x00, 0x41, 0x51, 0x13, 0x15, 0x00, 0x01, 0x0C}, 0, 0},
    {"Marimba",      {0x05, 0x01, 0x1A, 0x00, 0xF8, 0xF6, 0x58, 0x58, 0x00, 0x00, 0x04}, 0, 0},
    {"Kick Drum",    {0x00, 0x00, 0x0B, 0x00, 0xA8, 0xD6, 0x4C, 0x4F, 0x00, 0x00, 0x00}, 1, 28},
    {"Snare Drum",   {0x0C, 0x01, 0x00, 0x00, 0xF8, 0xF8, 0xB5, 0xB5, 0x00, 0x00, 0x0E}, 1, 60},
    {"Closed Hat",   {0x0F, 0x0E, 0x00, 0x00, 0xFA, 0xFA, 0xF7, 0xF7, 0x00, 0x00, 0x0E}, 1, 96},
    {"Open Hat",     {0x0F, 0x0E, 0x00, 0x00, 0xF6, 0xF5, 0x53, 0x54, 0x00, 0x00, 0x0E}, 1, 96},
    {"Tom",          {0x01, 0x00, 0x0A, 0x00, 0xF8, 0xF6, 0x55, 0x55, 0x00, 0x00, 0x02}, 0, 0},
    {"Crash",        {0x0E, 0x0F, 0x00, 0x00, 0xF4, 0xF2, 0x32, 0x32, 0x00, 0x00, 0x0E}, 1, 84},
    {"Clap",         {0x0A, 0x02, 0x00, 0x00, 0xF9, 0xF8, 0xA6, 0xA6, 0x00, 0x00, 0x0E}, 1, 72},
    {"Zap",          {0x0A, 0x01, 0x00, 0x00, 0xF4, 0xF5, 0x0F, 0x46, 0x00, 0x00, 0x0E}, 0, 0}
};
#define NPRESET (sizeof(presets) / sizeof(presets[0]))
static int gm_family[16] = {0, 9, 2, 3, 4, 6, 6, 7, 7, 8, 10, 12, 12, 3, 13, 21};

int mm_npresets(void) { return NPRESET; }
const char *mm_preset_name(int i) { return (i >= 0 && i < (int)NPRESET) ? presets[i].name : ""; }

void mm_preset(int i, MSOUND *d)
{
    if (i < 0 || i >= (int)NPRESET) i = 0;
    str_ncpy(d->name, presets[i].name, 16);
    memcpy(d->r, presets[i].r, 11);
    d->fixed = presets[i].fixed;
    d->fixkey = presets[i].fixkey;
}

static int drum_preset(int key, int *fk)
{
    *fk = -1;
    switch (key) {
    case 35: case 36: return 14;
    case 38: case 40: return 15;
    case 37: case 39: return 20;
    case 42: case 44: return 16;
    case 46: return 17;
    case 49: case 52: case 55: case 57: return 19;
    case 51: case 53: case 59: return 17;
    case 41: case 43: case 45: case 47: case 48: case 50:
        *fk = 24 + (key - 41) * 2;
        return 18;
    }
    return 16;
}

/* ------------------------------------------------------------ names */
static char *dupstr(const char *s)
{
    char *d = (char *)malloc(strlen(s) + 1);
    if (d) strcpy(d, s);
    return d;
}

int mm_loadnames(void)
{
    char path[96], line[64];
    FILE *f;
    int i = 0, n, d;
    if (gm_names[0]) return 1;
    path_join(path, g_home, "DATA\\GMNAMES.TXT");
    f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            n = strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
            if (!n) continue;
            if (i < 128) { gm_names[i++] = dupstr(line); continue; }
            d = atoi(line);
            if (d > 0 && d < 128 && strchr(line, ' ')) drum_names[d] = dupstr(strchr(line, ' ') + 1);
        }
        fclose(f);
    }
    for (; i < 128; i++) { sprintf(line, "Program %d", i + 1); gm_names[i] = dupstr(line); }
    return 1;
}

void key_name(int key, char *out)
{
    static char *nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    sprintf(out, "%s%d", nm[key % 12], key / 12 - 1);
}

int parse_key(const char *s)
{
    static int base[7] = {9, 11, 0, 2, 4, 5, 7};
    int n, oct;
    while (*s == ' ') s++;
    if (isdigit((unsigned char)*s)) return atoi(s);
    n = toupper((unsigned char)*s) - 'A';
    if (n < 0 || n > 6) return -1;
    n = base[n];
    s++;
    if (*s == '#') { n++; s++; }
    else if (*s == 'b') { n--; s++; }
    if (!*s) return -1;
    oct = atoi(s);
    n += (oct + 1) * 12;
    if (n < 0 || n > 127) return -1;
    return n;
}

/* ------------------------------------------------------------ model */
static void far *frealloc(void far *p, long n) { return p ? farrealloc(p, n) : farmalloc(n); }

int mm_addnote(MPAT *p, int ch, int start, int len, int key, int vel)
{
    MNOTE far *nn;
    if (p->nn >= MM_MAXN) return -1;
    if (p->nn >= p->cap) {
        int nc = p->cap ? p->cap * 2 : 32;
        if (nc > MM_MAXN) nc = MM_MAXN;
        nn = (MNOTE far *)frealloc(p->n, (long)nc * sizeof(MNOTE));
        if (!nn) return -1;
        p->n = nn; p->cap = nc;
    }
    nn = &p->n[p->nn];
    nn->ch = ch; nn->key = key; nn->vel = vel; nn->sel = 0;
    nn->start = start; nn->len = len < 1 ? 1 : len;
    return p->nn++;
}

void mm_delnote(MPAT *p, int i)
{
    if (i < 0 || i >= p->nn) return;
    if (i < p->nn - 1) memmove(&p->n[i], &p->n[i + 1], (unsigned)(p->nn - 1 - i) * sizeof(MNOTE));
    p->nn--;
}

int mm_tpbar(MSONG *s) { return s->bpb * MM_TPB; }

int mm_patbars(MSONG *s, int pi)
{
    int spb = s->bpb * 4, b;
    if (pi < 0 || pi >= s->npat) return 1;
    b = (s->pat[pi].len + spb - 1) / spb;
    return b < 1 ? 1 : b;
}

int mm_newpattern(MSONG *s, const char *name, int len)
{
    MPAT *p;
    if (s->npat >= MM_PAT) return -1;
    p = &s->pat[s->npat];
    memset(p, 0, sizeof(MPAT));
    if (name) str_ncpy(p->name, name, 16);
    else sprintf(p->name, "Pattern %d", s->npat + 1);
    p->len = len > 0 ? len : s->bpb * 4;
    s->dirty = 1;
    return s->npat++;
}

int mm_clonepattern(MSONG *s, int i)
{
    int k, j;
    if (i < 0 || i >= s->npat) return -1;
    k = mm_newpattern(s, NULL, s->pat[i].len);
    if (k < 0) return -1;
    sprintf(s->pat[k].name, "%.12s+", s->pat[i].name);
    for (j = 0; j < s->pat[i].nn; j++) {
        MNOTE far *n = &s->pat[i].n[j];
        mm_addnote(&s->pat[k], n->ch, n->start, n->len, n->key, n->vel);
    }
    return k;
}

void mm_delpattern(MSONG *s, int i)
{
    int k;
    if (i < 0 || i >= s->npat || s->npat <= 1) return;
    if (s->pat[i].n) farfree(s->pat[i].n);
    for (k = i; k < s->npat - 1; k++) s->pat[k] = s->pat[k + 1];
    s->npat--;
    for (k = 0; k < s->nblk; ) {
        if (s->blk[k].pat == i) { s->blk[k] = s->blk[--s->nblk]; continue; }
        if (s->blk[k].pat > i) s->blk[k].pat--;
        k++;
    }
    s->dirty = 1;
}

int mm_addchannel(MSONG *s, const char *name, int type, int prog, int key)
{
    MCHAN *c;
    if (s->nch >= MM_CH) return -1;
    c = &s->ch[s->nch];
    memset(c, 0, sizeof(MCHAN));
    str_ncpy(c->name, name, 16);
    c->type = type; c->prog = prog; c->key = key;
    c->vol = 100; c->pan = 64; c->snd = 0;
    s->dirty = 1;
    return s->nch++;
}

void mm_delchannel(MSONG *s, int ci)
{
    int p, i;
    if (ci < 0 || ci >= s->nch || s->nch <= 1) return;
    for (p = 0; p < s->npat; p++)
        for (i = 0; i < s->pat[p].nn; ) {
            if (s->pat[p].n[i].ch == ci) { mm_delnote(&s->pat[p], i); continue; }
            if (s->pat[p].n[i].ch > ci) s->pat[p].n[i].ch--;
            i++;
        }
    for (i = ci; i < s->nch - 1; i++) s->ch[i] = s->ch[i + 1];
    s->nch--;
    s->dirty = 1;
}

void mm_swapchannels(MSONG *s, int a, int b)
{
    MCHAN t;
    int p, i;
    if (a < 0 || b < 0 || a >= s->nch || b >= s->nch || a == b) return;
    t = s->ch[a]; s->ch[a] = s->ch[b]; s->ch[b] = t;
    for (p = 0; p < s->npat; p++)
        for (i = 0; i < s->pat[p].nn; i++) {
            if (s->pat[p].n[i].ch == a) s->pat[p].n[i].ch = b;
            else if (s->pat[p].n[i].ch == b) s->pat[p].n[i].ch = a;
        }
    s->dirty = 1;
}

long mm_songend(MSONG *s)
{
    long e = 0, x;
    int i;
    for (i = 0; i < s->nblk; i++) {
        x = ((long)s->blk[i].bar + mm_patbars(s, s->blk[i].pat)) * mm_tpbar(s);
        if (x > e) e = x;
    }
    for (i = 0; i < s->nclip; i++) {
        x = ((long)s->clip[i].bar + mm_clipbars(s, i)) * mm_tpbar(s);
        if (x > e) e = x;
    }
    return e;
}

int mm_blockat(MSONG *s, int trk, int bar)
{
    int i;
    for (i = s->nblk - 1; i >= 0; i--)
        if (s->blk[i].trk == trk && bar >= (int)s->blk[i].bar && bar < (int)s->blk[i].bar + mm_patbars(s, s->blk[i].pat)) return i;
    return -1;
}

/* ------------------------------------------------------------ audio clips (vocals) */
int mm_clipbars(MSONG *s, int ci)
{
    MCLIP *c = &s->clip[ci];
    long den;
    int b;
    if (!c->rate || c->frames <= 0) return 1;
    den = 60L * c->rate * s->bpb;
    b = (int)((c->frames * s->tempo + den - 1) / den);
    return b < 1 ? 1 : b;
}

int mm_clipat(MSONG *s, int trk, int bar)
{
    int i;
    for (i = s->nclip - 1; i >= 0; i--)
        if (s->clip[i].trk == trk && bar >= (int)s->clip[i].bar && bar < (int)s->clip[i].bar + mm_clipbars(s, i)) return i;
    return -1;
}

void mm_clip_refresh(MSONG *s, int ci)
{
    FILE *f = fopen(s->clip[ci].file, "rb");
    WAVINFO wi;
    s->clip[ci].frames = 0;
    if (!f) return;
    if (wav_info(f, &wi)) { s->clip[ci].frames = wi.frames; s->clip[ci].rate = wi.rate; }
    fclose(f);
}

int mm_addclip(MSONG *s, const char *file, int trk, int bar)
{
    MCLIP *c;
    if (s->nclip >= MM_CLIPS) return -1;
    c = &s->clip[s->nclip];
    memset(c, 0, sizeof(MCLIP));
    str_ncpy(c->file, file, 80);
    str_upper(c->file);
    c->trk = trk; c->bar = bar;
    mm_clip_refresh(s, s->nclip);
    s->dirty = 1;
    return s->nclip++;
}

void mm_delclip(MSONG *s, int ci)
{
    if (ci < 0 || ci >= s->nclip) return;
    s->clip[ci] = s->clip[--s->nclip];
    s->dirty = 1;
}
int mm_addsound(MSONG *s, int preset)
{
    if (s->nsnd >= MM_SND) return -1;
    mm_preset(preset, &s->snd[s->nsnd]);
    s->dirty = 1;
    return s->nsnd++;
}

static void defaults(MSONG *s)
{
    int i;
    strcpy(s->name, "Untitled");
    s->tempo = 120;
    s->bpb = 4;
    for (i = 0; i < MM_TRK; i++) sprintf(s->trkname[i], "Track %d", i + 1);
}

MSONG *mm_new(void)
{
    MSONG *s = (MSONG *)calloc(1, sizeof(MSONG));
    if (!s) return NULL;
    defaults(s);
    mm_addchannel(s, "Kick", MT_DRUM, 0, 36);
    mm_addchannel(s, "Snare", MT_DRUM, 0, 38);
    mm_addchannel(s, "Hi-Hat", MT_DRUM, 0, 42);
    mm_addchannel(s, "Bass", MT_GM, 33, 36);
    mm_addchannel(s, "Piano", MT_GM, 0, 60);
    mm_addchannel(s, "Lead", MT_FM, 0, 72);
    mm_addsound(s, 10);
    mm_addsound(s, 5);
    mm_addsound(s, 12);
    mm_addsound(s, 9);
    mm_newpattern(s, "Pattern 1", 16);
    s->dirty = 0;
    return s;
}

static void clear_song(MSONG *s)
{
    int i;
    for (i = 0; i < s->npat; i++) if (s->pat[i].n) farfree(s->pat[i].n);
    memset(s, 0, sizeof(MSONG));
}

void mm_free(MSONG *s)
{
    if (!s) return;
    clear_song(s);
    free(s);
}

/* ------------------------------------------------------------ .WMM files (text) */
static const char *after_fields(const char *l, int n)
{
    while (n-- > 0) {
        while (*l == ' ') l++;
        while (*l && *l != ' ') l++;
    }
    while (*l == ' ') l++;
    return l;
}

int mm_load(MSONG *s, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[160], tag[12];
    int a[12], n, i;
    if (!f) return 0;
    if (!fgets(line, sizeof(line), f) || strncmp(line, "WRLDMUSIC", 9)) { fclose(f); return -1; }
    clear_song(s);
    defaults(s);
    while (fgets(line, sizeof(line), f)) {
        n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        tag[0] = 0;
        sscanf(line, "%11s", tag);
        for (i = 0; i < 12; i++) a[i] = 0;
        if (!strcmp(tag, "NAME")) str_ncpy(s->name, after_fields(line, 1), 32);
        else if (!strcmp(tag, "TEMPO")) { sscanf(line + 5, "%d", &a[0]); if (a[0] >= 30 && a[0] <= 300) s->tempo = a[0]; }
        else if (!strcmp(tag, "BPB")) { sscanf(line + 3, "%d", &a[0]); if (a[0] >= 2 && a[0] <= 8) s->bpb = a[0]; }
        else if (!strcmp(tag, "SOUND")) {
            int hx[13];
            if (sscanf(line + 5, "%d %x %x %x %x %x %x %x %x %x %x %x %d %d", &a[0], &hx[0], &hx[1], &hx[2], &hx[3], &hx[4],
                       &hx[5], &hx[6], &hx[7], &hx[8], &hx[9], &hx[10], &hx[11], &hx[12]) == 14 && a[0] >= 0 && a[0] < MM_SND) {
                MSOUND *d = &s->snd[a[0]];
                for (i = 0; i < 11; i++) d->r[i] = hx[i];
                d->fixed = hx[11] != 0;
                d->fixkey = hx[12];
                str_ncpy(d->name, after_fields(line, 15), 16);
                if (a[0] >= s->nsnd) s->nsnd = a[0] + 1;
            }
        } else if (!strcmp(tag, "CHAN")) {
            if (sscanf(line + 4, "%d %d %d %d %d %d %d %d %d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7], &a[8]) == 9 &&
                a[0] >= 0 && a[0] < MM_CH) {
                MCHAN *c = &s->ch[a[0]];
                c->type = a[1] <= MT_FM ? a[1] : MT_GM;
                c->prog = a[2] & 127; c->snd = a[3]; c->vol = a[4] & 127; c->pan = a[5] & 127;
                c->key = a[6] & 127; c->mute = a[7] & 1; c->solo = a[8] & 1;
                str_ncpy(c->name, after_fields(line, 10), 16);
                if (a[0] >= s->nch) s->nch = a[0] + 1;
            }
        } else if (!strcmp(tag, "PAT")) {
            if (sscanf(line + 3, "%d %d", &a[0], &a[1]) == 2 && a[0] >= 0 && a[0] < MM_PAT) {
                MPAT *p = &s->pat[a[0]];
                p->len = a[1] < 1 ? 16 : a[1] > 256 ? 256 : a[1];
                str_ncpy(p->name, after_fields(line, 3), 16);
                if (a[0] >= s->npat) s->npat = a[0] + 1;
            }
        } else if (!strcmp(tag, "N")) {
            if (sscanf(line + 1, "%d %d %d %d %d %d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 6 &&
                a[0] >= 0 && a[0] < MM_PAT && a[1] >= 0 && a[1] < MM_CH && a[2] >= 0 && a[4] >= 0 && a[4] < 128) {
                if (a[0] >= s->npat) { s->npat = a[0] + 1; if (!s->pat[a[0]].len) s->pat[a[0]].len = 16; }
                mm_addnote(&s->pat[a[0]], a[1], a[2], a[3], a[4], a[5] < 1 ? 100 : a[5] > 127 ? 127 : a[5]);
            }
        } else if (!strcmp(tag, "TRACK")) {
            if (sscanf(line + 5, "%d %d", &a[0], &a[1]) == 2 && a[0] >= 0 && a[0] < MM_TRK) {
                s->trkmute[a[0]] = a[1] & 1;
                str_ncpy(s->trkname[a[0]], after_fields(line, 3), 12);
            }
        } else if (!strcmp(tag, "CLIP")) {
            if (sscanf(line + 4, "%d %d", &a[0], &a[1]) == 2 && a[0] >= 0 && a[0] < MM_TRK && a[1] >= 0 && a[1] < MM_BARS) {
                const char *fn = after_fields(line, 3);
                if (*fn) mm_addclip(s, fn, a[0], a[1]);
            }
        } else if (!strcmp(tag, "BLOCK")) {
            if (sscanf(line + 5, "%d %d %d", &a[0], &a[1], &a[2]) == 3 && a[0] >= 0 && a[0] < MM_TRK &&
                a[1] >= 0 && a[1] < MM_BARS && a[2] >= 0 && a[2] < MM_PAT && s->nblk < MM_BLK) {
                s->blk[s->nblk].trk = a[0]; s->blk[s->nblk].bar = a[1]; s->blk[s->nblk].pat = a[2];
                s->nblk++;
            }
        }
    }
    fclose(f);
    if (!s->nch) mm_addchannel(s, "Piano", MT_GM, 0, 60);
    if (!s->npat) mm_newpattern(s, "Pattern 1", s->bpb * 4);
    for (i = 0; i < s->npat; i++) {
        if (!s->pat[i].len) s->pat[i].len = s->bpb * 4;
        if (!s->pat[i].name[0]) sprintf(s->pat[i].name, "Pattern %d", i + 1);
    }
    for (i = 0; i < s->nblk; ) {
        if (s->blk[i].pat >= s->npat) { s->blk[i] = s->blk[--s->nblk]; continue; }
        i++;
    }
    for (i = 0; i < s->nch; i++) {
        if (s->ch[i].snd >= s->nsnd) s->ch[i].snd = 0;
        if (s->ch[i].type == MT_FM && !s->nsnd) mm_addsound(s, 10);
        if (!s->ch[i].name[0]) sprintf(s->ch[i].name, "Channel %d", i + 1);
    }
    str_ncpy(s->path, path, 80);
    str_upper(s->path);
    s->dirty = 0;
    return 1;
}

int mm_save(MSONG *s, const char *path)
{
    FILE *f = fopen(path, "w");
    int i, j, err;
    if (!f) return 0;
    fprintf(f, "WRLDMUSIC 1\nNAME %s\nTEMPO %d\nBPB %d\n", s->name, s->tempo, s->bpb);
    for (i = 0; i < s->nsnd; i++) {
        MSOUND *d = &s->snd[i];
        fprintf(f, "SOUND %d", i);
        for (j = 0; j < 11; j++) fprintf(f, " %02X", d->r[j]);
        fprintf(f, " %d %d %s\n", d->fixed, d->fixkey, d->name);
    }
    for (i = 0; i < s->nch; i++) {
        MCHAN *c = &s->ch[i];
        fprintf(f, "CHAN %d %d %d %d %d %d %d %d %d %s\n", i, c->type, c->prog, c->snd, c->vol, c->pan, c->key, c->mute, c->solo, c->name);
    }
    for (i = 0; i < MM_TRK; i++) fprintf(f, "TRACK %d %d %s\n", i, s->trkmute[i], s->trkname[i]);
    for (i = 0; i < s->npat; i++) {
        MPAT *p = &s->pat[i];
        fprintf(f, "PAT %d %d %s\n", i, p->len, p->name);
        for (j = 0; j < p->nn; j++)
            fprintf(f, "N %d %d %u %u %d %d\n", i, p->n[j].ch, p->n[j].start, p->n[j].len, p->n[j].key, p->n[j].vel);
    }
    for (i = 0; i < s->nblk; i++) fprintf(f, "BLOCK %d %d %d\n", s->blk[i].trk, s->blk[i].bar, s->blk[i].pat);
    for (i = 0; i < s->nclip; i++) fprintf(f, "CLIP %d %d %s\n", s->clip[i].trk, s->clip[i].bar, s->clip[i].file);
    fprintf(f, "END\n");
    err = ferror(f);
    fclose(f);
    if (err) return 0;
    str_ncpy(s->path, path, 80);
    str_upper(s->path);
    s->dirty = 0;
    return 1;
}

/* ------------------------------------------------------------ Standard MIDI files */
typedef struct { long t; BYTE st, d1, d2, ord; } MEV;
#define MAXEV 6000

static void w32(FILE *f, long v) { fputc((int)(v >> 24) & 255, f); fputc((int)(v >> 16) & 255, f); fputc((int)(v >> 8) & 255, f); fputc((int)v & 255, f); }
static void w16(FILE *f, int v) { fputc((v >> 8) & 255, f); fputc(v & 255, f); }

static int vlq(FILE *f, long v)
{
    BYTE b[5];
    int n = 0, i;
    b[n++] = (BYTE)(v & 0x7F);
    while ((v >>= 7) > 0 && n < 5) b[n++] = (BYTE)((v & 0x7F) | 0x80);
    for (i = n - 1; i >= 0; i--) fputc(b[i], f);
    return n;
}

static int midi_ch(MSONG *s, int ci)
{
    if (s->ch[ci].type == MT_DRUM) return 9;
    return ci < 9 ? ci : ci + 1;
}

static int ev_cmp(const void *a, const void *b)
{
    const MEV far *x = (const MEV far *)a;
    const MEV far *y = (const MEV far *)b;
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    return (int)x->ord - (int)y->ord;
}

static int collect(MSONG *s, int ci, MEV far *ev, int max)
{
    int n = 0, i, b, mc = midi_ch(s, ci);
    long base;
    if (s->nblk) {
        for (b = 0; b < s->nblk; b++) {
            MPAT *p = &s->pat[s->blk[b].pat];
            if (s->trkmute[s->blk[b].trk]) continue;
            base = (long)s->blk[b].bar * mm_tpbar(s);
            for (i = 0; i < p->nn && n + 2 <= max; i++) {
                if (p->n[i].ch != ci || p->n[i].start >= (unsigned)(p->len * MM_TPS)) continue;
                ev[n].t = (base + p->n[i].start) * 6; ev[n].st = 0x90 | mc; ev[n].d1 = p->n[i].key; ev[n].d2 = p->n[i].vel; ev[n].ord = 1; n++;
                ev[n].t = (base + p->n[i].start + p->n[i].len) * 6; ev[n].st = 0x80 | mc; ev[n].d1 = p->n[i].key; ev[n].d2 = 0; ev[n].ord = 0; n++;
            }
        }
    } else {
        MPAT *p = &s->pat[mp.pat < s->npat ? mp.pat : 0];
        for (i = 0; i < p->nn && n + 2 <= max; i++) {
            if (p->n[i].ch != ci) continue;
            ev[n].t = (long)p->n[i].start * 6; ev[n].st = 0x90 | mc; ev[n].d1 = p->n[i].key; ev[n].d2 = p->n[i].vel; ev[n].ord = 1; n++;
            ev[n].t = ((long)p->n[i].start + p->n[i].len) * 6; ev[n].st = 0x80 | mc; ev[n].d1 = p->n[i].key; ev[n].d2 = 0; ev[n].ord = 0; n++;
        }
    }
    return n;
}

int mm_export_midi(MSONG *s, const char *path)
{
    FILE *f;
    MEV far *ev;
    int ci, n, i, ntr = 1;
    long lenpos, endpos, last, us;
    ev = (MEV far *)farmalloc((long)MAXEV * sizeof(MEV));
    if (!ev) return 0;
    f = fopen(path, "wb");
    if (!f) { farfree(ev); return 0; }
    for (ci = 0; ci < s->nch; ci++) if (collect(s, ci, ev, MAXEV)) ntr++;
    fwrite("MThd", 1, 4, f); w32(f, 6); w16(f, 1); w16(f, ntr); w16(f, 96);
    /* tempo track */
    fwrite("MTrk", 1, 4, f); lenpos = ftell(f); w32(f, 0);
    vlq(f, 0); fputc(0xFF, f); fputc(0x03, f); vlq(f, strlen(s->name)); fwrite(s->name, 1, strlen(s->name), f);
    us = 60000000L / s->tempo;
    vlq(f, 0); fputc(0xFF, f); fputc(0x51, f); fputc(3, f); fputc((int)(us >> 16) & 255, f); fputc((int)(us >> 8) & 255, f); fputc((int)us & 255, f);
    vlq(f, 0); fputc(0xFF, f); fputc(0x58, f); fputc(4, f); fputc(s->bpb, f); fputc(2, f); fputc(24, f); fputc(8, f);
    vlq(f, 0); fputc(0xFF, f); fputc(0x2F, f); fputc(0, f);
    endpos = ftell(f); fseek(f, lenpos, SEEK_SET); w32(f, endpos - lenpos - 4); fseek(f, endpos, SEEK_SET);
    for (ci = 0; ci < s->nch; ci++) {
        int mc = midi_ch(s, ci);
        n = collect(s, ci, ev, MAXEV);
        if (!n) continue;
        qsort((void *)ev, n, sizeof(MEV), ev_cmp);
        fwrite("MTrk", 1, 4, f); lenpos = ftell(f); w32(f, 0);
        vlq(f, 0); fputc(0xFF, f); fputc(0x03, f); vlq(f, strlen(s->ch[ci].name)); fwrite(s->ch[ci].name, 1, strlen(s->ch[ci].name), f);
        if (s->ch[ci].type != MT_DRUM) {
            int prog = s->ch[ci].prog;
            if (s->ch[ci].type == MT_FM) prog = 80;
            vlq(f, 0); fputc(0xC0 | mc, f); fputc(prog & 127, f);
        }
        vlq(f, 0); fputc(0xB0 | mc, f); fputc(7, f); fputc(s->ch[ci].vol & 127, f);
        vlq(f, 0); fputc(0xB0 | mc, f); fputc(10, f); fputc(s->ch[ci].pan & 127, f);
        last = 0;
        for (i = 0; i < n; i++) {
            vlq(f, ev[i].t - last);
            last = ev[i].t;
            fputc(ev[i].st, f); fputc(ev[i].d1, f); fputc(ev[i].d2, f);
        }
        vlq(f, 0); fputc(0xFF, f); fputc(0x2F, f); fputc(0, f);
        endpos = ftell(f); fseek(f, lenpos, SEEK_SET); w32(f, endpos - lenpos - 4); fseek(f, endpos, SEEK_SET);
    }
    i = ferror(f);
    fclose(f);
    farfree(ev);
    return !i;
}

static long rvlq(FILE *f, long *left)
{
    long v = 0;
    int c, k = 0;
    do {
        c = fgetc(f);
        if (c == EOF) return 0;
        (*left)--;
        v = (v << 7) | (c & 0x7F);
    } while ((c & 0x80) && ++k < 4);
    return v;
}

static long r32(FILE *f) { long v = 0; int i; for (i = 0; i < 4; i++) v = (v << 8) | (fgetc(f) & 255); return v; }
static int r16(FILE *f) { int a = fgetc(f) & 255; return (a << 8) | (fgetc(f) & 255); }

int mm_import_midi(MSONG *s, const char *path)
{
    FILE *f = fopen(path, "rb");
    char id[5];
    int ntr, div, tr, chmap[16], i, rs = 0, tempo = 120, segticks, k;
    long len, t, left;
    long far (*on)[128];
    unsigned imported = 0;
    if (!f) return 0;
    on = (long far (*)[128])farmalloc(16L * 128 * sizeof(long));
    if (!on) { fclose(f); return 0; }
    id[4] = 0;
    fread(id, 1, 4, f);
    if (strcmp(id, "MThd")) { fclose(f); farfree(on); return -1; }
    len = r32(f);
    r16(f);
    ntr = r16(f);
    div = r16(f);
    if (div <= 0 || (div & 0x8000)) div = 96;
    fseek(f, 8L + len, SEEK_SET);
    clear_song(s);
    defaults(s);
    strcpy(s->name, path_file(path));
    for (i = 0; i < 16; i++) chmap[i] = -1;
    segticks = 4 * mm_tpbar(s);
    for (tr = 0; tr < ntr && tr < 64; tr++) {
        int c;
        for (i = 0; i < 16; i++) for (k = 0; k < 128; k++) on[i][k] = -1;
        if (fread(id, 1, 4, f) != 4) break;
        len = r32(f);
        if (strcmp(id, "MTrk")) { fseek(f, len, SEEK_CUR); continue; }
        left = len;
        t = 0;
        rs = 0;
        while (left > 0 && !feof(f)) {
            long dt = rvlq(f, &left), qt;
            int st, d1, d2 = 0, ch;
            t += dt;
            c = fgetc(f); left--;
            if (c == EOF) break;
            if (c == 0xFF) {
                int type = fgetc(f); long ml;
                left--;
                ml = rvlq(f, &left);
                if (type == 0x51 && ml == 3) {
                    long us = ((long)fgetc(f) << 16); us |= ((long)fgetc(f) << 8); us |= fgetc(f);
                    if (us > 0) tempo = (int)(60000000L / us);
                    left -= 3;
                } else if (type == 0x2F) { fseek(f, left, SEEK_CUR); left = 0; break; }
                else { fseek(f, ml, SEEK_CUR); left -= ml; }
                continue;
            }
            if (c == 0xF0 || c == 0xF7) { long ml = rvlq(f, &left); fseek(f, ml, SEEK_CUR); left -= ml; continue; }
            if (c & 0x80) { st = c; rs = c; d1 = fgetc(f); left--; }
            else { st = rs; d1 = c; }
            if (!st) continue;
            if ((st & 0xF0) != 0xC0 && (st & 0xF0) != 0xD0) { d2 = fgetc(f); left--; }
            ch = st & 15;
            qt = t * MM_TPB / div;
            if ((st & 0xF0) == 0xC0) {
                if (chmap[ch] < 0 && ch != 9) {
                    char nm[16];
                    str_ncpy(nm, gm_names[d1 & 127] ? gm_names[d1 & 127] : "Instrument", 16);
                    chmap[ch] = mm_addchannel(s, nm, MT_GM, d1 & 127, 60);
                } else if (chmap[ch] >= 0 && ch != 9) s->ch[chmap[ch]].prog = d1 & 127;
                continue;
            }
            if ((st & 0xF0) == 0xB0 && d1 == 7 && chmap[ch] >= 0) { s->ch[chmap[ch]].vol = d2; continue; }
            if ((st & 0xF0) == 0x90 && d2 > 0) { on[ch][d1 & 127] = qt; on[ch][d1 & 127] |= ((long)d2 << 24); continue; }
            if ((st & 0xF0) == 0x80 || ((st & 0xF0) == 0x90 && d2 == 0)) {
                long st0 = on[ch][d1 & 127], start, l;
                int vel, seg, pi;
                if (st0 < 0) continue;
                vel = (int)((st0 >> 24) & 127);
                start = st0 & 0xFFFFFFL;
                on[ch][d1 & 127] = -1;
                if (chmap[ch] < 0) {
                    if (ch == 9) chmap[ch] = mm_addchannel(s, "Drums", MT_DRUM, 0, 36);
                    else chmap[ch] = mm_addchannel(s, "Piano", MT_GM, 0, 60);
                }
                if (chmap[ch] < 0) continue;
                seg = (int)(start / segticks);
                if (seg >= MM_PAT) continue;
                while (s->npat <= seg) {
                    pi = mm_newpattern(s, NULL, 4 * s->bpb * 4);
                    if (pi < 0) break;
                    if (s->nblk < MM_BLK) { s->blk[s->nblk].trk = 0; s->blk[s->nblk].bar = pi * 4; s->blk[s->nblk].pat = pi; s->nblk++; }
                }
                if (seg >= s->npat) continue;
                l = qt - start;
                if (l < 1) l = 1;
                if (l > 255) l = 255;
                if (mm_addnote(&s->pat[seg], chmap[ch], (int)(start - (long)seg * segticks), (int)l, d1 & 127, vel) >= 0) imported++;
            }
        }
        if (left > 0) fseek(f, left, SEEK_CUR);
    }
    fclose(f);
    farfree(on);
    if (tempo >= 30 && tempo <= 300) s->tempo = tempo;
    if (!s->nch) mm_addchannel(s, "Piano", MT_GM, 0, 60);
    if (!s->npat) mm_newpattern(s, "Pattern 1", 16);
    mm_addsound(s, 10);
    s->path[0] = 0;
    s->dirty = 1;
    return imported ? 1 : 2;
}

/* ------------------------------------------------------------ playback routing */
static int any_solo(MSONG *s)
{
    int i;
    for (i = 0; i < s->nch; i++) if (s->ch[i].solo) return 1;
    return 0;
}

void mm_note_on(MSONG *s, int ci, int key, int vel)
{
    MCHAN *c = &s->ch[ci];
    int tag = ci * 128 + key, fk;
    long v = (long)vel * c->vol / 127;
    if (v < 1) v = 1;
    if (c->type == MT_FM && s->nsnd) {
        MSOUND *d = &s->snd[c->snd < s->nsnd ? c->snd : 0];
        if (opl_ok && mm_device != 2) fm_note_on(tag, d->r, d->fixed ? d->fixkey : key, (int)v);
        else spk_on(tag, d->fixed ? d->fixkey : key);
        return;
    }
    if (mpu_ok && mm_device == 0) { midi_msg(0x90 | midi_ch(s, ci), key, vel); return; }
    if (opl_ok && mm_device != 2) {
        int pi;
        if (c->type == MT_DRUM) {
            pi = drum_preset(key, &fk);
            fm_note_on(tag, presets[pi].r, fk >= 0 ? fk : presets[pi].fixkey, (int)v);
        } else {
            pi = gm_family[(c->prog >> 3) & 15];
            fm_note_on(tag, presets[pi].r, key, (int)v);
        }
        return;
    }
    if (c->type == MT_DRUM) { spk_on(tag, key < 40 ? 30 : key < 45 ? 50 : 90); return; }
    spk_on(tag, key);
}

void mm_note_off(MSONG *s, int ci, int key)
{
    MCHAN *c = &s->ch[ci];
    int tag = ci * 128 + key;
    if (c->type == MT_FM && s->nsnd) { fm_note_off(tag); spk_off(tag); return; }
    if (mpu_ok && mm_device == 0) { midi_msg(0x80 | midi_ch(s, ci), key, 0); return; }
    fm_note_off(tag);
    spk_off(tag);
}

void mm_setup_midi(MSONG *s)
{
    int i, mc;
    if (!mpu_ok) return;
    for (i = 0; i < s->nch; i++) {
        mc = midi_ch(s, i);
        if (s->ch[i].type == MT_GM) midi_msg(0xC0 | mc, s->ch[i].prog, 0);
        midi_msg(0xB0 | mc, 7, s->ch[i].vol);
        midi_msg(0xB0 | mc, 10, s->ch[i].pan);
    }
}

/* ------------------------------------------------------------ sequencer */
#define MAXACT 96
static struct { BYTE ch, key; long off; } act[MAXACT];
static int nact;
static struct { BYTE ch, key; long off; } prv[16];
static int nprv;

static void act_add(MSONG *s, int ci, int key, int vel, long off)
{
    int i;
    for (i = 0; i < nact; i++)
        if (act[i].ch == ci && act[i].key == key) { mm_note_off(s, ci, key); act[i] = act[--nact]; break; }
    if (nact >= MAXACT) { mm_note_off(s, act[0].ch, act[0].key); act[0] = act[--nact]; }
    mm_note_on(s, ci, key, vel);
    act[nact].ch = ci; act[nact].key = key; act[nact].off = off;
    nact++;
}

static void act_release(MSONG *s, long t, int all)
{
    int i;
    for (i = 0; i < nact; ) {
        if (all || act[i].off <= t) { mm_note_off(s, act[i].ch, act[i].key); act[i] = act[--nact]; continue; }
        i++;
    }
}

static void play_pattern_tick(MSONG *s, int pi, long local, long abs_t, int solo)
{
    MPAT *p = &s->pat[pi];
    int i;
    for (i = 0; i < p->nn; i++) {
        MNOTE far *n = &p->n[i];
        if ((long)n->start != local || n->ch >= s->nch) continue;
        if (solo ? !s->ch[n->ch].solo : s->ch[n->ch].mute) continue;
        act_add(s, n->ch, n->key, n->vel, abs_t + n->len);
    }
}

static void metro_click(long t, int bar)
{
    (void)t;
    if (mpu_ok && mm_device == 0) { midi_msg(0x99, bar ? 76 : 77, bar ? 110 : 80); midi_msg(0x89, bar ? 76 : 77, 0); }
    else if (cfg_sound) { sound(bar ? 1800 : 1200); delay(2); nosound(); }
}

static void process_tick(MSONG *s, long t)
{
    int b, solo = any_solo(s);
    act_release(s, t, 0);
    if (mp.metro && t % MM_TPB == 0) metro_click(t, t % mm_tpbar(s) == 0);
    if (mp.mode == 0) {
        play_pattern_tick(s, mp.pat, t, t, solo);
        return;
    }
    for (b = 0; b < s->nblk; b++) {
        long bs = (long)s->blk[b].bar * mm_tpbar(s), be;
        int pi = s->blk[b].pat;
        if (s->trkmute[s->blk[b].trk] || pi >= s->npat) continue;
        be = bs + (long)s->pat[pi].len * MM_TPS;
        if (t >= bs && t < be) play_pattern_tick(s, pi, t - bs, t, solo);
    }
    if (!mp.vocal)
        for (b = 0; b < s->nclip; b++)
            if ((long)s->clip[b].bar * mm_tpbar(s) == t && !s->trkmute[s->clip[b].trk] && s->clip[b].frames > 0)
                if (au_play_file(s->clip[b].file, 0) == 1) mp.clipon = 1;
}

void mm_play(MSONG *s, int mode, long from)
{
    mm_stop(s);
    mp.mode = mode;
    if (mode == 1) {
        mp.end = mm_songend(s);
        if (mp.end <= 0) { mp.mode = 0; mode = 0; }
    }
    if (mode == 0) {
        if (mp.pat >= s->npat) mp.pat = 0;
        mp.end = (long)s->pat[mp.pat].len * MM_TPS;
        if (from >= mp.end) from = 0;
    } else if (from >= mp.end) from = 0;
    mp.start = from;
    mp.tick = from;
    mp.tick0 = from;
    mp.t0 = snd_ms();
    mm_setup_midi(s);
    mp.playing = 1;
    if (mode == 1 && !mp.vocal) {
        int c;
        for (c = 0; c < s->nclip; c++) {
            long cs = (long)s->clip[c].bar * mm_tpbar(s);
            if (from > cs && from < cs + (long)mm_clipbars(s, c) * mm_tpbar(s) && !s->trkmute[s->clip[c].trk]) {
                long ofs = (from - cs) * 60L * s->clip[c].rate / ((long)s->tempo * MM_TPB);
                if (ofs < s->clip[c].frames && au_play_file(s->clip[c].file, ofs) == 1) mp.clipon = 1;
            }
        }
    }
}

void mm_stop(MSONG *s)
{
    if (mp.clipon) { if (au_state() == 1) au_stop(); mp.clipon = 0; }
    act_release(s, 0, 1);
    if (mp.playing) { midi_alloff(); fm_alloff(); }
    mp.playing = 0;
}

void mm_preview(MSONG *s, int ci, int key, int vel, int ms)
{
    int i;
    if (ci < 0 || ci >= s->nch) return;
    for (i = 0; i < nprv; i++)
        if (prv[i].ch == ci && prv[i].key == key) { mm_note_off(s, ci, key); prv[i] = prv[--nprv]; break; }
    if (nprv >= 16) { mm_note_off(s, prv[0].ch, prv[0].key); prv[0] = prv[--nprv]; }
    if (!mp.playing) mm_setup_midi(s);
    mm_note_on(s, ci, key, vel);
    prv[nprv].ch = ci; prv[nprv].key = key;
    prv[nprv].off = ms > 0 ? snd_ms() + ms : 0x7FFFFFFFL;
    nprv++;
}

void mm_preview_off(MSONG *s)
{
    int i;
    for (i = 0; i < nprv; i++) mm_note_off(s, prv[i].ch, prv[i].key);
    nprv = 0;
}

int mm_update(MSONG *s)
{
    long now = snd_ms(), target, mspt;
    int i, moved = 0;
    for (i = 0; i < nprv; ) {
        if (now >= prv[i].off) { mm_note_off(s, prv[i].ch, prv[i].key); prv[i] = prv[--nprv]; continue; }
        i++;
    }
    if (!mp.playing) return 0;
    mspt = 60000L / ((long)s->tempo * MM_TPB);
    if (mspt < 1) mspt = 1;
    target = mp.tick0 + (now - mp.t0) * s->tempo * MM_TPB / 60000L;
    if (target - mp.tick > 48) { mp.tick0 = mp.tick; mp.t0 = now; target = mp.tick; }
    while (mp.tick <= target) {
        if (mp.tick >= mp.end) {
            act_release(s, 0, 1);
            if (mp.mode == 1 && !mp.loop) { mm_stop(s); return 1; }
            mp.tick0 = 0;
            mp.t0 = now - (target - mp.tick) * mspt;
            target -= mp.tick;
            mp.tick = 0;
            if (mp.mode == 0 && mp.pat < s->npat) mp.end = (long)s->pat[mp.pat].len * MM_TPS;
            if (mp.mode == 1) mp.end = mm_songend(s);
            if (mp.end <= 0) { mm_stop(s); return 1; }
        }
        process_tick(s, mp.tick);
        if (mp.tick % MM_TPS == 0) moved = 1;
        mp.tick++;
    }
    return moved;
}

/*
 * SNDREC.C - Sound Recorder (Windows 3.1 style): record, play, view and edit
 * .WAV sounds.  The sound is kept in an 8-bit mono working file on disk, so
 * its length is not limited by conventional memory; every edit and effect
 * streams the working file into a new one.
 */
#include "wrld.h"
#include <dir.h>

#define SR_W 336
#define SR_H 150
#define WAVE_X 86
#define WAVE_Y 10
#define WAVE_W 164
#define WAVE_H 48
#define ID_POS 10
#define ID_REW 11
#define ID_FF 12
#define ID_PLAY 13
#define ID_STOP 14
#define ID_REC 15
#define BUF 4096u

typedef struct {
    char path[80], work[80], rec[80], tmp[80];
    unsigned rate;
    long len, pos, recpos;
    int dirty, state, id, conv;
    BYTE wave[WAVE_W];
} SR;

static int sr_count;
static IMAGE *glyph[5];

#define CM_NEW 101
#define CM_OPEN 102
#define CM_SAVE 103
#define CM_SAVEAS 104
#define CM_REVERT 105
#define CM_EXIT 106
#define CM_INSERT 201
#define CM_MIX 202
#define CM_DELB 203
#define CM_DELA 204
#define CM_VOLUP 301
#define CM_VOLDN 302
#define CM_SPDUP 303
#define CM_SPDDN 304
#define CM_ECHO 305
#define CM_REV 306
#define CM_ABOUT 401

static MENUITEM m_file[] = {
    {"&New", CM_NEW, 0, NULL}, {"&Open...", CM_OPEN, 0, NULL}, {"&Save", CM_SAVE, 0, NULL},
    {"Save &As...", CM_SAVEAS, 0, NULL}, {"&Revert...", CM_REVERT, 0, NULL}, {"-", 0, 0, NULL},
    {"E&xit", CM_EXIT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_edit[] = {
    {"&Insert File...", CM_INSERT, 0, NULL}, {"&Mix with File...", CM_MIX, 0, NULL}, {"-", 0, 0, NULL},
    {"Delete &Before Current Position", CM_DELB, 0, NULL}, {"Delete &After Current Position", CM_DELA, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_eff[] = {
    {"&Increase Volume (by 25%)", CM_VOLUP, 0, NULL}, {"&Decrease Volume", CM_VOLDN, 0, NULL},
    {"Increase &Speed (by 100%)", CM_SPDUP, 0, NULL}, {"D&ecrease Speed", CM_SPDDN, 0, NULL},
    {"&Add Echo", CM_ECHO, 0, NULL}, {"&Reverse", CM_REV, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = { {"&About Sound Recorder...", CM_ABOUT, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file}, {"&Edit", 0, 0, m_edit}, {"Effe&cts", 0, 0, m_eff}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL}
};

/* ------------------------------------------------------------ button glyphs */
static IMAGE *make_glyph(int kind)
{
    IMAGE *im = img_new(18, 12, 0, C_NONE);
    GSTATE gs;
    int i;
    if (!im) return NULL;
    g_save(&gs);
    g_target(im);
    switch (kind) {
    case 0:
        for (i = 0; i < 5; i++) { g_vline(3 + i, 6 - i, 2 * i + 1, C_BLACK); g_vline(9 + i, 6 - i, 2 * i + 1, C_BLACK); }
        g_vline(1, 1, 11, C_BLACK); g_vline(2, 1, 11, C_BLACK);
        for (i = 0; i < 5; i++) { g_vline(7 - i, 1 + i, 11 - 2 * i, C_BLACK); g_vline(13 - i, 1 + i, 11 - 2 * i, C_BLACK); }
        break;
    case 1:
        for (i = 0; i < 6; i++) { g_vline(3 + i, 1 + i, 11 - 2 * i, C_BLACK); g_vline(9 + i, 1 + i, 11 - 2 * i, C_BLACK); }
        g_vline(15, 1, 11, C_BLACK); g_vline(16, 1, 11, C_BLACK);
        break;
    case 2:
        for (i = 0; i < 6; i++) g_vline(6 + i, 1 + i, 11 - 2 * i, C_BLACK);
        break;
    case 3:
        g_fill(5, 2, 9, 9, C_BLACK);
        break;
    case 4:
        g_ellipse(6, 0, 6, 8, C_BLACK, 1);
        g_line(4, 5, 4, 7, C_BLACK); g_line(13, 5, 13, 7, C_BLACK);
        g_line(4, 7, 9, 10, C_BLACK); g_line(13, 7, 9, 10, C_BLACK);
        g_vline(9, 10, 2, C_BLACK); g_hline(6, 11, 7, C_BLACK);
        break;
    }
    g_restore(&gs);
    return im;
}

/* ------------------------------------------------------------ working file helpers */
static void temp_name(SR *s, char *out, char kind)
{
    char n[16];
    sprintf(n, "TEMP\\SR%d%c.WAV", s->id, kind);
    path_join(out, g_home, n);
}

static int new_empty(const char *path, unsigned rate)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    wav_header(f, rate, 0);
    fclose(f);
    return 1;
}

static long wav_len8(const char *path, unsigned *rate)
{
    FILE *f = fopen(path, "rb");
    WAVINFO wi;
    long n = 0;
    if (!f) return 0;
    if (wav_info(f, &wi)) { n = wi.frames; if (rate) *rate = wi.rate; }
    fclose(f);
    return n;
}

/* streaming reader that resamples any WAV to 8-bit mono at a given rate */
typedef struct { FILE *f; WAVINFO wi; long left; int step; unsigned long acc, inc; BYTE cur; int have; BYTE far *buf, far *tmp; unsigned bn, bp; } RDR;

static int rdr_open(RDR *r, const char *path, unsigned rate, BYTE far *buf, BYTE far *tmp)
{
    memset(r, 0, sizeof(RDR));
    r->f = fopen(path, "rb");
    if (!r->f) return 0;
    if (!wav_info(r->f, &r->wi)) { fclose(r->f); r->f = NULL; return 0; }
    r->step = 1;
    r->left = r->wi.datalen;
    r->inc = (unsigned long)(((unsigned long)r->wi.rate << 8) / rate);
    r->acc = 0;
    r->buf = buf; r->tmp = tmp;
    return 1;
}

static int rdr_raw(RDR *r, BYTE *v)
{
    if (r->bp >= r->bn) {
        r->bn = wav_read8(r->f, &r->wi, 1, r->buf, r->tmp, BUF / 4, &r->left);
        r->bp = 0;
        if (!r->bn) return 0;
    }
    *v = r->buf[r->bp++];
    return 1;
}

static int rdr_get(RDR *r, BYTE *v)
{
    while (r->acc < 256) {
        if (!rdr_raw(r, &r->cur)) return 0;
        r->have = 1;
        r->acc += r->inc;
    }
    r->acc -= 256;
    *v = r->cur;
    return 1;
}

static void rdr_close(RDR *r) { if (r->f) fclose(r->f); r->f = NULL; }

#define OP_VOLUP 1
#define OP_VOLDN 2
#define OP_SPDUP 3
#define OP_SPDDN 4
#define OP_ECHO 5
#define OP_REV 6
#define OP_DELB 7
#define OP_DELA 8
#define OP_INSERT 9
#define OP_MIX 10
#define OP_CONVERT 11

static int transform(WINDOW *w, SR *s, int op, const char *other)
{
    FILE *in = NULL, *out;
    BYTE far *b1, far *b2, far *b3 = NULL;
    RDR r;
    long n = 0, i, total = 0;
    unsigned k, got;
    int v, ok = 1, d = 0, ep = 0;
    b1 = (BYTE far *)farmalloc((long)BUF * 3);
    if (!b1) { msgbox(w, "Not enough memory for this operation.", "Sound Recorder", MB_OK | MB_ICONSTOP); return 0; }
    b2 = b1 + BUF;
    b3 = b2 + BUF;
    if (op == OP_ECHO) {
        d = s->rate / 6;
        if (d > (int)BUF) d = BUF;
        if (d < 1) d = 1;
        memset(b3, 0x80, BUF);
    }
    out = fopen(s->tmp, "wb");
    if (!out) { farfree(b1); return 0; }
    wav_header(out, s->rate, 0);
    wm_busy(1);
    if (op == OP_CONVERT) {
        if (!rdr_open(&r, other, s->rate, b1, b2)) ok = 0;
        else { BYTE c; while (rdr_get(&r, &c)) { fputc(c, out); total++; } rdr_close(&r); }
        goto done;
    }
    in = fopen(s->work, "rb");
    if (!in) { ok = 0; goto done; }
    fseek(in, 44L, SEEK_SET);
    if (op == OP_REV) {
        long p = s->len;
        while (p > 0) {
            unsigned chunk = p > (long)BUF ? BUF : (unsigned)p;
            p -= chunk;
            fseek(in, 44L + p, SEEK_SET);
            got = fread(b1, 1, chunk, in);
            for (k = 0; k < got; k++) b2[k] = b1[got - 1 - k];
            fwrite(b2, 1, got, out);
            total += got;
        }
        goto done;
    }
    if (op == OP_INSERT || op == OP_MIX) {
        if (!rdr_open(&r, other, s->rate, b2, b3)) { ok = 0; goto done; }
    }
    i = 0;
    while ((got = fread(b1, 1, BUF, in)) > 0) {
        for (k = 0; k < got; k++, i++) {
            v = b1[k];
            switch (op) {
            case OP_VOLUP: v = 128 + (v - 128) * 5 / 4; break;
            case OP_VOLDN: v = 128 + (v - 128) * 3 / 4; break;
            case OP_SPDUP: if (i & 1) continue; break;
            case OP_SPDDN: fputc(v, out); total++; break;
            case OP_ECHO: {
                int e = b3[ep] - 128;
                v = v + e / 2;
                if (v < 0) v = 0; if (v > 255) v = 255;
                b3[ep] = (BYTE)v;
                ep = (ep + 1) % d;
                break;
            }
            case OP_DELB: if (i < s->pos) continue; break;
            case OP_DELA: if (i >= s->pos) continue; break;
            case OP_INSERT:
                if (i == s->pos) { BYTE c; while (rdr_get(&r, &c)) { fputc(c, out); total++; n++; } }
                break;
            case OP_MIX:
                if (i >= s->pos) { BYTE c; if (rdr_get(&r, &c)) { v = v + c - 128; n++; } }
                break;
            }
            if (v < 0) v = 0;
            if (v > 255) v = 255;
            fputc(v, out);
            total++;
        }
    }
    if (op == OP_INSERT && i <= s->pos) { BYTE c; while (rdr_get(&r, &c)) { fputc(c, out); total++; n++; } }
    if (op == OP_MIX) { BYTE c; while (rdr_get(&r, &c)) { fputc(c, out); total++; n++; } }
    if (op == OP_ECHO) {
        for (k = 0; k < (unsigned)d * 3 && k < 60000u; k++) {
            int e = b3[ep] - 128;
            v = 128 + e / 2;
            b3[ep] = (BYTE)v;
            ep = (ep + 1) % d;
            fputc(v, out);
            total++;
        }
    }
    if (op == OP_INSERT || op == OP_MIX) rdr_close(&r);
done:
    if (in) fclose(in);
    if (ferror(out)) ok = 0;
    wav_header(out, s->rate, total);
    fclose(out);
    farfree(b1);
    wm_busy(0);
    if (!ok) { unlink(s->tmp); msgbox(w, "The sound could not be processed. The disk may be full, or the file is not a valid sound.", "Sound Recorder", MB_OK | MB_ICONEXCLAM); return 0; }
    unlink(s->work);
    rename(s->tmp, s->work);
    s->len = total;
    if (op == OP_DELB) s->pos = 0;
    if (op == OP_SPDUP) s->pos /= 2;
    if (op == OP_SPDDN) s->pos *= 2;
    if (op == OP_INSERT) s->pos += n;
    if (op == OP_CONVERT) s->pos = 0;
    if (s->pos > s->len) s->pos = s->len;
    if (op != OP_CONVERT) s->dirty = 1;
    return 1;
}

/* ------------------------------------------------------------ display */
static void read_wave(SR *s)
{
    FILE *f;
    int i;
    BYTE tmp[WAVE_W];
    long p = s->pos;
    memset(s->wave, 0x80, WAVE_W);
    if (s->state == 2 || !s->len) return;
    f = fopen(s->work, "rb");
    if (!f) return;
    if (p > s->len - WAVE_W) p = s->len - WAVE_W;
    if (p < 0) p = 0;
    fseek(f, 44L + p, SEEK_SET);
    i = fread(tmp, 1, WAVE_W, f);
    fclose(f);
    memcpy(s->wave, tmp, i);
}

static void fmt_sec(char *b, long samples, unsigned rate)
{
    long cs = rate ? samples * 100L / rate : 0;
    sprintf(b, "%ld.%02ld sec.", cs / 100, cs % 100);
}

static void sr_paint(SR *s)
{
    char b[32];
    int i, y, py = 0, x;
    long pos = s->pos, len = s->len;
    if (s->state == 2) { len = s->len + au_len(); pos = s->recpos + au_len(); }
    g_text(10, 14, "Position:", FNT_SANS, SYSC(SC_WINDOWTEXT));
    fmt_sec(b, pos, s->rate);
    g_text(10, 30, b, FNT_SANS, SYSC(SC_WINDOWTEXT));
    g_text(WAVE_X + WAVE_W + 12, 14, "Length:", FNT_SANS, SYSC(SC_WINDOWTEXT));
    fmt_sec(b, len, s->rate);
    g_text(WAVE_X + WAVE_W + 12, 30, b, FNT_SANS, SYSC(SC_WINDOWTEXT));
    g_hline(WAVE_X - 1, WAVE_Y - 1, WAVE_W + 2, SYSC(SC_BTNSHADOW));
    g_vline(WAVE_X - 1, WAVE_Y - 1, WAVE_H + 2, SYSC(SC_BTNSHADOW));
    g_hline(WAVE_X - 1, WAVE_Y + WAVE_H, WAVE_W + 2, SYSC(SC_BTNHIGHLIGHT));
    g_vline(WAVE_X + WAVE_W, WAVE_Y - 1, WAVE_H + 2, SYSC(SC_BTNHIGHLIGHT));
    g_fill(WAVE_X, WAVE_Y, WAVE_W, WAVE_H, C_BLACK);
    g_hline(WAVE_X, WAVE_Y + WAVE_H / 2, WAVE_W, C_GREEN);
    if (s->state == 2) {
        int lv = au_level();
        for (x = 0; x < WAVE_W; x++) {
            int a = (int)((long)lv * (WAVE_H / 2 - 2) / 128) * ((x * 7 + (int)(tick_ms() / 55)) % 5) / 4;
            g_vline(WAVE_X + x, WAVE_Y + WAVE_H / 2 - a, 2 * a + 1, C_LIME);
        }
    } else {
        for (i = 0; i < WAVE_W; i++) {
            y = WAVE_Y + WAVE_H / 2 - (int)((long)((int)s->wave[i] - 128) * (WAVE_H - 4) / 256);
            if (i) g_line(WAVE_X + i - 1, py, WAVE_X + i, y, C_LIME);
            py = y;
        }
    }
    g_text(10, SR_H - 16, s->state == 1 ? "Playing" : s->state == 2 ? "Recording" : "Stopped", FNT_SANS, SYSC(SC_WINDOWTEXT));
    sprintf(b, "%u Hz, 8-bit mono", s->rate);
    g_text(SR_W - 10 - t_width(FNT_SANS, b), SR_H - 16, b, FNT_SANS, SYSC(SC_GRAYTEXT));
}

static void sync_controls(WINDOW *w, SR *s)
{
    CONTROL *c = ctl_find(w, ID_POS);
    long len = s->len;
    if (c) {
        c->sb.min = 0;
        c->sb.max = (int)(len > 0 ? (len + 99) / 100 : 0);
        c->sb.page = s->rate / 100 > 0 ? (int)(s->rate / 100) : 1;
        c->sb.pos = (int)(s->pos / 100);
        if (c->sb.pos > c->sb.max) c->sb.pos = c->sb.max;
        ctl_invalidate(c);
    }
    ctl_enable(w, ID_PLAY, s->state == 0 && s->len > 0);
    ctl_enable(w, ID_STOP, s->state != 0);
    ctl_enable(w, ID_REC, s->state == 0 && au_detect());
    ctl_enable(w, ID_REW, s->state == 0 && s->pos > 0);
    ctl_enable(w, ID_FF, s->state == 0 && s->pos < s->len);
    read_wave(s);
    wm_invalrect(w, 0, 0, SR_W, 100);
    wm_invalrect(w, 0, SR_H - 18, SR_W, 18);
}

static void update_title(WINDOW *w, SR *s)
{
    char t[80];
    sprintf(t, "Sound Recorder - %s", s->path[0] ? path_file(s->path) : "(Untitled)");
    wm_settitle(w, t);
}

static void do_stop(WINDOW *w, SR *s)
{
    if (s->state == 1) {
        long p = au_pos();
        au_stop();
        s->pos = p > s->len ? s->len : p;
    } else if (s->state == 2) {
        au_stop();
        s->state = 0;
        if (wav_len8(s->rec, NULL) > 0) {
            if (!s->len) {
                unlink(s->work);
                rename(s->rec, s->work);
                s->len = wav_len8(s->work, NULL);
                s->pos = s->len;
                s->dirty = 1;
            } else {
                s->pos = s->recpos;
                transform(w, s, OP_INSERT, s->rec);
                unlink(s->rec);
            }
        }
    }
    s->state = 0;
    sync_controls(w, s);
}

static int query_save(WINDOW *w, SR *s)
{
    char m[120];
    int r;
    if (s->state) do_stop(w, s);
    if (!s->dirty) return 1;
    sprintf(m, "Do you want to save changes to %s?", s->path[0] ? path_file(s->path) : "(Untitled)");
    if (w->state == WST_MIN) wm_restore(w);
    r = msgbox(w, m, "Sound Recorder", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return wm_send(w, WM_COMMAND, CM_SAVE, 0) == 1;
    return 1;
}

static int copy_file(const char *src, const char *dst)
{
    FILE *a = fopen(src, "rb"), *b;
    char buf[1024];
    unsigned n;
    int ok = 1;
    if (!a) return 0;
    b = fopen(dst, "wb");
    if (!b) { fclose(a); return 0; }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) if (fwrite(buf, 1, n, b) != n) { ok = 0; break; }
    if (ferror(b)) ok = 0;
    fclose(a);
    fclose(b);
    return ok;
}

static int load(WINDOW *w, SR *s, const char *path)
{
    FILE *f = fopen(path, "rb");
    WAVINFO wi;
    if (!f) { msgbox(w, "Cannot open the file.", "Sound Recorder", MB_OK | MB_ICONEXCLAM); return 0; }
    if (!wav_info(f, &wi)) { fclose(f); msgbox(w, "This is not a valid sound file. Sound Recorder plays uncompressed (PCM) 8 or 16-bit WAV files.", "Sound Recorder", MB_OK | MB_ICONEXCLAM); return 0; }
    fclose(f);
    s->rate = wi.rate;
    while (s->rate > 22050u) s->rate /= 2;
    s->conv = !(wi.bits == 8 && wi.chans == 1 && wi.rate == s->rate);
    if (!transform(w, s, OP_CONVERT, path)) return 0;
    str_ncpy(s->path, path, 80);
    str_upper(s->path);
    s->dirty = 0;
    s->pos = 0;
    update_title(w, s);
    return 1;
}

static int pick_file(WINDOW *w, char *path, const char *title)
{
    path_join(path, g_home, "SOUNDS\\*.WAV");
    return filedlg(w, title, path, "Sounds (*.WAV)|*.WAV|All Files (*.*)|*.*", 0) == IDOK;
}

/* ------------------------------------------------------------ window procedure */
static long sr_proc(WINDOW *w, int msg, int a, long b)
{
    SR *s = (SR *)w->data;
    char path[96];
    if (!s) return wm_defproc(w, msg, a, b);
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->bg = BG_FACE;
        w->icon = icon_get("SOUNDREC");
        return 0;
    case WM_PAINT:
        sr_paint(s);
        return 1;
    case WM_TIMER:
        if (s->state) {
            if (!au_state()) {
                if (s->state == 1) { s->state = 0; s->pos = s->len; sync_controls(w, s); }
                else do_stop(w, s);
                return 1;
            }
            if (s->state == 1) { s->pos = au_pos(); if (s->pos > s->len) s->pos = s->len; sync_controls(w, s); }
            else wm_invalrect(w, 0, 0, SR_W, 100);
        }
        return 1;
    case WM_INITMENU: {
        int busy = s->state != 0;
        menu_gray(m_bar, CM_REVERT, !s->path[0] || !s->dirty || busy);
        menu_gray(m_bar, CM_SAVE, busy);
        menu_gray(m_bar, CM_DELB, busy || s->pos <= 0);
        menu_gray(m_bar, CM_DELA, busy || s->pos >= s->len);
        menu_gray(m_bar, CM_VOLUP, busy || !s->len);
        menu_gray(m_bar, CM_VOLDN, busy || !s->len);
        menu_gray(m_bar, CM_SPDUP, busy || !s->len);
        menu_gray(m_bar, CM_SPDDN, busy || !s->len);
        menu_gray(m_bar, CM_ECHO, busy || !s->len);
        menu_gray(m_bar, CM_REV, busy || !s->len);
        menu_gray(m_bar, CM_INSERT, busy);
        menu_gray(m_bar, CM_MIX, busy);
        return 0;
    }
    case WM_COMMAND:
        if (a == ID_POS && b == CN_CHANGE) {
            CONTROL *c = ctl_find(w, ID_POS);
            if (c && !s->state) { s->pos = (long)c->sb.pos * 100; if (s->pos > s->len) s->pos = s->len; sync_controls(w, s); }
            return 1;
        }
        switch (a) {
        case ID_REW: if (!s->state) { s->pos = 0; sync_controls(w, s); } return 1;
        case ID_FF: if (!s->state) { s->pos = s->len; sync_controls(w, s); } return 1;
        case ID_PLAY:
            if (s->state || !s->len) return 1;
            if (s->pos >= s->len) s->pos = 0;
            if (!au_play_file(s->work, s->pos)) {
                msgbox(w, "The sound cannot be played. No Sound Blaster was found and the PC speaker is busy.", "Sound Recorder", MB_OK | MB_ICONEXCLAM);
                return 1;
            }
            s->state = 1;
            sync_controls(w, s);
            return 1;
        case ID_STOP: do_stop(w, s); return 1;
        case ID_REC:
            if (s->state) return 1;
            if (!au_detect()) { msgbox(w, "Recording needs a Sound Blaster compatible sound card with a microphone.", "Sound Recorder", MB_OK | MB_ICONEXCLAM); return 1; }
            if (s->pos > s->len) s->pos = s->len;
            s->recpos = s->pos;
            if (!au_record_file(s->rec, s->rate)) { msgbox(w, "Cannot start recording. The disk may be full.", "Sound Recorder", MB_OK | MB_ICONEXCLAM); return 1; }
            s->state = 2;
            sync_controls(w, s);
            return 1;
        case CM_NEW:
            if (!query_save(w, s)) return 1;
            new_empty(s->work, 11025u);
            s->rate = 11025u; s->len = s->pos = 0; s->path[0] = 0; s->dirty = 0;
            update_title(w, s);
            sync_controls(w, s);
            return 1;
        case CM_OPEN:
            if (!query_save(w, s)) return 1;
            if (!pick_file(w, path, "Open")) return 1;
            load(w, s, path);
            sync_controls(w, s);
            return 1;
        case CM_SAVE:
            if (!s->path[0]) return wm_send(w, WM_COMMAND, CM_SAVEAS, 0);
            if (s->state) do_stop(w, s);
            if (!copy_file(s->work, s->path)) { msgbox(w, "Cannot save the sound. The disk may be full.", "Sound Recorder", MB_OK | MB_ICONSTOP); return 2; }
            s->dirty = 0;
            update_title(w, s);
            return 1;
        case CM_SAVEAS:
            if (s->path[0]) strcpy(path, s->path); else path_join(path, g_home, "SOUNDS\\SOUND.WAV");
            if (filedlg(w, "Save As", path, "Sounds (*.WAV)|*.WAV", 1) != IDOK) return 2;
            str_ncpy(s->path, path, 80);
            str_upper(s->path);
            return wm_send(w, WM_COMMAND, CM_SAVE, 0);
        case CM_REVERT:
            if (!s->path[0]) return 1;
            sprintf(path, "Do you want to revert to the last saved version of %s?", path_file(s->path));
            if (msgbox(w, path, "Sound Recorder", MB_YESNO | MB_ICONQUESTION) != IDYES) return 1;
            strcpy(path, s->path);
            load(w, s, path);
            sync_controls(w, s);
            return 1;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case CM_INSERT: case CM_MIX:
            if (!pick_file(w, path, a == CM_INSERT ? "Insert File" : "Mix With File")) return 1;
            transform(w, s, a == CM_INSERT ? OP_INSERT : OP_MIX, path);
            sync_controls(w, s);
            return 1;
        case CM_DELB: case CM_DELA:
            sprintf(path, "Do you want to delete the part of the sound %s the current position?", a == CM_DELB ? "before" : "after");
            if (msgbox(w, path, "Sound Recorder", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 1;
            transform(w, s, a == CM_DELB ? OP_DELB : OP_DELA, NULL);
            sync_controls(w, s);
            return 1;
        case CM_VOLUP: transform(w, s, OP_VOLUP, NULL); sync_controls(w, s); return 1;
        case CM_VOLDN: transform(w, s, OP_VOLDN, NULL); sync_controls(w, s); return 1;
        case CM_SPDUP: transform(w, s, OP_SPDUP, NULL); sync_controls(w, s); return 1;
        case CM_SPDDN: transform(w, s, OP_SPDDN, NULL); sync_controls(w, s); return 1;
        case CM_ECHO: transform(w, s, OP_ECHO, NULL); sync_controls(w, s); return 1;
        case CM_REV: transform(w, s, OP_REV, NULL); sync_controls(w, s); return 1;
        case CM_ABOUT:
            aboutbox(w, "Sound Recorder", "Records, plays and edits sounds (.WAV) with a Sound Blaster. Sounds are edited on disk, so they can be as long as you like.", w->icon);
            return 1;
        }
        return 0;
    case WM_KEY:
        if (a == ' ') { wm_send(w, WM_COMMAND, s->state ? ID_STOP : ID_PLAY, CN_CLICKED); return 1; }
        return 0;
    case WM_CLOSE:
        if (!query_save(w, s)) return 1;
        if (wm_isvalid(w)) wm_destroy(w);
        return 1;
    case WM_QUERYEND:
        return query_save(w, s);
    case WM_SAVESTATE:
        if (b && s->path[0] && !s->dirty) strcpy((char *)(void far *)b, s->path);
        return 1;
    case WM_DESTROY:
        if (s->state) au_stop();
        unlink(s->work);
        unlink(s->rec);
        unlink(s->tmp);
        free(s);
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *sndrec_main(const char *args)
{
    SR *s = (SR *)calloc(1, sizeof(SR));
    WINDOW *w;
    CONTROL *c;
    char p[96];
    int i;
    if (!s) { msgbox(active, "Not enough memory.", "Sound Recorder", MB_OK | MB_ICONSTOP); return NULL; }
    s->id = sr_count++ % 10;
    path_join(p, g_home, "TEMP");
    mkdir(p);
    temp_name(s, s->work, 'W');
    temp_name(s, s->rec, 'R');
    temp_name(s, s->tmp, 'X');
    s->rate = 11025u;
    if (!new_empty(s->work, s->rate)) { free(s); msgbox(active, "Cannot create the working file in C:\\WRLD\\TEMP.", "Sound Recorder", MB_OK | MB_ICONSTOP); return NULL; }
    for (i = 0; i < 5; i++) if (!glyph[i]) glyph[i] = make_glyph(i);
    w = wm_create("Sound Recorder - (Untitled)", CW_DEFAULT, CW_DEFAULT, 10, 10, WS_FIXEDWIN, sr_proc, s, NULL);
    if (!w) { unlink(s->work); free(s); return NULL; }
    wm_sizeclient(w, SR_W, SR_H);
    c = ctl_add(w, CT_HSCROLL, ID_POS, 10, 70, SR_W - 20, 17, "", 0);
    if (c) { c->sb.min = 0; c->sb.max = 0; }
    {
        static int ids[5] = {ID_REW, ID_FF, ID_PLAY, ID_STOP, ID_REC};
        int bx = (SR_W - 5 * 52 - 4 * 6) / 2;
        for (i = 0; i < 5; i++) {
            c = ctl_add(w, CT_BUTTON, ids[i], bx + i * 58, 96, 52, 30, "", 0);
            if (c) c->img = glyph[i];
        }
    }
    w->focus = ctl_find(w, ID_PLAY);
    if (args && *args) {
        str_ncpy(p, args, 96);
        while (strlen(p) && p[strlen(p) - 1] == ' ') p[strlen(p) - 1] = 0;
        if (p[0]) load(w, s, p);
    }
    sync_controls(w, s);
    wm_settimer(w, 110);
    return w;
}

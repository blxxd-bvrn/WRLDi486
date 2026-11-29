/* MPLAYER.C - Media Player (Windows 3.1 style): plays sounds (.WAV),
 * MIDI files (.MID) and Music Maker songs (.WMM). */
#include "wrld.h"
#include "music.h"

#define MP_W 404
#define MP_H 96
#define TB_X 14
#define TB_W 376
#define ID_PLAY 10
#define ID_PAUSE 11
#define ID_STOP 12
#define ID_EJECT 13

#define DEV_NONE 0
#define DEV_WAVE 1
#define DEV_MIDI 2

typedef struct {
    int dev, state, repeat, drag, sndref;
    char path[80];
    MSONG *song;
    long len, pos;
    unsigned rate;
} MPL;

static WINDOW *mpw;
static IMAGE *gl[4];
extern int music_open(void);

#define CM_OPEN 101
#define CM_CLOSE 102
#define CM_EXIT 103
#define CM_DWAVE 201
#define CM_DMIDI 202
#define CM_DSONG 203
#define CM_REPEAT 301
#define CM_ABOUT 401

static MENUITEM m_file[] = {
    {"&Open...", CM_OPEN, 0, NULL}, {"&Close", CM_CLOSE, 0, NULL}, {"-", 0, 0, NULL}, {"E&xit", CM_EXIT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_dev[] = {
    {"&Sound...", CM_DWAVE, 0, NULL}, {"&MIDI Sequencer...", CM_DMIDI, 0, NULL}, {"Music Maker S&ong...", CM_DSONG, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_opt[] = { {"Auto &Repeat", CM_REPEAT, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_help[] = { {"&About Media Player...", CM_ABOUT, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file}, {"&Device", 0, 0, m_dev}, {"&Options", 0, 0, m_opt}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL}
};

static IMAGE *mk_glyph(int k)
{
    IMAGE *im = img_new(16, 12, 0, C_NONE);
    GSTATE gs;
    int i;
    if (!im) return NULL;
    g_save(&gs);
    g_target(im);
    if (k == 0) for (i = 0; i < 6; i++) g_vline(5 + i, 1 + i, 11 - 2 * i, C_BLACK);
    else if (k == 1) { g_fill(4, 1, 3, 10, C_BLACK); g_fill(9, 1, 3, 10, C_BLACK); }
    else if (k == 2) g_fill(3, 1, 10, 10, C_BLACK);
    else { for (i = 0; i < 5; i++) g_hline(8 - i, 1 + i, 2 * i + 1, C_BLACK); g_fill(3, 8, 11, 3, C_BLACK); }
    g_restore(&gs);
    return im;
}

static long to_ms(MPL *p, long v)
{
    if (p->dev == DEV_WAVE) return p->rate ? v * 1000L / p->rate : 0;
    if (p->dev == DEV_MIDI && p->song) return v * 60000L / ((long)p->song->tempo * MM_TPB);
    return 0;
}

static void fmt_time(char *b, long ms)
{
    long s = ms / 1000;
    sprintf(b, "%02ld:%02ld.%ld", s / 60, s % 60, (ms % 1000) / 100);
}

static void stop_dev(MPL *p)
{
    if (p->dev == DEV_WAVE && au_state() == 1) { p->pos = au_pos(); au_stop(); }
    if (p->dev == DEV_MIDI && p->song && mp.playing) { p->pos = mp.tick; mm_stop(p->song); }
}

static void close_dev(WINDOW *w, MPL *p)
{
    stop_dev(p);
    if (p->song) { mm_free(p->song); p->song = NULL; }
    if (p->sndref) { snd_done(); p->sndref = 0; }
    p->dev = DEV_NONE;
    p->state = 0;
    p->pos = p->len = 0;
    p->path[0] = 0;
    wm_settitle(w, "Media Player");
    wm_invalidate(w);
}

static void ui_update(WINDOW *w, MPL *p)
{
    ctl_enable(w, ID_PLAY, p->dev && p->state != 1);
    ctl_enable(w, ID_PAUSE, p->state == 1);
    ctl_enable(w, ID_STOP, p->state != 0);
    ctl_enable(w, ID_EJECT, p->dev != DEV_NONE);
    wm_invalidate(w);
}

static int open_file(WINDOW *w, MPL *p, const char *path)
{
    char ext[8], t[100];
    FILE *f;
    WAVINFO wi;
    int r;
    close_dev(w, p);
    path_ext(ext, path);
    if (!strcmp(ext, "WAV")) {
        f = fopen(path, "rb");
        if (!f) { msgbox(w, "Cannot open the file.", "Media Player", MB_OK | MB_ICONEXCLAM); return 0; }
        r = wav_info(f, &wi);
        fclose(f);
        if (!r) { msgbox(w, "This is not a valid sound file. Media Player plays uncompressed (PCM) WAV files.", "Media Player", MB_OK | MB_ICONEXCLAM); return 0; }
        p->dev = DEV_WAVE;
        p->rate = wi.rate;
        while (p->rate > 22050u) p->rate /= 2;
        p->len = wi.frames / (wi.rate / p->rate);
    } else if (!strcmp(ext, "MID") || !strcmp(ext, "RMI") || !strcmp(ext, "WMM")) {
        if (music_open()) { msgbox(w, "The MIDI sequencer is being used by Music Maker. Close Music Maker first.", "Media Player", MB_OK | MB_ICONEXCLAM); return 0; }
        p->song = mm_new();
        if (!p->song) { msgbox(w, "Not enough memory.", "Media Player", MB_OK | MB_ICONSTOP); return 0; }
        mm_loadnames();
        wm_busy(1);
        r = !strcmp(ext, "WMM") ? mm_load(p->song, path) : mm_import_midi(p->song, path);
        wm_busy(0);
        if (r != 1) {
            mm_free(p->song); p->song = NULL;
            msgbox(w, r == 2 ? "The MIDI file contains no notes." : "This file cannot be played.", "Media Player", MB_OK | MB_ICONEXCLAM);
            return 0;
        }
        snd_init();
        p->sndref = 1;
        memset(&mp, 0, sizeof(mp));
        mp.pat = 0;
        p->dev = DEV_MIDI;
        p->len = mm_songend(p->song);
        if (p->len <= 0) p->len = (long)p->song->pat[0].len * MM_TPS;
    } else {
        msgbox(w, "Media Player cannot play this kind of file.\nIt plays .WAV sounds, .MID MIDI files and .WMM Music Maker songs.", "Media Player", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    str_ncpy(p->path, path, 80);
    str_upper(p->path);
    p->pos = 0;
    sprintf(t, "Media Player - %s", path_file(p->path));
    wm_settitle(w, t);
    ui_update(w, p);
    return 1;
}

static void play(WINDOW *w, MPL *p)
{
    if (!p->dev) return;
    if (p->pos >= p->len) p->pos = 0;
    if (p->dev == DEV_WAVE) {
        if (!au_play_file(p->path, p->pos)) { msgbox(w, "The sound cannot be played. No Sound Blaster was found and the PC speaker is busy.", "Media Player", MB_OK | MB_ICONEXCLAM); return; }
    } else {
        mp.loop = 0;
        mm_play(p->song, p->song->nblk ? 1 : 0, p->pos);
    }
    p->state = 1;
    ui_update(w, p);
}

static int tb_x(MPL *p, long pos) { return TB_X + (p->len > 0 ? (int)(pos * TB_W / p->len) : 0); }

static void mp_paint(MPL *p)
{
    int i, x, t;
    char b[40], b2[20];
    long ms;
    g_hline(TB_X - 2, 18, TB_W + 4, SYSC(SC_BTNSHADOW));
    g_vline(TB_X - 2, 18, 6, SYSC(SC_BTNSHADOW));
    g_hline(TB_X - 2, 23, TB_W + 4, SYSC(SC_BTNHIGHLIGHT));
    g_vline(TB_X + TB_W + 1, 18, 6, SYSC(SC_BTNHIGHLIGHT));
    g_fill(TB_X - 1, 19, TB_W + 2, 4, C_WHITE);
    for (i = 0; i <= 10; i++) {
        x = TB_X + i * TB_W / 10;
        g_vline(x, 34, i % 5 ? 3 : 5, SYSC(SC_BTNTEXT));
        if (p->dev && i % 5 == 0) {
            ms = to_ms(p, p->len * i / 10);
            sprintf(b, "%ld:%02ld", ms / 60000L, (ms / 1000L) % 60L);
            t = t_width(FNT_SANS, b);
            g_text(x - t / 2, 40, b, FNT_SANS, SYSC(SC_BTNTEXT));
        }
    }
    x = tb_x(p, p->pos);
    g_button(x - 5, 11, 11, 20, 0);
    g_rect(x - 6, 10, 13, 22, SYSC(SC_WINDOWFRAME));
    if (!p->dev) strcpy(b, "No file open");
    else sprintf(b, "%s", p->state == 1 ? "Playing" : p->state == 2 ? "Paused" : "Stopped");
    g_text(196, 60, b, FNT_SYSTEM, SYSC(SC_BTNTEXT));
    if (p->dev) {
        fmt_time(b, to_ms(p, p->pos));
        fmt_time(b2, to_ms(p, p->len));
        strcat(b, " / ");
        strcat(b, b2);
        g_text(196, 76, b, FNT_SANS, SYSC(SC_BTNTEXT));
        g_text(MP_W - 12 - t_width(FNT_SANS, p->dev == DEV_WAVE ? "Sound" : "MIDI"), 60, p->dev == DEV_WAVE ? "Sound" : "MIDI", FNT_SANS, SYSC(SC_GRAYTEXT));
    }
}

static long mp_proc(WINDOW *w, int msg, int a, long b)
{
    MPL *p = (MPL *)w->data;
    char path[96];
    long np;
    if (!p) return wm_defproc(w, msg, a, b);
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->bg = BG_FACE;
        w->icon = icon_get("MPLAYER");
        return 0;
    case WM_PAINT:
        mp_paint(p);
        return 1;
    case WM_IDLE:
        if (p->state != 1) return 1;
        if (p->dev == DEV_MIDI && p->song) {
            mm_update(p->song);
            np = mp.tick;
            if (!mp.playing) np = p->len;
        } else {
            np = au_state() == 1 ? au_pos() : p->len;
        }
        if (np >= p->len || (p->dev == DEV_WAVE && au_state() != 1) || (p->dev == DEV_MIDI && !mp.playing)) {
            p->pos = p->len;
            p->state = 0;
            if (p->repeat) { p->pos = 0; play(w, p); }
            ui_update(w, p);
            return 1;
        }
        if (tb_x(p, np) != tb_x(p, p->pos) || to_ms(p, np) / 100 != to_ms(p, p->pos) / 100) {
            p->pos = np;
            wm_invalrect(w, 0, 0, MP_W, 34);
            wm_invalrect(w, 190, 72, MP_W - 190, 20);
        }
        return 1;
    case WM_LBUTTONDOWN:
        if (p->dev && (int)b >= 8 && (int)b < 34 && a >= TB_X - 8 && a <= TB_X + TB_W + 8) {
            p->drag = 1;
            stop_dev(p);
            wm_send(w, WM_MOUSEMOVE, a, b);
        }
        return 1;
    case WM_MOUSEMOVE:
        if (p->drag) {
            int x = a < TB_X ? TB_X : a > TB_X + TB_W ? TB_X + TB_W : a;
            p->pos = (long)(x - TB_X) * p->len / TB_W;
            wm_invalrect(w, 0, 0, MP_W, 34);
            wm_invalrect(w, 190, 72, MP_W - 190, 20);
        }
        return 1;
    case WM_LBUTTONUP:
        if (p->drag) {
            p->drag = 0;
            if (p->state == 1) play(w, p);
        }
        return 1;
    case WM_INITMENU:
        menu_check(m_bar, CM_REPEAT, p->repeat);
        menu_gray(m_bar, CM_CLOSE, !p->dev);
        return 0;
    case WM_KEY:
        if (a == ' ') { wm_send(w, WM_COMMAND, p->state == 1 ? ID_PAUSE : ID_PLAY, CN_CLICKED); return 1; }
        return 0;
    case WM_COMMAND:
        switch (a) {
        case ID_PLAY: if (b == CN_CLICKED) play(w, p); return 1;
        case ID_PAUSE: if (b == CN_CLICKED && p->state == 1) { stop_dev(p); p->state = 2; ui_update(w, p); } return 1;
        case ID_STOP: if (b == CN_CLICKED) { stop_dev(p); p->state = 0; p->pos = 0; ui_update(w, p); } return 1;
        case ID_EJECT: case CM_CLOSE: close_dev(w, p); ui_update(w, p); return 1;
        case CM_OPEN: case CM_DWAVE: case CM_DMIDI: case CM_DSONG: {
            const char *flt = "Media Files|*.WAV|Sounds (*.WAV)|*.WAV|MIDI Files (*.MID)|*.MID|Music Maker Songs (*.WMM)|*.WMM";
            if (a == CM_DWAVE) { path_join(path, g_home, "SOUNDS\\*.WAV"); flt = "Sounds (*.WAV)|*.WAV"; }
            else if (a == CM_DMIDI) { path_join(path, g_home, "MUSIC\\*.MID"); flt = "MIDI Files (*.MID)|*.MID"; }
            else if (a == CM_DSONG) { path_join(path, g_home, "MUSIC\\*.WMM"); flt = "Music Maker Songs (*.WMM)|*.WMM"; }
            else path_join(path, g_home, "SOUNDS\\*.WAV");
            if (filedlg(w, "Open", path, flt, 0) == IDOK) { if (open_file(w, p, path)) play(w, p); }
            return 1;
        }
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case CM_REPEAT: p->repeat = !p->repeat; return 1;
        case CM_ABOUT:
            aboutbox(w, "Media Player", "Plays sounds (.WAV) on a Sound Blaster or the PC speaker, and MIDI files and Music Maker songs on an MPU-401 or FM synthesizer.", w->icon);
            return 1;
        }
        return 0;
    case WM_SAVESTATE:
        if (b && p->path[0]) strcpy((char *)(void far *)b, p->path);
        return 1;
    case WM_DESTROY:
        close_dev(w, p);
        free(p);
        w->data = NULL;
        mpw = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

void mplayer_release(void)
{
    if (mpw && mpw->data) {
        MPL *p = (MPL *)mpw->data;
        if (p->dev == DEV_MIDI) { close_dev(mpw, p); ui_update(mpw, p); }
    }
}

WINDOW *mplayer_main(const char *args)
{
    MPL *p;
    WINDOW *w;
    CONTROL *c;
    char path[96];
    int i;
    static int ids[4] = {ID_PLAY, ID_PAUSE, ID_STOP, ID_EJECT};
    if (mpw) {
        wm_activate(mpw);
        if (args && *args && mpw->data) { if (open_file(mpw, (MPL *)mpw->data, args)) play(mpw, (MPL *)mpw->data); }
        return mpw;
    }
    p = (MPL *)calloc(1, sizeof(MPL));
    if (!p) return NULL;
    for (i = 0; i < 4; i++) if (!gl[i]) gl[i] = mk_glyph(i);
    w = wm_create("Media Player", CW_DEFAULT, CW_DEFAULT, 10, 10, WS_FIXEDWIN | WS_IDLE | WS_BGIDLE, mp_proc, p, NULL);
    if (!w) { free(p); return NULL; }
    mpw = w;
    wm_sizeclient(w, MP_W, MP_H);
    for (i = 0; i < 4; i++) {
        c = ctl_add(w, CT_BUTTON, ids[i], 14 + i * 42, 58, 38, 28, "", CF_NOFOCUS);
        if (c) c->img = gl[i];
    }
    w->focus = NULL;
    ui_update(w, p);
    if (args && *args) {
        str_ncpy(path, args, 96);
        while (strlen(path) && path[strlen(path) - 1] == ' ') path[strlen(path) - 1] = 0;
        if (path[0] && open_file(w, p, path)) play(w, p);
    }
    return w;
}

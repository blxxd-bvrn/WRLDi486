/*
 * MUSUI.C - Classic WRLD Music Maker: main window, toolbar, song editor,
 * pattern (step) sequencer and piano roll (MIDI editor).
 */
#include "wrld.h"
#include "music.h"

#define TB_H 30
#define ST_H 18
#define SB_W 17
#define ID_VS 90
#define ID_HS 91

#define V_SONG  0
#define V_PAT   1
#define V_PIANO 2

#define SG_HW 100
#define SG_RH 16
#define SG_TH 28
#define PS_HW 156
#define PS_RH 18
#define PS_ROW 20
#define PS_SW 14
#define PR_KW 44
#define PR_RH 16
#define PR_VH 42
#define PR_KH 8

#define D_NONE 0
#define D_NOTEMOVE 1
#define D_NOTESIZE 2
#define D_VEL 3
#define D_PAINT 4
#define D_BLOCK 5
#define D_TB 6
#define D_KEYB 7
#define D_ERASE 8
#define D_CLIP 9

typedef struct {
    MSONG *s;
    int view, cur_ch, snap, zoom, ghost, oct, bw;
    int pr_top, pr_hoff, ps_top, ps_hoff, sg_hoff, sg_sel, sg_clip, vtrk;
    long songpos;
    int drag, dn, dgrab, dkey, dval, dtrk;
    int tbp, tbin, lastlen, lastvel, prevkey;
    long lastplay;
    int upat, unn;
    MNOTE far *un;
    int hint;
    int vrec, vbar;
    char vfile[80];
    long vlast;
} MM;

static WINDOW *mmw;
static int chcol[8] = {C_RED, C_YELLOW, C_LIME, C_CYAN, C_MAGENTA, C_BLUE, C_OLIVE, C_TEAL};
static int patcol[6] = {C_CYAN, C_LIME, C_YELLOW, C_MAGENTA, C_RED, C_SILVER};

/* menu ids */
#define CM_NEW 101
#define CM_OPEN 102
#define CM_SAVE 103
#define CM_SAVEAS 104
#define CM_IMPORT 105
#define CM_EXPORT 106
#define CM_EXIT 107
#define CM_UNDO 201
#define CM_CLEARCH 202
#define CM_TRUP 203
#define CM_TRDN 204
#define CM_OCTUP 205
#define CM_OCTDN 206
#define CM_QUANT 207
#define CM_SELALL 208
#define CM_PNEW 301
#define CM_PCLONE 302
#define CM_PDEL 303
#define CM_PPROP 304
#define CM_PPREV 305
#define CM_PNEXT 306
#define CM_CADD 401
#define CM_CSET 402
#define CM_CDEL 403
#define CM_CUP 404
#define CM_CDOWN 405
#define CM_SOUNDS 406
#define CM_VSONG 501
#define CM_VPAT 502
#define CM_VPIANO 503
#define CM_ZIN 504
#define CM_ZOUT 505
#define CM_GHOST 506
#define CM_SNAP1 510
#define CM_SNAP2 511
#define CM_SNAP4 512
#define CM_SNAP8 513
#define CM_SNAP16 514
#define CM_PLAY 601
#define CM_STOP 602
#define CM_REC 603
#define CM_MPAT 604
#define CM_MSONG 605
#define CM_LOOP 606
#define CM_METRO 607
#define CM_HOME 608
#define CM_VOCAL 609
#define CM_DAUTO 701
#define CM_DFM 702
#define CM_DSPK 703
#define CM_PROJ 704
#define CM_HELP 801
#define CM_ABOUT 802

static MENUITEM m_file[] = {
    {"&New\tCtrl+N", CM_NEW, 0, NULL}, {"&Open...\tCtrl+O", CM_OPEN, 0, NULL}, {"&Save\tCtrl+S", CM_SAVE, 0, NULL},
    {"Save &As...", CM_SAVEAS, 0, NULL}, {"-", 0, 0, NULL}, {"&Import MIDI File...", CM_IMPORT, 0, NULL},
    {"&Export MIDI File...", CM_EXPORT, 0, NULL}, {"-", 0, 0, NULL}, {"E&xit", CM_EXIT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_edit[] = {
    {"&Undo\tCtrl+Z", CM_UNDO, 0, NULL}, {"-", 0, 0, NULL}, {"&Select All Notes\tCtrl+A", CM_SELALL, 0, NULL},
    {"&Clear Channel Notes", CM_CLEARCH, 0, NULL}, {"-", 0, 0, NULL},
    {"Transpose &Up\tCtrl+Up", CM_TRUP, 0, NULL}, {"Transpose &Down\tCtrl+Down", CM_TRDN, 0, NULL},
    {"&Octave Up", CM_OCTUP, 0, NULL}, {"Octave Do&wn", CM_OCTDN, 0, NULL}, {"-", 0, 0, NULL},
    {"&Quantize to Snap", CM_QUANT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_pat[] = {
    {"&New Pattern", CM_PNEW, 0, NULL}, {"&Clone Pattern", CM_PCLONE, 0, NULL}, {"&Delete Pattern", CM_PDEL, 0, NULL},
    {"-", 0, 0, NULL}, {"&Properties...", CM_PPROP, 0, NULL}, {"-", 0, 0, NULL},
    {"P&revious\tPgUp", CM_PPREV, 0, NULL}, {"Ne&xt\tPgDn", CM_PNEXT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_chan[] = {
    {"&Add Channel...", CM_CADD, 0, NULL}, {"Channel &Settings...", CM_CSET, 0, NULL}, {"&Delete Channel", CM_CDEL, 0, NULL},
    {"-", 0, 0, NULL}, {"Move &Up", CM_CUP, 0, NULL}, {"Move Do&wn", CM_CDOWN, 0, NULL}, {"-", 0, 0, NULL},
    {"&Custom Sound Editor...\tF8", CM_SOUNDS, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_snap[] = {
    {"1/&64 Note", CM_SNAP1, MF_RADIO, NULL}, {"1/&32 Note", CM_SNAP2, MF_RADIO, NULL}, {"1/1&6 Note (Step)", CM_SNAP4, MF_RADIO, NULL},
    {"1/&8 Note", CM_SNAP8, MF_RADIO, NULL}, {"1/&4 Note (Beat)", CM_SNAP16, MF_RADIO, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_view[] = {
    {"&Song Editor\tF5", CM_VSONG, MF_RADIO, NULL}, {"&Pattern Sequencer\tF6", CM_VPAT, MF_RADIO, NULL},
    {"P&iano Roll (MIDI Editor)\tF7", CM_VPIANO, MF_RADIO, NULL}, {"-", 0, 0, NULL},
    {"Zoom &In\t+", CM_ZIN, 0, NULL}, {"Zoom &Out\t-", CM_ZOUT, 0, NULL}, {"&Ghost Notes", CM_GHOST, 0, NULL},
    {"S&nap", 0, 0, m_snap}, {NULL, 0, 0, NULL}
};
static MENUITEM m_play[] = {
    {"&Play / Stop\tSpace", CM_PLAY, 0, NULL}, {"&Stop", CM_STOP, 0, NULL}, {"&Record\tCtrl+R", CM_REC, 0, NULL},
    {"-", 0, 0, NULL}, {"P&attern Mode", CM_MPAT, MF_RADIO, NULL}, {"So&ng Mode", CM_MSONG, MF_RADIO, NULL},
    {"-", 0, 0, NULL}, {"&Loop Song", CM_LOOP, 0, NULL}, {"&Metronome", CM_METRO, 0, NULL}, {"-", 0, 0, NULL},
    {"Re&wind\tHome", CM_HOME, 0, NULL}, {"-", 0, 0, NULL},
    {"Record &Vocal...\tF9", CM_VOCAL, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_dev[] = {
    {"&MIDI + FM (Automatic)", CM_DAUTO, MF_RADIO, NULL}, {"&FM Synthesizer Only", CM_DFM, MF_RADIO, NULL},
    {"&PC Speaker Only", CM_DSPK, MF_RADIO, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_opt[] = {
    {"&Output Device", 0, 0, m_dev}, {"-", 0, 0, NULL}, {"&Project Settings...", CM_PROJ, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&How to Make a Song", CM_HELP, 0, NULL}, {"-", 0, 0, NULL}, {"&About Music Maker...", CM_ABOUT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file}, {"&Edit", 0, 0, m_edit}, {"&Pattern", 0, 0, m_pat}, {"&Channel", 0, 0, m_chan},
    {"&View", 0, 0, m_view}, {"P&lay", 0, 0, m_play}, {"&Options", 0, 0, m_opt}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL}
};

/* ------------------------------------------------------------ toolbar */
#define TB_PLAY 1
#define TB_STOP 2
#define TB_REC 3
#define TB_MODE 4
#define TB_TMINUS 5
#define TB_TEMPO 6
#define TB_TPLUS 7
#define TB_PPREV 8
#define TB_PAT 9
#define TB_PNEXT 10
#define TB_VSONG 11
#define TB_VPAT 12
#define TB_VPIANO 13
#define TB_POS 14
#define TB_FM 15

typedef struct { int id, x, w; char *label; } TBI;
static TBI tbi[] = {
    {TB_PLAY, 4, 28, ""}, {TB_STOP, 33, 28, ""}, {TB_REC, 62, 28, ""},
    {TB_MODE, 96, 48, ""},
    {TB_TMINUS, 150, 16, "-"}, {TB_TEMPO, 166, 40, ""}, {TB_TPLUS, 206, 16, "+"},
    {TB_PPREV, 228, 16, "<"}, {TB_PAT, 244, 30, ""}, {TB_PNEXT, 274, 16, ">"},
    {TB_VSONG, 296, 50, "Song"}, {TB_VPAT, 346, 60, "Pattern"}, {TB_VPIANO, 406, 50, "Piano"},
    {TB_POS, 462, 84, ""}, {TB_FM, 552, 66, "Sounds"},
    {0, 0, 0, NULL}
};

static int is_led(int id) { return id == TB_TEMPO || id == TB_PAT || id == TB_POS; }

static void led(int x, int y, int w, const char *t, int col)
{
    g_fill(x, y, w, 20, C_BLACK);
    g_rect(x, y, w, 20, C_GRAY);
    g_textc(x, y + 2, w, t, FNT_FIXED, col);
}

static void tb_paint(WINDOW *w, MM *m)
{
    int i, x, pressed, on;
    char b[24];
    MSONG *s = m->s;
    g_fill(0, 0, wm_cw(w), TB_H, SYSC(SC_BTNFACE));
    g_hline(0, TB_H - 1, wm_cw(w), SYSC(SC_WINDOWFRAME));
    for (i = 0; tbi[i].id; i++) {
        TBI *t = &tbi[i];
        x = t->x;
        if (is_led(t->id)) {
            if (t->id == TB_TEMPO) { sprintf(b, "%3d", s->tempo); led(x, 5, t->w, b, C_LIME); }
            else if (t->id == TB_PAT) { sprintf(b, "%02d", mp.pat + 1); led(x, 5, t->w, b, C_YELLOW); }
            else {
                long tk = mp.playing ? mp.tick : (mp.mode ? m->songpos : 0);
                int tpb = mm_tpbar(s);
                if (tk < 0) tk = 0;
                sprintf(b, "%03ld:%d:%02d", tk / tpb + 1, (int)((tk % tpb) / MM_TPB) + 1, (int)((tk % MM_TPB) / MM_TPS) + 1);
                led(x, 5, t->w, b, C_CYAN);
            }
            continue;
        }
        pressed = (m->drag == D_TB && m->tbp == t->id && m->tbin);
        on = (t->id == TB_PLAY && mp.playing) || (t->id == TB_REC && mp.rec) ||
             (t->id == TB_VSONG && m->view == V_SONG) || (t->id == TB_VPAT && m->view == V_PAT) || (t->id == TB_VPIANO && m->view == V_PIANO);
        g_rect(x, 4, t->w, 22, SYSC(SC_WINDOWFRAME));
        if (pressed || on) {
            g_fill(x + 1, 5, t->w - 2, 20, on && !pressed ? C_SILVER : SYSC(SC_BTNFACE));
            if (on && !pressed) g_dither(x + 1, 5, t->w - 2, 20, C_WHITE, C_SILVER);
            g_hline(x + 1, 5, t->w - 2, SYSC(SC_BTNSHADOW));
            g_vline(x + 1, 5, 20, SYSC(SC_BTNSHADOW));
        } else g_button(x + 1, 5, t->w - 2, 20, 0);
        {
            int o = (pressed || on) ? 1 : 0, cx = x + t->w / 2 + o, cy = 15 + o, k;
            switch (t->id) {
            case TB_PLAY:
                for (k = 0; k < 6; k++) g_vline(cx - 3 + k, cy - 6 + k, 13 - 2 * k, mp.playing ? C_GREEN : C_BLACK);
                break;
            case TB_STOP: g_fill(cx - 5, cy - 5, 10, 10, C_BLACK); break;
            case TB_REC: g_ellipse(cx - 5, cy - 5, 11, 11, mp.rec ? C_RED : C_MAROON, 1); break;
            case TB_MODE:
                g_textc(x + o, 7 + o, t->w, mp.mode ? "SONG" : "PAT", FNT_SYSTEM, mp.mode ? C_NAVY : C_MAROON);
                break;
            default:
                g_textc(x + o, 7 + o, t->w, t->label, FNT_SYSTEM, SYSC(SC_BTNTEXT));
            }
        }
    }
}

static int tb_hit(int x, int y)
{
    int i;
    if (y < 4 || y >= 26) return 0;
    for (i = 0; tbi[i].id; i++) if (x >= tbi[i].x && x < tbi[i].x + tbi[i].w) return tbi[i].id;
    return 0;
}

/* ------------------------------------------------------------ helpers */
static void view_rect(WINDOW *w, RECT *r) { r_set(r, 0, TB_H, wm_cw(w) - SB_W, wm_ch(w) - TB_H - ST_H - SB_W); }
static MPAT *curpat(MM *m) { return &m->s->pat[mp.pat < m->s->npat ? mp.pat : 0]; }
static long patticks(MM *m) { return (long)curpat(m)->len * MM_TPS; }

static void undo_save(MM *m)
{
    MPAT *p = curpat(m);
    if (m->un) { farfree(m->un); m->un = NULL; }
    m->upat = mp.pat;
    m->unn = p->nn;
    if (p->nn) {
        m->un = (MNOTE far *)farmalloc((long)p->nn * sizeof(MNOTE));
        if (!m->un) { m->upat = -1; return; }
        memcpy(m->un, p->n, (unsigned)p->nn * sizeof(MNOTE));
    }
    m->s->dirty = 1;
}

static void undo_do(WINDOW *w, MM *m)
{
    MPAT *p;
    int i;
    if (m->upat < 0 || m->upat >= m->s->npat) return;
    p = &m->s->pat[m->upat];
    {
        MNOTE far *tmp = NULL;
        int tn = p->nn;
        if (tn) {
            tmp = (MNOTE far *)farmalloc((long)tn * sizeof(MNOTE));
            if (!tmp) return;
            memcpy(tmp, p->n, (unsigned)tn * sizeof(MNOTE));
        }
        p->nn = 0;
        for (i = 0; i < m->unn; i++) mm_addnote(p, m->un[i].ch, m->un[i].start, m->un[i].len, m->un[i].key, m->un[i].vel);
        if (m->un) farfree(m->un);
        m->un = tmp;
        m->unn = tn;
    }
    mp.pat = m->upat;
    wm_invalidate(w);
}

static void set_scrollbars(WINDOW *w, MM *m)
{
    CONTROL *vs = ctl_find(w, ID_VS), *hs = ctl_find(w, ID_HS);
    RECT v;
    int vis, total;
    view_rect(w, &v);
    if (!vs || !hs) return;
    vs->r.l = wm_cw(w) - SB_W; vs->r.t = TB_H - 1; vs->r.r = wm_cw(w); vs->r.b = v.b + 1;
    hs->r.l = -1; hs->r.t = v.b; hs->r.r = wm_cw(w) - SB_W + 1; hs->r.b = v.b + SB_W;
    switch (m->view) {
    case V_SONG:
        vis = (v.r - SG_HW) / m->bw;
        hs->sb.min = 0; hs->sb.max = MM_BARS - vis > 0 ? MM_BARS - vis : 0; hs->sb.page = vis > 1 ? vis - 1 : 1;
        if (m->sg_hoff > hs->sb.max) m->sg_hoff = hs->sb.max;
        hs->sb.pos = m->sg_hoff;
        vs->sb.min = 0; vs->sb.max = 0; vs->sb.pos = 0;
        break;
    case V_PAT:
        vis = (v.r - PS_HW) / PS_SW;
        total = curpat(m)->len;
        hs->sb.min = 0; hs->sb.max = total - vis > 0 ? total - vis : 0; hs->sb.page = vis > 4 ? vis - 4 : 1;
        if (m->ps_hoff > hs->sb.max) m->ps_hoff = hs->sb.max;
        hs->sb.pos = m->ps_hoff;
        vis = (v.b - v.t - PS_RH - 24) / PS_ROW;
        vs->sb.min = 0; vs->sb.max = m->s->nch - vis > 0 ? m->s->nch - vis : 0; vs->sb.page = vis > 1 ? vis : 1;
        if (m->ps_top > vs->sb.max) m->ps_top = vs->sb.max;
        vs->sb.pos = m->ps_top;
        break;
    case V_PIANO:
        vis = (v.r - PR_KW) / (m->zoom * MM_TPS);
        total = curpat(m)->len;
        hs->sb.min = 0; hs->sb.max = total - vis > 0 ? total - vis : 0; hs->sb.page = vis > 4 ? vis - 4 : 1;
        if (m->pr_hoff > hs->sb.max) m->pr_hoff = hs->sb.max;
        hs->sb.pos = m->pr_hoff;
        vis = (v.b - v.t - PR_RH - PR_VH) / PR_KH;
        vs->sb.min = 0; vs->sb.max = 128 - vis > 0 ? 128 - vis : 0; vs->sb.page = vis > 4 ? vis - 4 : 1;
        if (127 - m->pr_top > vs->sb.max) m->pr_top = 127 - vs->sb.max;
        if (m->pr_top > 127) m->pr_top = 127;
        vs->sb.pos = 127 - m->pr_top;
        break;
    }
    ctl_invalidate(vs);
    ctl_invalidate(hs);
}

static void center_keys(WINDOW *w, MM *m)
{
    MPAT *p = curpat(m);
    RECT v;
    int i, hi = -1, lo = 128, vis, mid;
    view_rect(w, &v);
    vis = (v.b - v.t - PR_RH - PR_VH) / PR_KH;
    for (i = 0; i < p->nn; i++)
        if (p->n[i].ch == m->cur_ch) { if (p->n[i].key > hi) hi = p->n[i].key; if (p->n[i].key < lo) lo = p->n[i].key; }
    mid = hi >= 0 ? (hi + lo) / 2 : m->s->ch[m->cur_ch].key;
    m->pr_top = mid + vis / 2;
    if (m->pr_top > 127) m->pr_top = 127;
    if (m->pr_top < vis - 1) m->pr_top = vis - 1;
}

static void set_view(WINDOW *w, MM *m, int v)
{
    if (v == V_PIANO && (m->view != V_PIANO || m->prevkey < 0)) center_keys(w, m);
    m->view = v;
    m->drag = D_NONE;
    set_scrollbars(w, m);
    wm_invalidate(w);
}

static void update_title(WINDOW *w, MM *m)
{
    char t[96];
    sprintf(t, "Classic WRLD Music Maker - %s", m->s->path[0] ? path_file(m->s->path) : "(Untitled)");
    wm_settitle(w, t);
}

/* ------------------------------------------------------------ song editor */
static void song_paint(WINDOW *w, MM *m)
{
    MSONG *s = m->s;
    RECT v;
    int i, x, y, bars, b, gx = SG_HW, tpb = mm_tpbar(s);
    char lbl[24];
    GSTATE gs;
    view_rect(w, &v);
    bars = (v.r - gx) / m->bw + 1;
    g_fill(0, v.t, gx, SG_RH, SYSC(SC_BTNFACE));
    g_text(4, v.t + 1, "Tracks", FNT_SANS, SYSC(SC_BTNTEXT));
    g_fill(gx, v.t, v.r - gx, SG_RH, C_SILVER);
    for (b = 0; b <= bars; b++) {
        x = gx + b * m->bw;
        if (m->sg_hoff + b >= MM_BARS) break;
        g_vline(x, v.t + ((m->sg_hoff + b) % 4 ? 10 : 2), SG_RH - ((m->sg_hoff + b) % 4 ? 10 : 2), C_BLACK);
        if ((m->sg_hoff + b) % 4 == 0 || m->bw >= 32) {
            sprintf(lbl, "%d", m->sg_hoff + b + 1);
            g_text(x + 2, v.t + 1, lbl, FNT_SANS, C_BLACK);
        }
    }
    g_hline(0, v.t + SG_RH - 1, v.r, C_BLACK);
    for (i = 0; i < MM_TRK; i++) {
        y = v.t + SG_RH + i * SG_TH;
        g_button(0, y, gx - 1, SG_TH, 0);
        g_fill(6, y + 9, 10, 10, s->trkmute[i] ? C_GREEN : C_LIME);
        g_rect(6, y + 9, 10, 10, C_BLACK);
        g_text(22, y + 7, s->trkname[i], FNT_SANS, SYSC(SC_BTNTEXT));
        g_fill(gx, y, v.r - gx, SG_TH, (i & 1) ? C_WHITE : C_SILVER);
        for (b = 0; b <= bars; b++) {
            x = gx + b * m->bw;
            g_vline(x, y, SG_TH, (m->sg_hoff + b) % 4 ? C_SILVER : C_GRAY);
        }
        g_hline(0, y + SG_TH - 1, v.r, C_GRAY);
    }
    y = v.t + SG_RH + MM_TRK * SG_TH;
    if (y < v.b) g_fill(0, y, v.r, v.b - y, C_GRAY);
    g_save(&gs);
    g_cliprel(gx, v.t + SG_RH, v.r - gx, MM_TRK * SG_TH);
    for (i = 0; i < s->nblk; i++) {
        MBLOCK *bk = &s->blk[i];
        int pb = mm_patbars(s, bk->pat), col = patcol[bk->pat % 6];
        x = gx + ((int)bk->bar - m->sg_hoff) * m->bw;
        y = v.t + SG_RH + bk->trk * SG_TH + 2;
        if (x > v.r || x + pb * m->bw < gx) continue;
        g_fill(x + 1, y, pb * m->bw - 1, SG_TH - 5, s->trkmute[bk->trk] ? C_GRAY : col);
        g_rect(x + 1, y, pb * m->bw - 1, SG_TH - 5, C_BLACK);
        if (i == m->sg_sel) g_rect(x + 2, y + 1, pb * m->bw - 3, SG_TH - 7, C_WHITE);
        sprintf(lbl, "%d %s", bk->pat + 1, s->pat[bk->pat].name);
        {
            GSTATE g2;
            g_save(&g2);
            g_cliprel(x + 2, y, pb * m->bw - 4, SG_TH - 5);
            g_text(x + 4, y + 5, lbl, FNT_SANS, C_BLACK);
            g_restore(&g2);
        }
    }
    for (i = 0; i < s->nclip; i++) {
        MCLIP *c = &s->clip[i];
        int cb = mm_clipbars(s, i), k, cw;
        x = gx + ((int)c->bar - m->sg_hoff) * m->bw;
        y = v.t + SG_RH + c->trk * SG_TH + 2;
        cw = cb * m->bw - 1;
        if (x > v.r || x + cw < gx) continue;
        g_fill(x + 1, y, cw, SG_TH - 5, c->frames ? (s->trkmute[c->trk] ? C_GRAY : C_GREEN) : C_MAROON);
        g_rect(x + 1, y, cw, SG_TH - 5, C_BLACK);
        for (k = 4; k < cw - 2; k += 3) {
            int a = 2 + ((k * 7 + i * 13) % 9);
            g_vline(x + 1 + k, y + (SG_TH - 5) / 2 - a / 2, a, C_LIME);
        }
        if (i == m->sg_clip) g_rect(x + 2, y + 1, cw - 2, SG_TH - 7, C_WHITE);
        {
            GSTATE g2;
            g_save(&g2);
            g_cliprel(x + 2, y, cw - 3, SG_TH - 5);
            g_fill(x + 3, y + 3, 6, 9, C_BLACK);
            g_fill(x + 4, y + 4, 4, 5, C_SILVER);
            sprintf(lbl, "%s", c->frames ? path_file(c->file) : "(missing)");
            g_text(x + 12, y + 5, lbl, FNT_SANS, C_WHITE);
            g_restore(&g2);
        }
    }
    {
        long end = mm_songend(s), pos = (mp.playing && mp.mode == 1) ? mp.tick : m->songpos;
        x = gx + (int)((end * m->bw) / tpb) - m->sg_hoff * m->bw;
        if (end > 0 && x >= gx && x < v.r) g_fill(x, v.t + SG_RH, 2, MM_TRK * SG_TH, C_BLUE);
        x = gx + (int)((pos * m->bw) / tpb) - m->sg_hoff * m->bw;
        if (x >= gx && x < v.r) {
            g_vline(x, v.t + SG_RH, MM_TRK * SG_TH, C_RED);
            g_restore(&gs);
            for (i = 0; i < 5; i++) g_hline(x - 4 + i, v.t + 8 + i, 9 - 2 * i, C_RED);
            return;
        }
    }
    g_restore(&gs);
}

static int song_hit(WINDOW *w, MM *m, int x, int y, int *trk, int *bar)
{
    RECT v;
    view_rect(w, &v);
    if (x < SG_HW || y < v.t + SG_RH || y >= v.t + SG_RH + MM_TRK * SG_TH || x >= v.r) return 0;
    *trk = (y - v.t - SG_RH) / SG_TH;
    *bar = m->sg_hoff + (x - SG_HW) / m->bw;
    return *bar < MM_BARS;
}

static int block_fits(MSONG *s, int skip, int trk, int bar, int pat)
{
    int i, pb = mm_patbars(s, pat);
    if (bar < 0 || bar + pb > MM_BARS || trk < 0 || trk >= MM_TRK) return 0;
    for (i = 0; i < s->nblk; i++) {
        int b0, b1;
        if (i == skip || s->blk[i].trk != trk) continue;
        b0 = s->blk[i].bar; b1 = b0 + mm_patbars(s, s->blk[i].pat);
        if (bar < b1 && bar + pb > b0) return 0;
    }
    for (i = 0; i < s->nclip; i++) {
        int b0 = s->clip[i].bar, b1 = b0 + mm_clipbars(s, i);
        if (s->clip[i].trk == trk && bar < b1 && bar + pb > b0) return 0;
    }
    return 1;
}

static int clip_fits(MSONG *s, int skip, int trk, int bar)
{
    int i, cb = mm_clipbars(s, skip);
    if (bar < 0 || bar + cb > MM_BARS) return 0;
    for (i = 0; i < s->nblk; i++) {
        int b0 = s->blk[i].bar, b1 = b0 + mm_patbars(s, s->blk[i].pat);
        if (s->blk[i].trk == trk && bar < b1 && bar + cb > b0) return 0;
    }
    for (i = 0; i < s->nclip; i++) {
        int b0 = s->clip[i].bar, b1 = b0 + mm_clipbars(s, i);
        if (i != skip && s->clip[i].trk == trk && bar < b1 && bar + cb > b0) return 0;
    }
    return 1;
}

static void song_mouse(WINDOW *w, MM *m, int msg, int x, int y)
{
    MSONG *s = m->s;
    RECT v;
    int trk, bar, bi;
    view_rect(w, &v);
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
        if (y >= v.t && y < v.t + SG_RH && x >= SG_HW) {
            m->songpos = (long)(m->sg_hoff + (x - SG_HW) / m->bw) * mm_tpbar(s);
            if (mp.playing && mp.mode == 1) mm_play(s, 1, m->songpos);
            wm_invalidate(w);
            return;
        }
        if (x < SG_HW && y >= v.t + SG_RH && y < v.t + SG_RH + MM_TRK * SG_TH) {
            trk = (y - v.t - SG_RH) / SG_TH;
            if (msg == WM_LBUTTONDBLCLK || x >= 20) {
                if (msg == WM_LBUTTONDBLCLK) {
                    char nm[12];
                    strcpy(nm, s->trkname[trk]);
                    if (inputbox(w, "Track Name", "&Name:", nm, 12) == IDOK && nm[0]) { strcpy(s->trkname[trk], nm); s->dirty = 1; }
                }
            } else { s->trkmute[trk] ^= 1; s->dirty = 1; }
            wm_invalidate(w);
            return;
        }
        if (!song_hit(w, m, x, y, &trk, &bar)) return;
        bi = mm_clipat(s, trk, bar);
        if (bi >= 0) {
            m->sg_clip = bi;
            m->sg_sel = -1;
            if (msg == WM_LBUTTONDBLCLK) {
                char cmd[96];
                sprintf(cmd, "SOUNDREC %s", s->clip[bi].file);
                app_run(cmd, NULL);
                return;
            }
            m->drag = D_CLIP;
            m->dgrab = bar - s->clip[bi].bar;
            wm_invalidate(w);
            return;
        }
        m->sg_clip = -1;
        bi = mm_blockat(s, trk, bar);
        if (bi >= 0) {
            m->sg_sel = bi;
            if (msg == WM_LBUTTONDBLCLK) {
                mp.pat = s->blk[bi].pat;
                set_view(w, m, V_PAT);
                return;
            }
            m->drag = D_BLOCK;
            m->dgrab = bar - s->blk[bi].bar;
            wm_invalidate(w);
            return;
        }
        if (block_fits(s, -1, trk, bar, mp.pat) && s->nblk < MM_BLK) {
            s->blk[s->nblk].trk = trk; s->blk[s->nblk].bar = bar; s->blk[s->nblk].pat = mp.pat;
            m->sg_sel = s->nblk++;
            s->dirty = 1;
            m->drag = D_BLOCK;
            m->dgrab = 0;
        } else wm_beep();
        wm_invalidate(w);
        return;
    }
    if (msg == WM_RBUTTONDOWN || (msg == WM_MOUSEMOVE && m->drag == D_ERASE)) {
        if (msg == WM_RBUTTONDOWN) m->drag = D_ERASE;
        if (song_hit(w, m, x, y, &trk, &bar) && (bi = mm_clipat(s, trk, bar)) >= 0) {
            if (mp.clipon) mm_stop(s);
            mm_delclip(s, bi);
            m->sg_clip = -1;
            wm_invalidate(w);
            return;
        }
        if (song_hit(w, m, x, y, &trk, &bar) && (bi = mm_blockat(s, trk, bar)) >= 0) {
            s->blk[bi] = s->blk[--s->nblk];
            m->sg_sel = -1;
            s->dirty = 1;
            wm_invalidate(w);
        }
        return;
    }
    if (msg == WM_MOUSEMOVE && m->drag == D_BLOCK && m->sg_sel >= 0 && m->sg_sel < s->nblk) {
        if (x < SG_HW) x = SG_HW;
        trk = (y - v.t - SG_RH) / SG_TH;
        if (y < v.t + SG_RH) trk = 0;
        if (trk >= MM_TRK) trk = MM_TRK - 1;
        if (trk < 0) trk = 0;
        bar = m->sg_hoff + (x - SG_HW) / m->bw - m->dgrab;
        if (bar < 0) bar = 0;
        if ((bar != s->blk[m->sg_sel].bar || trk != s->blk[m->sg_sel].trk) && block_fits(s, m->sg_sel, trk, bar, s->blk[m->sg_sel].pat)) {
            s->blk[m->sg_sel].bar = bar;
            s->blk[m->sg_sel].trk = trk;
            s->dirty = 1;
            wm_invalidate(w);
        }
    }
    if (msg == WM_MOUSEMOVE && m->drag == D_CLIP && m->sg_clip >= 0 && m->sg_clip < s->nclip) {
        MCLIP *c = &s->clip[m->sg_clip];
        if (x < SG_HW) x = SG_HW;
        trk = (y - v.t - SG_RH) / SG_TH;
        if (y < v.t + SG_RH) trk = 0;
        if (trk >= MM_TRK) trk = MM_TRK - 1;
        if (trk < 0) trk = 0;
        bar = m->sg_hoff + (x - SG_HW) / m->bw - m->dgrab;
        if (bar < 0) bar = 0;
        if ((bar != (int)c->bar || trk != c->trk) && clip_fits(s, m->sg_clip, trk, bar)) {
            c->bar = bar; c->trk = trk;
            s->dirty = 1;
            wm_invalidate(w);
        }
    }
}

/* ------------------------------------------------------------ pattern sequencer */
static int step_on(MPAT *p, int ch, int step, int *len)
{
    int i;
    for (i = 0; i < p->nn; i++)
        if (p->n[i].ch == ch && p->n[i].start >= (unsigned)(step * MM_TPS) && p->n[i].start < (unsigned)((step + 1) * MM_TPS)) {
            if (len) *len = p->n[i].len;
            return i;
        }
    return -1;
}

static int step_covered(MPAT *p, int ch, int step)
{
    int i;
    long t = (long)step * MM_TPS;
    for (i = 0; i < p->nn; i++)
        if (p->n[i].ch == ch && (long)p->n[i].start < t && (long)p->n[i].start + p->n[i].len > t) return 1;
    return 0;
}

static void pat_paint(WINDOW *w, MM *m)
{
    MSONG *s = m->s;
    MPAT *p = curpat(m);
    RECT v;
    int vis, rows, i, k, x, y, col, ci, playstep = -1;
    char b[8];
    view_rect(w, &v);
    vis = (v.r - PS_HW) / PS_SW;
    rows = (v.b - v.t - PS_RH - 24) / PS_ROW;
    if (mp.playing && mp.mode == 0) playstep = (int)((mp.tick > 0 ? mp.tick - 1 : 0) / MM_TPS);
    else if (mp.playing && mp.mode == 1) playstep = -2;
    g_fill(0, v.t, v.r, v.b - v.t, C_GRAY);
    g_fill(0, v.t, PS_HW, PS_RH, SYSC(SC_BTNFACE));
    sprintf(b, "%d", mp.pat + 1);
    g_text(4, v.t + 2, p->name, FNT_SANS, SYSC(SC_BTNTEXT));
    for (k = 0; k < vis && m->ps_hoff + k < p->len; k++) {
        int st = m->ps_hoff + k;
        x = PS_HW + k * PS_SW;
        g_fill(x, v.t, PS_SW, PS_RH, st == playstep ? C_RED : C_SILVER);
        if (st % 4 == 0) {
            sprintf(b, "%d", st / 4 + 1);
            g_text(x + 2, v.t + 2, b, FNT_SANS, st % (s->bpb * 4) == 0 ? C_BLACK : C_GRAY);
        }
    }
    for (i = 0; i < rows && m->ps_top + i < s->nch; i++) {
        ci = m->ps_top + i;
        y = v.t + PS_RH + i * PS_ROW;
        g_fill(4, y + 5, 10, 10, s->ch[ci].mute ? C_GREEN : s->ch[ci].solo ? C_YELLOW : C_LIME);
        g_rect(4, y + 5, 10, 10, C_BLACK);
        if (ci == m->cur_ch) g_fill(18, y + 1, PS_HW - 22, PS_ROW - 2, SYSC(SC_HIGHLIGHT));
        else g_button(18, y + 1, PS_HW - 22, PS_ROW - 2, 0);
        g_rect(18, y + 1, PS_HW - 22, PS_ROW - 2, C_BLACK);
        g_fill(20, y + 4, 4, PS_ROW - 8, chcol[ci % 8]);
        g_text(28, y + 3, s->ch[ci].name, FNT_SANS, ci == m->cur_ch ? SYSC(SC_HIGHLIGHTTEXT) : SYSC(SC_BTNTEXT));
        for (k = 0; k < vis && m->ps_hoff + k < p->len; k++) {
            int st = m->ps_hoff + k, ln;
            x = PS_HW + k * PS_SW;
            col = ((st / 4) % 2) ? C_SILVER : C_WHITE;
            if (step_on(p, ci, st, &ln) >= 0) col = chcol[ci % 8];
            else if (step_covered(p, ci, st)) col = (chcol[ci % 8] == C_YELLOW) ? C_OLIVE : (chcol[ci % 8] & 7) ? (chcol[ci % 8] & 7) : C_GRAY;
            g_fill(x + 1, y + 2, PS_SW - 2, PS_ROW - 4, col);
            g_rect(x + 1, y + 2, PS_SW - 2, PS_ROW - 4, st == playstep ? C_WHITE : C_BLACK);
            (void)ln;
        }
    }
    y = v.t + PS_RH + (rows < s->nch - m->ps_top ? rows : s->nch - m->ps_top) * PS_ROW + 2;
    if (y + 20 <= v.b && s->nch < MM_CH) {
        g_button(18, y, PS_HW - 22, 18, 0);
        g_rect(18, y, PS_HW - 22, 18, C_BLACK);
        g_textc(18, y + 1, PS_HW - 22, "+ Add Channel", FNT_SANS, SYSC(SC_BTNTEXT));
    }
}

static int pat_hit(WINDOW *w, MM *m, int x, int y, int *ci, int *step)
{
    RECT v;
    int rows, row;
    view_rect(w, &v);
    rows = (v.b - v.t - PS_RH - 24) / PS_ROW;
    if (y < v.t + PS_RH) return 0;
    row = (y - v.t - PS_RH) / PS_ROW;
    if (row >= rows) return -1;
    *ci = m->ps_top + row;
    if (*ci >= m->s->nch) return *ci == m->s->nch ? 4 : 0;
    if (x < 16) return 1;
    if (x < PS_HW - 4) return 2;
    if (x < PS_HW) return 0;
    *step = m->ps_hoff + (x - PS_HW) / PS_SW;
    if (*step >= curpat(m)->len || x >= v.r) return 0;
    return 3;
}

static MENUITEM m_ctx[] = {
    {"Channel &Settings...", CM_CSET, 0, NULL}, {"&Piano Roll", CM_VPIANO, 0, NULL}, {"&Clear Notes", CM_CLEARCH, 0, NULL},
    {"-", 0, 0, NULL}, {"Move &Up", CM_CUP, 0, NULL}, {"Move Do&wn", CM_CDOWN, 0, NULL}, {"&Delete Channel", CM_CDEL, 0, NULL},
    {NULL, 0, 0, NULL}
};

static void pat_mouse(WINDOW *w, MM *m, int msg, int x, int y)
{
    MSONG *s = m->s;
    MPAT *p = curpat(m);
    int ci = 0, step = 0, h, i;
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
        h = pat_hit(w, m, x, y, &ci, &step);
        if (h == 4) { wm_send(w, WM_COMMAND, CM_CADD, 0); return; }
        if (h == 1) {
            if (kb_shift & KS_SHIFT) s->ch[ci].solo ^= 1; else s->ch[ci].mute ^= 1;
            s->dirty = 1;
            wm_invalidate(w);
            return;
        }
        if (h == 2) {
            m->cur_ch = ci;
            wm_invalidate(w);
            if (msg == WM_LBUTTONDBLCLK) wm_send(w, WM_COMMAND, CM_CSET, 0);
            else mm_preview(s, ci, s->ch[ci].key, 100, 300);
            return;
        }
        if (h == 3) {
            m->cur_ch = ci;
            undo_save(m);
            i = step_on(p, ci, step, NULL);
            if (i >= 0) { mm_delnote(p, i); m->dval = 0; }
            else {
                mm_addnote(p, ci, step * MM_TPS, MM_TPS, s->ch[ci].key, m->lastvel);
                mm_preview(s, ci, s->ch[ci].key, m->lastvel, 200);
                m->dval = 1;
            }
            m->drag = D_PAINT;
            m->dtrk = ci;
            s->dirty = 1;
            wm_invalidate(w);
        }
        return;
    }
    if (msg == WM_RBUTTONDOWN) {
        h = pat_hit(w, m, x, y, &ci, &step);
        if (h == 2 || h == 1) {
            RECT cl;
            int cmd;
            m->cur_ch = ci;
            wm_invalidate(w);
            wm_client(w, &cl);
            cmd = menu_popup(w, m_ctx, cl.l + x, cl.t + y);
            if (cmd) wm_send(w, WM_COMMAND, cmd, 0);
            return;
        }
        if (h == 3) {
            undo_save(m);
            while ((i = step_on(p, ci, step, NULL)) >= 0) mm_delnote(p, i);
            m->drag = D_ERASE;
            m->dtrk = ci;
            wm_invalidate(w);
        }
        return;
    }
    if (msg == WM_MOUSEMOVE && (m->drag == D_PAINT || m->drag == D_ERASE)) {
        h = pat_hit(w, m, x, y, &ci, &step);
        if (h != 3 || ci != m->dtrk) return;
        i = step_on(p, ci, step, NULL);
        if (m->drag == D_ERASE || !m->dval) { if (i >= 0) { mm_delnote(p, i); wm_invalidate(w); } }
        else if (i < 0) {
            mm_addnote(p, ci, step * MM_TPS, MM_TPS, s->ch[ci].key, m->lastvel);
            mm_preview(s, ci, s->ch[ci].key, m->lastvel, 150);
            wm_invalidate(w);
        }
        s->dirty = 1;
    }
}

/* ------------------------------------------------------------ piano roll */
static int is_black(int k) { int n = k % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

static void pr_geom(WINDOW *w, MM *m, RECT *grid, RECT *vel, int *vis)
{
    RECT v;
    view_rect(w, &v);
    r_set(grid, PR_KW, v.t + PR_RH, v.r - PR_KW, v.b - v.t - PR_RH - PR_VH);
    r_set(vel, PR_KW, v.b - PR_VH + 2, v.r - PR_KW, PR_VH - 2);
    *vis = grid->b - grid->t;
    *vis = *vis / PR_KH;
    (void)m;
}

static int tick_x(MM *m, long t) { return PR_KW + (int)((t - (long)m->pr_hoff * MM_TPS) * m->zoom); }

static void piano_paint(WINDOW *w, MM *m)
{
    MSONG *s = m->s;
    MPAT *p = curpat(m);
    RECT g, vr, v;
    int vis, r, key, y, x, i, endx, pps = m->zoom * MM_TPS, tpb = mm_tpbar(s), st;
    char b[8];
    GSTATE gs;
    view_rect(w, &v);
    pr_geom(w, m, &g, &vr, &vis);
    g_fill(0, v.t, PR_KW, PR_RH, SYSC(SC_BTNFACE));
    g_fill(1, v.t + 3, 4, 10, chcol[m->cur_ch % 8]);
    {
        GSTATE g3;
        g_save(&g3);
        g_cliprel(0, v.t, PR_KW, PR_RH);
        g_text(7, v.t + 1, s->ch[m->cur_ch].name, FNT_SANS, SYSC(SC_BTNTEXT));
        g_restore(&g3);
    }
    g_fill(PR_KW, v.t, v.r - PR_KW, PR_RH, C_SILVER);
    for (st = m->pr_hoff; ; st++) {
        x = PR_KW + (st - m->pr_hoff) * pps;
        if (x >= v.r || st > p->len) break;
        if (st % 4 == 0) {
            g_vline(x, v.t + (st * MM_TPS % tpb == 0 ? 2 : 10), PR_RH - (st * MM_TPS % tpb == 0 ? 2 : 10), C_BLACK);
            if (st * MM_TPS % tpb == 0) { sprintf(b, "%d", st * MM_TPS / tpb + 1); g_text(x + 2, v.t + 1, b, FNT_SANS, C_BLACK); }
        }
    }
    g_hline(0, v.t + PR_RH - 1, v.r, C_BLACK);
    endx = tick_x(m, (long)p->len * MM_TPS);
    for (r = 0; r <= vis; r++) {
        key = m->pr_top - r;
        if (key < 0) break;
        y = g.t + r * PR_KH;
        if (y >= g.b) break;
        if (!g_visible(0, y, v.r, PR_KH)) continue;
        if (is_black(key)) {
            g_fill(0, y, PR_KW, PR_KH, C_WHITE);
            g_fill(0, y, PR_KW * 3 / 5, PR_KH, C_BLACK);
            g_fill(PR_KW, y, g.r - PR_KW, PR_KH, C_SILVER);
        } else {
            g_fill(0, y, PR_KW, PR_KH, C_WHITE);
            g_fill(PR_KW, y, g.r - PR_KW, PR_KH, C_WHITE);
        }
        if (key % 12 == 0) {
            g_hline(0, y + PR_KH - 1, PR_KW, C_GRAY);
            g_hline(PR_KW, y + PR_KH - 1, g.r - PR_KW, C_GRAY);
            key_name(key, b);
            g_text(PR_KW * 3 / 5 - 1, y - 3, b, FNT_SMALL, C_BLACK);
        } else if (key % 12 == 5) g_hline(0, y + PR_KH - 1, PR_KW, C_SILVER);
        if (key == m->prevkey) g_fill(PR_KW - 6, y + 1, 5, PR_KH - 2, C_BLUE);
    }
    g_vline(PR_KW - 1, g.t, g.b - g.t, C_BLACK);
    g_save(&gs);
    g_cliprel(PR_KW, g.t, g.r - PR_KW, g.b - g.t);
    for (st = m->pr_hoff; ; st++) {
        x = PR_KW + (st - m->pr_hoff) * pps;
        if (x >= g.r || st > p->len) break;
        g_vline(x, g.t, g.b - g.t, st * MM_TPS % tpb == 0 ? C_BLACK : st % 4 == 0 ? C_GRAY : C_SILVER);
    }
    if (endx < g.r) g_dither(endx + 1, g.t, g.r - endx - 1, g.b - g.t, C_GRAY, C_SILVER);
    for (i = 0; i < p->nn; i++) {
        MNOTE far *n = &p->n[i];
        int xx, ww, yy, own = (n->ch == m->cur_ch);
        if (!own && !m->ghost) continue;
        yy = g.t + (m->pr_top - n->key) * PR_KH;
        if (yy < g.t - PR_KH || yy >= g.b) continue;
        xx = tick_x(m, n->start);
        ww = n->len * m->zoom;
        if (xx >= g.r || xx + ww < PR_KW) continue;
        if (!own) { g_rect(xx, yy, ww, PR_KH, C_GRAY); continue; }
    }
    for (i = 0; i < p->nn; i++) {
        MNOTE far *n = &p->n[i];
        int xx, ww, yy, c;
        if (n->ch != m->cur_ch) continue;
        yy = g.t + (m->pr_top - n->key) * PR_KH;
        if (yy < g.t - PR_KH || yy >= g.b) continue;
        xx = tick_x(m, n->start);
        ww = n->len * m->zoom;
        if (xx >= g.r || xx + ww < PR_KW) continue;
        c = chcol[m->cur_ch % 8];
        g_fill(xx, yy, ww, PR_KH, n->sel ? C_WHITE : c);
        g_rect(xx, yy, ww, PR_KH, C_BLACK);
        if (n->sel) g_fill(xx + 2, yy + 2, ww - 4 > 0 ? ww - 4 : 1, PR_KH - 4, c);
        if (ww > 6) g_vline(xx + ww - 3, yy + 2, PR_KH - 4, C_BLACK);
    }
    if (mp.playing) {
        long pt = mp.mode == 0 ? mp.tick : -1;
        if (pt >= 0) { x = tick_x(m, pt); if (x >= PR_KW && x < g.r) g_vline(x, g.t, g.b - g.t, C_RED); }
    }
    g_restore(&gs);
    g_fill(0, vr.t - 2, v.r, 2, C_BLACK);
    g_fill(0, vr.t, PR_KW, vr.b - vr.t, SYSC(SC_BTNFACE));
    g_text(3, vr.t + 2, "Velocity", FNT_SANS, SYSC(SC_BTNTEXT));
    g_fill(PR_KW, vr.t, vr.r - PR_KW, vr.b - vr.t, C_BLACK);
    g_save(&gs);
    g_cliprel(PR_KW, vr.t, vr.r - PR_KW, vr.b - vr.t);
    for (i = 0; i < p->nn; i++) {
        MNOTE far *n = &p->n[i];
        int h;
        if (n->ch != m->cur_ch) continue;
        x = tick_x(m, n->start);
        if (x >= vr.r || x < PR_KW - 4) continue;
        h = (int)((long)n->vel * (vr.b - vr.t - 4) / 127);
        g_fill(x, vr.b - 2 - h, 3, h, chcol[m->cur_ch % 8]);
        g_fill(x - 1, vr.b - 2 - h, 5, 2, C_WHITE);
    }
    g_restore(&gs);
}

static int pr_note_at(MM *m, RECT *g, int x, int y, int *edge)
{
    MPAT *p = curpat(m);
    int i, key = m->pr_top - (y - g->t) / PR_KH;
    for (i = p->nn - 1; i >= 0; i--) {
        MNOTE far *n = &p->n[i];
        int xx, ww;
        if (n->ch != m->cur_ch || n->key != key) continue;
        xx = tick_x(m, n->start);
        ww = n->len * m->zoom;
        if (x >= xx && x < xx + ww) { *edge = (x >= xx + ww - 4 && ww > 6); return i; }
    }
    return -1;
}

static void clear_sel(MPAT *p) { int i; for (i = 0; i < p->nn; i++) p->n[i].sel = 0; }

static long x_tick(MM *m, int x) { long t = (long)(x - PR_KW) / m->zoom + (long)m->pr_hoff * MM_TPS; return t < 0 ? 0 : t; }

static void piano_mouse(WINDOW *w, MM *m, int msg, int x, int y)
{
    MSONG *s = m->s;
    MPAT *p = curpat(m);
    RECT g, vr, v;
    int vis, i, edge, key;
    long t, pl = patticks(m);
    view_rect(w, &v);
    pr_geom(w, m, &g, &vr, &vis);
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
        if (y >= v.t && y < g.t && x >= PR_KW) {
            if (!mp.playing) { mp.mode = 0; }
            return;
        }
        if (x < PR_KW && y >= g.t && y < g.b) {
            key = m->pr_top - (y - g.t) / PR_KH;
            if (key >= 0 && key < 128) { mm_preview(s, m->cur_ch, key, 100, 0); m->dkey = key; m->drag = D_KEYB; }
            return;
        }
        if (y >= vr.t && y < vr.b && x >= PR_KW) {
            undo_save(m);
            m->drag = D_VEL;
            piano_mouse(w, m, WM_MOUSEMOVE, x, y);
            return;
        }
        if (!r_in(&g, x, y)) return;
        i = pr_note_at(m, &g, x, y, &edge);
        undo_save(m);
        if (i >= 0 && msg == WM_LBUTTONDBLCLK) {
            mm_delnote(p, i);
            wm_invalidate(w);
            return;
        }
        if (!(kb_shift & KS_SHIFT)) clear_sel(p);
        if (i >= 0) {
            p->n[i].sel = 1;
            m->dn = i;
            m->drag = edge ? D_NOTESIZE : D_NOTEMOVE;
            m->dgrab = (int)(x_tick(m, x) - p->n[i].start);
            m->lastlen = p->n[i].len;
            m->lastvel = p->n[i].vel;
            m->dkey = p->n[i].key;
            mm_preview(s, m->cur_ch, p->n[i].key, p->n[i].vel, 0);
        } else {
            key = m->pr_top - (y - g.t) / PR_KH;
            t = x_tick(m, x) / m->snap * m->snap;
            if (t >= pl || key < 0 || key > 127) return;
            if (t + m->lastlen > pl) m->lastlen = (int)(pl - t);
            i = mm_addnote(p, m->cur_ch, (int)t, m->lastlen, key, m->lastvel);
            if (i < 0) { msgbox(w, "This pattern is full.", "Music Maker", MB_OK | MB_ICONEXCLAM); return; }
            p->n[i].sel = 1;
            m->dn = i;
            m->drag = D_NOTEMOVE;
            m->dgrab = 0;
            m->dkey = key;
            mm_preview(s, m->cur_ch, key, m->lastvel, 0);
        }
        m->prevkey = m->dkey;
        s->dirty = 1;
        wm_invalidate(w);
        return;
    }
    if (msg == WM_RBUTTONDOWN || (msg == WM_MOUSEMOVE && m->drag == D_ERASE)) {
        if (msg == WM_RBUTTONDOWN) { undo_save(m); m->drag = D_ERASE; }
        if (r_in(&g, x, y) && (i = pr_note_at(m, &g, x, y, &edge)) >= 0) {
            mm_delnote(p, i);
            s->dirty = 1;
            wm_invalidate(w);
        }
        return;
    }
    if (msg != WM_MOUSEMOVE) return;
    if (m->drag == D_KEYB) {
        if (x < PR_KW && y >= g.t && y < g.b) {
            key = m->pr_top - (y - g.t) / PR_KH;
            if (key != m->dkey && key >= 0 && key < 128) { mm_preview_off(s); mm_preview(s, m->cur_ch, key, 100, 0); m->dkey = key; }
        }
        return;
    }
    if (m->drag == D_VEL) {
        int v2 = (int)((long)(vr.b - 2 - y) * 127 / (vr.b - vr.t - 4));
        if (v2 < 1) v2 = 1;
        if (v2 > 127) v2 = 127;
        for (i = 0; i < p->nn; i++) {
            int xx;
            if (p->n[i].ch != m->cur_ch) continue;
            xx = tick_x(m, p->n[i].start);
            if (x >= xx - 3 && x <= xx + 5 && p->n[i].vel != v2) { p->n[i].vel = v2; m->lastvel = v2; s->dirty = 1; wm_invalrect(w, 0, vr.t, vr.r, vr.b - vr.t); }
        }
        return;
    }
    if ((m->drag == D_NOTEMOVE || m->drag == D_NOTESIZE) && m->dn >= 0 && m->dn < p->nn) {
        MNOTE far *n = &p->n[m->dn];
        t = x_tick(m, x);
        if (m->drag == D_NOTEMOVE) {
            long ns = (t - m->dgrab + m->snap / 2) / m->snap * m->snap;
            if (ns < 0) ns = 0;
            if (ns + n->len > pl) ns = pl - n->len;
            if (ns < 0) ns = 0;
            key = m->pr_top - (y - g.t) / PR_KH;
            if (y < g.t) key = m->pr_top;
            if (key < 0) key = 0;
            if (key > 127) key = 127;
            if (ns != (long)n->start || key != n->key) {
                n->start = (WORD)ns;
                if (key != n->key) {
                    n->key = key;
                    mm_preview_off(s);
                    mm_preview(s, m->cur_ch, key, n->vel, 0);
                    m->prevkey = key;
                }
                wm_invalidate(w);
            }
        } else {
            long nl = ((t - n->start) + m->snap / 2) / m->snap * m->snap;
            if (nl < m->snap) nl = m->snap;
            if (n->start + nl > pl) nl = pl - n->start;
            if (nl < 1) nl = 1;
            if (nl != (long)n->len) { n->len = (WORD)nl; m->lastlen = (int)nl; wm_invalidate(w); }
        }
    }
}

/* ------------------------------------------------------------ vocal recording */
static void vocal_finish(WINDOW *w, MM *m)
{
    MSONG *s = m->s;
    int ci;
    if (!m->vrec) return;
    m->vrec = 0;
    au_stop();
    mm_stop(s);
    mp.vocal = 0;
    ci = mm_addclip(s, m->vfile, m->vtrk, m->vbar);
    if (ci >= 0 && s->clip[ci].frames < 1000) { mm_delclip(s, ci); unlink(m->vfile); ci = -1; }
    if (ci >= 0) { m->sg_clip = ci; m->sg_sel = -1; }
    wm_invalidate(w);
}

typedef struct { MSONG *s; int trk, bar; } VDLG;

static long vdlg_proc(WINDOW *w, int msg, int a, long b)
{
    VDLG *v = (VDLG *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        int bar = atoi(ctl_gettext(w, 11));
        if (bar < 1 || bar > MM_BARS) { msgbox(w, "Please enter a bar number between 1 and 128.", "Record Vocal", MB_OK | MB_ICONEXCLAM); return 1; }
        v->trk = ctl_getvalue(w, 10);
        v->bar = bar - 1;
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void vocal_start(WINDOW *w, MM *m)
{
    MSONG *s = m->s;
    VDLG v;
    WINDOW *d;
    char b[16], dir[80], base[8];
    int i, k, r;
    if (m->vrec) { vocal_finish(w, m); return; }
    if (!au_detect()) { msgbox(w, "Vocal recording needs a Sound Blaster compatible sound card with a microphone.", "Record Vocal", MB_OK | MB_ICONEXCLAM); return; }
    if (s->nclip >= MM_CLIPS) { msgbox(w, "This song already has the maximum number of vocal clips (16).", "Record Vocal", MB_OK | MB_ICONEXCLAM); return; }
    v.s = s;
    v.trk = MM_TRK - 1;
    for (i = MM_TRK - 1; i >= 0; i--) {
        int used = 0;
        for (k = 0; k < s->nblk; k++) if (s->blk[k].trk == i) used = 1;
        if (!used) { v.trk = i; break; }
    }
    v.bar = (int)(m->songpos / mm_tpbar(s));
    d = dlg_create(w, "Record Vocal", 392, 150, vdlg_proc, &v);
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 12, 14, 90, 18, "&Track:", 0);
    ctl_add(d, CT_COMBO, 10, 96, 10, 130, 24, "", 0);
    for (i = 0; i < MM_TRK; i++) list_add(d, 10, s->trkname[i], NULL, i);
    ctl_setvalue(d, 10, v.trk);
    ctl_add(d, CT_LABEL, 0, 12, 46, 90, 18, "Start at &bar:", 0);
    sprintf(b, "%d", v.bar + 1);
    ctl_add(d, CT_EDIT, 11, 96, 42, 50, 24, b, 0);
    ctl_add(d, CT_LABEL, 0, 12, 78, 370, 64, "The song plays from this bar while you sing\ninto the microphone. Press SPACE or Stop\nto finish; the take becomes a clip on the track.", 0);
    ctl_add(d, CT_BUTTON, IDOK, 304, 10, 76, 26, "&Record", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 304, 42, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 11));
    if (dlg_run(d) != IDOK || !wm_isvalid(w)) return;
    if (s->path[0]) { str_ncpy(dir, s->path, 80); *(char *)path_file(dir) = 0; }
    else path_join(dir, g_home, "MUSIC\\");
    k = 0;
    if (s->path[0]) for (i = 0; path_file(s->path)[i] && path_file(s->path)[i] != '.' && k < 5; i++) base[k++] = path_file(s->path)[i];
    if (!k) { strcpy(base, "VOCAL"); k = 5; }
    base[k] = 0;
    for (i = 1; i < 100; i++) {
        FILE *t;
        sprintf(b, "%sV%02d.WAV", base, i);
        path_join(m->vfile, dir, b);
        t = fopen(m->vfile, "rb");
        if (!t) break;
        fclose(t);
    }
    str_upper(m->vfile);
    m->vtrk = v.trk;
    m->vbar = v.bar;
    mm_stop(s);
    if (!au_record_file(m->vfile, 11025u)) { msgbox(w, "Cannot start recording. The disk may be full.", "Record Vocal", MB_OK | MB_ICONEXCLAM); return; }
    mp.vocal = 1;
    m->vrec = 1;
    m->songpos = (long)v.bar * mm_tpbar(s);
    r = mm_songend(s) > 0;
    mm_play(s, r ? 1 : 0, r ? m->songpos : 0);
    if (m->view != V_SONG) set_view(w, m, V_SONG);
    wm_invalidate(w);
}

/* ------------------------------------------------------------ transport */static void do_play(WINDOW *w, MM *m)
{
    if (m->vrec) { vocal_finish(w, m); return; }
    if (mp.playing) mm_stop(m->s);
    else mm_play(m->s, mp.mode, mp.mode ? m->songpos : 0);
    wm_invalidate(w);
}

static void status_paint(WINDOW *w, MM *m)
{
    int y = wm_ch(w) - ST_H, cw = wm_cw(w);
    char b[120];
    MCHAN *c = &m->s->ch[m->cur_ch];
    const char *inst;
    g_fill(0, y, cw, ST_H, SYSC(SC_BTNFACE));
    g_hline(0, y, cw, SYSC(SC_WINDOWFRAME));
    if (c->type == MT_FM) inst = m->s->nsnd ? m->s->snd[c->snd < m->s->nsnd ? c->snd : 0].name : "FM";
    else if (c->type == MT_DRUM) inst = drum_names[c->key] ? drum_names[c->key] : "Drum Kit";
    else inst = gm_names[c->prog] ? gm_names[c->prog] : "";
    sprintf(b, "%s: %s  |  Pattern %d \"%s\"  |  Out: %s%s%s  |  Oct %d",
            c->name, inst, mp.pat + 1, curpat(m)->name,
            mm_device == 2 ? "PC Speaker" : (mpu_ok && mm_device == 0) ? "MIDI" : opl_ok ? "FM" : "PC Speaker",
            (mm_device == 0 && mpu_ok && opl_ok) ? "+FM" : "", mp.rec ? "  REC" : "", m->oct);
    if (m->vrec) {
        int lv = au_level(), mw = 120, lw = (int)((long)lv * mw / 128);
        sprintf(b, "Recording vocal on %s - sing now, press SPACE to stop", m->s->trkname[m->vtrk]);
        g_ellipse(4, y + 4, 10, 10, C_RED, 1);
        g_text(18, y + 2, b, FNT_SANS, C_MAROON);
        g_fill(cw - mw - 8, y + 4, mw, 10, C_BLACK);
        if (lw > 0) g_fill(cw - mw - 8, y + 4, lw, 10, lw > mw * 3 / 4 ? C_RED : lw > mw / 2 ? C_YELLOW : C_LIME);
        return;
    }
    {
        GSTATE gs;
        g_save(&gs);
        g_cliprel(0, y + 1, cw, ST_H - 1);
        g_text(4, y + 2, b, FNT_SANS, SYSC(SC_BTNTEXT));
        g_restore(&gs);
    }
}

static long mm_proc(WINDOW *w, int msg, int a, long b);

static int query_save(WINDOW *w, MM *m)
{
    char t[120];
    int r;
    if (!m->s->dirty) return 1;
    sprintf(t, "The song %s has changed.\n\nDo you want to save the changes?", m->s->path[0] ? path_file(m->s->path) : "(Untitled)");
    if (w->state == WST_MIN) wm_restore(w);
    r = msgbox(w, t, "Classic WRLD Music Maker", MB_YESNOCANCEL | MB_ICONEXCLAM);
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return mm_proc(w, WM_COMMAND, CM_SAVE, 0) == 1 && !m->s->dirty;
    return 1;
}

static void after_load(WINDOW *w, MM *m)
{
    mp.pat = 0;
    m->cur_ch = 0;
    m->sg_sel = -1;
    m->sg_clip = -1;
    m->songpos = 0;
    m->upat = -1;
    m->ps_top = m->ps_hoff = m->pr_hoff = m->sg_hoff = 0;
    m->pr_top = 84;
    mp.mode = m->s->nblk ? 1 : 0;
    update_title(w, m);
    set_scrollbars(w, m);
    wm_invalidate(w);
}

static int keymap(int k)
{
    static char lo[] = "zsxdcvgbhnjm,l.;/";
    static char hi[] = "q2w3er5t6y7ui9o0p";
    char *p;
    if (k >= 'A' && k <= 'Z') k += 32;
    if (k < 32 || k > 126) return -1;
    p = strchr(lo, k);
    if (p) return (int)(p - lo);
    p = strchr(hi, k);
    if (p) return 12 + (int)(p - hi);
    return -1;
}

static void live_note(WINDOW *w, MM *m, int semi)
{
    MSONG *s = m->s;
    int key = m->oct * 12 + 12 + semi;
    if (key < 0 || key > 127) return;
    if (s->ch[m->cur_ch].type == MT_DRUM && m->view == V_PAT) key = s->ch[m->cur_ch].key;
    mm_preview(s, m->cur_ch, key, m->lastvel, 300);
    m->prevkey = key;
    if (mp.rec && mp.playing && mp.mode == 0) {
        MPAT *p = curpat(m);
        long t = mp.tick > 0 ? mp.tick - 1 : 0, pl = patticks(m);
        t = (t + m->snap / 2) / m->snap * m->snap;
        if (t >= pl) t = 0;
        if (mm_addnote(p, m->cur_ch, (int)t, m->snap > MM_TPS ? m->snap : MM_TPS, key, m->lastvel) >= 0) s->dirty = 1;
        wm_invalidate(w);
    } else if (m->view == V_PIANO) wm_invalrect(w, 0, TB_H, PR_KW, wm_ch(w));
}

static void cmd_transpose(WINDOW *w, MM *m, int d)
{
    MPAT *p = curpat(m);
    int i, any = 0;
    undo_save(m);
    for (i = 0; i < p->nn; i++) if (p->n[i].ch == m->cur_ch && p->n[i].sel) any = 1;
    for (i = 0; i < p->nn; i++) {
        int k;
        if (p->n[i].ch != m->cur_ch || (any && !p->n[i].sel)) continue;
        k = p->n[i].key + d;
        if (k >= 0 && k < 128) p->n[i].key = k;
    }
    wm_invalidate(w);
}

/* ------------------------------------------------------------ window procedure */
static long mm_proc(WINDOW *w, int msg, int a, long b)
{
    MM *m = (MM *)w->data;
    MSONG *s;
    char path[96];
    int i, r;
    RECT v;
    if (!m) return wm_defproc(w, msg, a, b);
    s = m->s;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->bg = BG_NONE;
        w->icon = icon_get("MUSIC");
        return 0;
    case WM_PAINT:
        tb_paint(w, m);
        view_rect(w, &v);
        if (g_visible(v.l, v.t, v.r - v.l, v.b - v.t)) {
            GSTATE gs;
            g_save(&gs);
            g_cliprel(v.l, v.t, v.r - v.l, v.b - v.t);
            if (m->view == V_SONG) song_paint(w, m);
            else if (m->view == V_PAT) pat_paint(w, m);
            else piano_paint(w, m);
            g_restore(&gs);
        }
        g_fill(wm_cw(w) - SB_W, v.b, SB_W, SB_W, SYSC(SC_BTNFACE));
        status_paint(w, m);
        return 1;
    case WM_SIZE:
        if (a > 0) { set_scrollbars(w, m); wm_invalidate(w); }
        return 0;
    case WM_ACTIVATE:
        if (a && !m->vrec && !mp.clipon) {
            int c;
            for (c = 0; c < s->nclip; c++) mm_clip_refresh(s, c);
            wm_invalidate(w);
        }
        return 0;
    case WM_IDLE:
        if (m->vrec) {
            if (!mp.playing || au_state() != 2) vocal_finish(w, m);
            else if (tick_ms() - m->vlast > 150) { m->vlast = tick_ms(); wm_invalrect(w, 0, wm_ch(w) - ST_H, wm_cw(w), ST_H); }
        }
        if (mm_update(s)) {
            int tb_dirty = 1;
            view_rect(w, &v);
            wm_invalrect(w, 462, 4, 84, 22);
            if (!mp.playing) { wm_invalidate(w); return 1; }
            if (m->view == V_PAT && mp.mode == 0) wm_invalrect(w, PS_HW, v.t, v.r - PS_HW, v.b - v.t);
            else if (m->view == V_PIANO && mp.mode == 0) wm_invalrect(w, PR_KW, v.t, v.r - PR_KW, v.b - v.t - PR_VH);
            else if (m->view == V_SONG && mp.mode == 1) {
                int x = SG_HW + (int)((mp.tick * m->bw) / mm_tpbar(s)) - m->sg_hoff * m->bw;
                wm_invalrect(w, x - 12, v.t, 24, v.b - v.t);
                if (x >= v.r - 8 && m->sg_hoff < MM_BARS - 4) { m->sg_hoff += (v.r - SG_HW) / m->bw - 2; set_scrollbars(w, m); wm_invalidate(w); }
            }
            (void)tb_dirty;
        }
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN:
        if ((int)b < TB_H && msg != WM_RBUTTONDOWN) {
            int id = tb_hit(a, (int)b);
            if (!id) return 1;
            if (id == TB_TEMPO) {
                sprintf(path, "%d", s->tempo);
                if (inputbox(w, "Tempo", "&Beats per minute (30-300):", path, 4) == IDOK) {
                    i = atoi(path);
                    if (i >= 30 && i <= 300) { s->tempo = i; s->dirty = 1; mp.tick0 = mp.tick; mp.t0 = snd_ms(); }
                    wm_invalidate(w);
                }
                return 1;
            }
            if (id == TB_PAT) { mm_pattern_dlg(w, s, mp.pat); set_scrollbars(w, m); wm_invalidate(w); return 1; }
            if (id == TB_POS) return 1;
            m->drag = D_TB; m->tbp = id; m->tbin = 1;
            wm_invalrect(w, 0, 0, wm_cw(w), TB_H);
            return 1;
        }
        if (m->view == V_SONG) song_mouse(w, m, msg, a, (int)b);
        else if (m->view == V_PAT) pat_mouse(w, m, msg, a, (int)b);
        else piano_mouse(w, m, msg, a, (int)b);
        return 1;
    case WM_MOUSEMOVE:
        if (m->drag == D_TB) {
            int in = tb_hit(a, (int)b) == m->tbp;
            if (in != m->tbin) { m->tbin = in; wm_invalrect(w, 0, 0, wm_cw(w), TB_H); }
            return 1;
        }
        if (!(ms_b & 3)) { if (m->drag) { m->drag = D_NONE; mm_preview_off(s); } return 1; }
        if (m->view == V_SONG) song_mouse(w, m, msg, a, (int)b);
        else if (m->view == V_PAT) pat_mouse(w, m, msg, a, (int)b);
        else piano_mouse(w, m, msg, a, (int)b);
        return 1;
    case WM_LBUTTONUP: case WM_RBUTTONUP:
        if (m->drag == D_TB) {
            int id = m->tbp, in = m->tbin;
            m->drag = D_NONE;
            wm_invalrect(w, 0, 0, wm_cw(w), TB_H);
            if (!in) return 1;
            switch (id) {
            case TB_PLAY: do_play(w, m); break;
            case TB_STOP: if (m->vrec) vocal_finish(w, m); else mm_stop(s); wm_invalidate(w); break;
            case TB_REC: mp.rec = !mp.rec; wm_invalidate(w); break;
            case TB_MODE: mm_stop(s); mp.mode = !mp.mode; wm_invalidate(w); break;
            case TB_TMINUS: case TB_TPLUS:
                i = (kb_shift & KS_SHIFT) ? 10 : 1;
                s->tempo += id == TB_TPLUS ? i : -i;
                if (s->tempo < 30) s->tempo = 30;
                if (s->tempo > 300) s->tempo = 300;
                s->dirty = 1;
                mp.tick0 = mp.tick; mp.t0 = snd_ms();
                wm_invalrect(w, 0, 0, wm_cw(w), TB_H);
                break;
            case TB_PPREV: mm_proc(w, WM_COMMAND, CM_PPREV, 0); break;
            case TB_PNEXT: mm_proc(w, WM_COMMAND, CM_PNEXT, 0); break;
            case TB_VSONG: set_view(w, m, V_SONG); break;
            case TB_VPAT: set_view(w, m, V_PAT); break;
            case TB_VPIANO: set_view(w, m, V_PIANO); break;
            case TB_FM: mm_proc(w, WM_COMMAND, CM_SOUNDS, 0); break;
            }
            return 1;
        }
        if (m->drag == D_NOTEMOVE || m->drag == D_NOTESIZE || m->drag == D_KEYB) mm_preview_off(s);
        m->drag = D_NONE;
        return 1;
    case WM_COMMAND:
        if (m->vrec && a != CM_STOP && a != CM_VOCAL && a != CM_PLAY && a != ID_VS && a != ID_HS) vocal_finish(w, m);
        if (a == ID_VS || a == ID_HS) {
            CONTROL *c = ctl_find(w, a);
            if (!c) return 1;
            if (a == ID_HS) {
                if (m->view == V_SONG) m->sg_hoff = c->sb.pos;
                else if (m->view == V_PAT) m->ps_hoff = c->sb.pos;
                else m->pr_hoff = c->sb.pos;
            } else {
                if (m->view == V_PAT) m->ps_top = c->sb.pos;
                else if (m->view == V_PIANO) m->pr_top = 127 - c->sb.pos;
            }
            view_rect(w, &v);
            wm_invalrect(w, 0, v.t, v.r, v.b - v.t);
            return 1;
        }
        switch (a) {
        case CM_NEW:
            if (!query_save(w, m)) return 1;
            mm_stop(s);
            {
                MSONG *ns = mm_new();
                if (!ns) { msgbox(w, "Not enough memory.", "Music Maker", MB_OK | MB_ICONSTOP); return 1; }
                mm_free(s);
                m->s = ns;
            }
            after_load(w, m);
            return 1;
        case CM_OPEN:
            if (!query_save(w, m)) return 1;
            path_join(path, g_home, "MUSIC\\*.WMM");
            if (filedlg(w, "Open Song", path, "Music Maker Songs (*.WMM)|*.WMM|All Files (*.*)|*.*", 0) != IDOK) return 1;
            mm_stop(s);
            wm_busy(1);
            r = mm_load(s, path);
            wm_busy(0);
            if (r != 1) {
                msgbox(w, r == 0 ? "Cannot open the file." : "This is not a Music Maker song file.", "Music Maker", MB_OK | MB_ICONEXCLAM);
                if (r == -1) return 1;
            }
            after_load(w, m);
            return 1;
        case CM_SAVE:
            if (!s->path[0]) return mm_proc(w, WM_COMMAND, CM_SAVEAS, 0);
            wm_busy(1);
            r = mm_save(s, s->path);
            wm_busy(0);
            if (!r) { msgbox(w, "Cannot save the song. The disk may be full or write-protected.", "Music Maker", MB_OK | MB_ICONSTOP); return 2; }
            update_title(w, m);
            return 1;
        case CM_SAVEAS:
            if (s->path[0]) strcpy(path, s->path);
            else path_join(path, g_home, "MUSIC\\SONG.WMM");
            if (filedlg(w, "Save Song As", path, "Music Maker Songs (*.WMM)|*.WMM", 1) != IDOK) return 2;
            str_ncpy(s->path, path, 80);
            return mm_proc(w, WM_COMMAND, CM_SAVE, 0);
        case CM_IMPORT:
            if (!query_save(w, m)) return 1;
            path_join(path, g_home, "MUSIC\\*.MID");
            if (filedlg(w, "Import MIDI File", path, "MIDI Files (*.MID)|*.MID|All Files (*.*)|*.*", 0) != IDOK) return 1;
            mm_stop(s);
            wm_busy(1);
            r = mm_import_midi(s, path);
            wm_busy(0);
            if (r <= 0) { msgbox(w, "This is not a valid MIDI file.", "Music Maker", MB_OK | MB_ICONEXCLAM); if (r < 0) { MSONG *ns = mm_new(); if (ns) { mm_free(s); m->s = ns; } } }
            else if (r == 2) msgbox(w, "The MIDI file contains no notes.", "Music Maker", MB_OK | MB_ICONINFO);
            after_load(w, m);
            m->s->dirty = 1;
            return 1;
        case CM_EXPORT:
            if (s->path[0]) { strcpy(path, s->path); { char *d = strrchr(path, '.'); if (d) strcpy(d, ".MID"); } }
            else path_join(path, g_home, "MUSIC\\SONG.MID");
            if (filedlg(w, "Export MIDI File", path, "MIDI Files (*.MID)|*.MID", 1) != IDOK) return 1;
            wm_busy(1);
            r = mm_export_midi(s, path);
            wm_busy(0);
            msgbox(w, r ? "The song was exported as a Standard MIDI File." : "Cannot write the MIDI file.", "Export MIDI", MB_OK | (r ? MB_ICONINFO : MB_ICONSTOP));
            return 1;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case CM_UNDO: undo_do(w, m); return 1;
        case CM_SELALL: {
            MPAT *p = curpat(m);
            for (i = 0; i < p->nn; i++) p->n[i].sel = (p->n[i].ch == m->cur_ch);
            wm_invalidate(w);
            return 1;
        }
        case CM_CLEARCH: {
            MPAT *p = curpat(m);
            undo_save(m);
            for (i = 0; i < p->nn; ) { if (p->n[i].ch == m->cur_ch) mm_delnote(p, i); else i++; }
            wm_invalidate(w);
            return 1;
        }
        case CM_TRUP: cmd_transpose(w, m, 1); return 1;
        case CM_TRDN: cmd_transpose(w, m, -1); return 1;
        case CM_OCTUP: cmd_transpose(w, m, 12); return 1;
        case CM_OCTDN: cmd_transpose(w, m, -12); return 1;
        case CM_QUANT: {
            MPAT *p = curpat(m);
            long pl = patticks(m);
            undo_save(m);
            for (i = 0; i < p->nn; i++) {
                long st;
                if (p->n[i].ch != m->cur_ch) continue;
                st = ((long)p->n[i].start + m->snap / 2) / m->snap * m->snap;
                if (st >= pl) st -= m->snap;
                if (st < 0) st = 0;
                p->n[i].start = (WORD)st;
                if (p->n[i].len > m->snap) p->n[i].len = (p->n[i].len + m->snap / 2) / m->snap * m->snap;
            }
            wm_invalidate(w);
            return 1;
        }
        case CM_PNEW:
            i = mm_newpattern(s, NULL, s->bpb * 4);
            if (i < 0) { msgbox(w, "No more patterns can be created.", "Music Maker", MB_OK | MB_ICONEXCLAM); return 1; }
            mp.pat = i;
            if (m->view == V_SONG) set_view(w, m, V_PAT);
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_PCLONE:
            i = mm_clonepattern(s, mp.pat);
            if (i < 0) { msgbox(w, "No more patterns can be created.", "Music Maker", MB_OK | MB_ICONEXCLAM); return 1; }
            mp.pat = i;
            wm_invalidate(w);
            return 1;
        case CM_PDEL:
            if (s->npat <= 1) { msgbox(w, "A song needs at least one pattern.", "Music Maker", MB_OK | MB_ICONINFO); return 1; }
            sprintf(path, "Delete pattern %d \"%s\" and remove it from the song?", mp.pat + 1, curpat(m)->name);
            if (msgbox(w, path, "Delete Pattern", MB_YESNO | MB_ICONQUESTION) != IDYES) return 1;
            mm_stop(s);
            mm_delpattern(s, mp.pat);
            if (mp.pat >= s->npat) mp.pat = s->npat - 1;
            m->upat = -1;
            m->sg_sel = -1;
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_PPROP: mm_pattern_dlg(w, s, mp.pat); set_scrollbars(w, m); wm_invalidate(w); return 1;
        case CM_PPREV: case CM_PNEXT:
            i = mp.pat + (a == CM_PNEXT ? 1 : -1);
            if (i < 0 || i >= s->npat) return 1;
            if (mp.playing && mp.mode == 0) mm_stop(s);
            mp.pat = i;
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_CADD:
            i = mm_addchannel(s, "New Channel", MT_GM, 0, 60);
            if (i < 0) { msgbox(w, "The maximum number of channels has been reached.", "Music Maker", MB_OK | MB_ICONEXCLAM); return 1; }
            m->cur_ch = i;
            if (!mm_channel_dlg(w, s, i)) mm_delchannel(s, i);
            if (m->cur_ch >= s->nch) m->cur_ch = s->nch - 1;
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_CSET: mm_channel_dlg(w, s, m->cur_ch); wm_invalidate(w); return 1;
        case CM_CDEL:
            if (s->nch <= 1) return 1;
            sprintf(path, "Delete channel \"%s\" and all of its notes?", s->ch[m->cur_ch].name);
            if (msgbox(w, path, "Delete Channel", MB_YESNO | MB_ICONQUESTION) != IDYES) return 1;
            mm_stop(s);
            mm_delchannel(s, m->cur_ch);
            if (m->cur_ch >= s->nch) m->cur_ch = s->nch - 1;
            m->upat = -1;
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_CUP: case CM_CDOWN:
            i = m->cur_ch + (a == CM_CDOWN ? 1 : -1);
            if (i < 0 || i >= s->nch) return 1;
            mm_stop(s);
            mm_swapchannels(s, m->cur_ch, i);
            m->cur_ch = i;
            m->upat = -1;
            wm_invalidate(w);
            return 1;
        case CM_SOUNDS:
            mm_sound_editor(w, s, s->ch[m->cur_ch].type == MT_FM ? s->ch[m->cur_ch].snd : 0);
            wm_invalidate(w);
            return 1;
        case CM_VSONG: set_view(w, m, V_SONG); return 1;
        case CM_VPAT: set_view(w, m, V_PAT); return 1;
        case CM_VPIANO:
            set_view(w, m, V_PIANO);
            return 1;
        case CM_ZIN: case CM_ZOUT:
            if (m->view == V_SONG) {
                m->bw = a == CM_ZIN ? (m->bw < 48 ? m->bw * 2 : 48) : (m->bw > 12 ? m->bw / 2 : 12);
            } else {
                m->zoom = a == CM_ZIN ? (m->zoom < 8 ? m->zoom * 2 : 8) : (m->zoom > 1 ? m->zoom / 2 : 1);
            }
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_GHOST: m->ghost = !m->ghost; wm_invalidate(w); return 1;
        case CM_SNAP1: m->snap = 1; return 1;
        case CM_SNAP2: m->snap = 2; return 1;
        case CM_SNAP4: m->snap = 4; return 1;
        case CM_SNAP8: m->snap = 8; return 1;
        case CM_SNAP16: m->snap = 16; return 1;
        case CM_PLAY: do_play(w, m); return 1;
        case CM_STOP: if (m->vrec) vocal_finish(w, m); else mm_stop(s); wm_invalidate(w); return 1;
        case CM_VOCAL: vocal_start(w, m); return 1;
        case CM_REC: mp.rec = !mp.rec; wm_invalidate(w); return 1;
        case CM_MPAT: case CM_MSONG: mm_stop(s); mp.mode = (a == CM_MSONG); wm_invalidate(w); return 1;
        case CM_LOOP: mp.loop = !mp.loop; return 1;
        case CM_METRO: mp.metro = !mp.metro; return 1;
        case CM_HOME:
            m->songpos = 0;
            if (mp.playing) mm_play(s, mp.mode, 0);
            m->sg_hoff = 0; m->ps_hoff = 0; m->pr_hoff = 0;
            set_scrollbars(w, m);
            wm_invalidate(w);
            return 1;
        case CM_DAUTO: case CM_DFM: case CM_DSPK:
            mm_stop(s);
            mm_preview_off(s);
            midi_alloff(); fm_alloff();
            mm_device = a - CM_DAUTO;
            ini_setint(cfg, "MusicMaker", "Device", mm_device);
            wm_invalidate(w);
            return 1;
        case CM_PROJ: mm_project_dlg(w, s); set_scrollbars(w, m); wm_invalidate(w); return 1;
        case CM_HELP: app_run("NOTEPAD C:\\WRLD\\MUSIC\\MUSIC.TXT", NULL); return 1;
        case CM_ABOUT:
            aboutbox(w, "Classic WRLD Music Maker",
                     "Make songs with the pattern sequencer, the piano roll MIDI editor and the song editor. Plays General MIDI through an MPU-401 and custom FM sounds on an AdLib / Sound Blaster.",
                     w->icon);
            return 1;
        }
        return 0;
    case WM_INITMENU:
        menu_check(m_bar, CM_VSONG, m->view == V_SONG);
        menu_check(m_bar, CM_VPAT, m->view == V_PAT);
        menu_check(m_bar, CM_VPIANO, m->view == V_PIANO);
        menu_check(m_bar, CM_GHOST, m->ghost);
        menu_check(m_bar, CM_SNAP1, m->snap == 1);
        menu_check(m_bar, CM_SNAP2, m->snap == 2);
        menu_check(m_bar, CM_SNAP4, m->snap == 4);
        menu_check(m_bar, CM_SNAP8, m->snap == 8);
        menu_check(m_bar, CM_SNAP16, m->snap == 16);
        menu_check(m_bar, CM_MPAT, mp.mode == 0);
        menu_check(m_bar, CM_MSONG, mp.mode == 1);
        menu_check(m_bar, CM_LOOP, mp.loop);
        menu_check(m_bar, CM_METRO, mp.metro);
        menu_check(m_bar, CM_REC, mp.rec);
        menu_check(m_bar, CM_DAUTO, mm_device == 0);
        menu_check(m_bar, CM_DFM, mm_device == 1);
        menu_check(m_bar, CM_DSPK, mm_device == 2);
        menu_gray(m_bar, CM_UNDO, m->upat < 0);
        menu_gray(m_bar, CM_PDEL, s->npat <= 1);
        menu_gray(m_bar, CM_CDEL, s->nch <= 1);
        menu_gray(m_bar, CM_CADD, s->nch >= MM_CH);
        menu_gray(m_bar, CM_PPREV, mp.pat <= 0);
        menu_gray(m_bar, CM_PNEXT, mp.pat >= s->npat - 1);
        return 0;
    case WM_KEY:
        if (a == ' ') { do_play(w, m); return 1; }
        if (a == K_F5) { set_view(w, m, V_SONG); return 1; }
        if (a == K_F6) { set_view(w, m, V_PAT); return 1; }
        if (a == K_F7) { set_view(w, m, V_PIANO); return 1; }
        if (a == K_F8) { mm_proc(w, WM_COMMAND, CM_SOUNDS, 0); return 1; }
        if (a == K_F9) { vocal_start(w, m); return 1; }
        if (a == K_PGUP) { mm_proc(w, WM_COMMAND, CM_PPREV, 0); return 1; }
        if (a == K_PGDN) { mm_proc(w, WM_COMMAND, CM_PNEXT, 0); return 1; }
        if (a == K_HOME) { mm_proc(w, WM_COMMAND, CM_HOME, 0); return 1; }
        if (a == 26) { undo_do(w, m); return 1; }
        if (a == 19) { mm_proc(w, WM_COMMAND, CM_SAVE, 0); return 1; }
        if (a == 15) { mm_proc(w, WM_COMMAND, CM_OPEN, 0); return 1; }
        if (a == 14) { mm_proc(w, WM_COMMAND, CM_NEW, 0); return 1; }
        if (a == 18) { mp.rec = !mp.rec; wm_invalidate(w); return 1; }
        if (a == 1) { mm_proc(w, WM_COMMAND, CM_SELALL, 0); return 1; }
        if (a == K_EXT + 0x8D) { cmd_transpose(w, m, 1); return 1; }
        if (a == K_EXT + 0x91) { cmd_transpose(w, m, -1); return 1; }
        if (a == '+' || a == '=') { mm_proc(w, WM_COMMAND, CM_ZIN, 0); return 1; }
        if (a == '-') { mm_proc(w, WM_COMMAND, CM_ZOUT, 0); return 1; }
        if (a == '[') { if (m->oct > 0) m->oct--; wm_invalidate(w); return 1; }
        if (a == ']') { if (m->oct < 8) m->oct++; wm_invalidate(w); return 1; }
        if (a == K_DEL && m->view == V_PIANO) {
            MPAT *p = curpat(m);
            undo_save(m);
            for (i = 0; i < p->nn; ) { if (p->n[i].ch == m->cur_ch && p->n[i].sel) mm_delnote(p, i); else i++; }
            wm_invalidate(w);
            return 1;
        }
        if (a == K_DEL && m->view == V_SONG && m->sg_clip >= 0 && m->sg_clip < s->nclip) {
            if (mp.clipon) mm_stop(s);
            mm_delclip(s, m->sg_clip);
            m->sg_clip = -1;
            wm_invalidate(w);
            return 1;
        }
        if (a == K_DEL && m->view == V_SONG && m->sg_sel >= 0 && m->sg_sel < s->nblk) {
            s->blk[m->sg_sel] = s->blk[--s->nblk];
            m->sg_sel = -1;
            s->dirty = 1;
            wm_invalidate(w);
            return 1;
        }
        if ((a == K_UP || a == K_DOWN) && m->view != V_SONG) {
            i = m->cur_ch + (a == K_DOWN ? 1 : -1);
            if (i >= 0 && i < s->nch) { m->cur_ch = i; wm_invalidate(w); }
            return 1;
        }
        if (m->view != V_SONG && (i = keymap(a)) >= 0) { live_note(w, m, i); return 1; }
        return 0;
    case WM_CLOSE:
        if (!query_save(w, m)) return 1;
        if (wm_isvalid(w)) wm_destroy(w);
        return 1;
    case WM_QUERYEND:
        return query_save(w, m);
    case WM_SAVESTATE:
        if (b && s->path[0]) strcpy((char *)(void far *)b, s->path);
        return 1;
    case WM_DESTROY:
        if (m->vrec) { au_stop(); m->vrec = 0; mp.vocal = 0; }
        mm_stop(s);
        mm_preview_off(s);
        snd_done();
        ini_setint(cfg, "MusicMaker", "View", m->view);
        mm_free(s);
        if (m->un) farfree(m->un);
        free(m);
        w->data = NULL;
        mmw = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *music_main(const char *args)
{
    MM *m;
    WINDOW *w;
    char p[96];
    if (mmw) { wm_activate(mmw); return mmw; }
    m = (MM *)calloc(1, sizeof(MM));
    if (!m) { msgbox(active, "Not enough memory to start Music Maker.", "Music Maker", MB_OK | MB_ICONSTOP); return NULL; }
    m->s = mm_new();
    if (!m->s) { free(m); msgbox(active, "Not enough memory to start Music Maker.", "Music Maker", MB_OK | MB_ICONSTOP); return NULL; }
    mm_loadnames();
    mplayer_release();
    memset(&mp, 0, sizeof(mp));
    mp.loop = 1;
    m->snap = 4; m->zoom = 4; m->ghost = 1; m->oct = 4; m->bw = 24;
    m->lastlen = 4; m->lastvel = 100; m->pr_top = 84; m->sg_sel = -1; m->sg_clip = -1; m->upat = -1; m->prevkey = -1;
    m->view = ini_getint(cfg, "MusicMaker", "View", V_PAT);
    if (m->view < 0 || m->view > 2) m->view = V_PAT;
    mm_device = ini_getint(cfg, "MusicMaker", "Device", 0);
    if (mm_device < 0 || mm_device > 2) mm_device = 0;
    snd_init();
    w = wm_create("Classic WRLD Music Maker - (Untitled)", 0, 0, SCR_W, SCR_H, WS_OVERLAPPED | WS_IDLE | WS_BGIDLE, mm_proc, m, NULL);
    if (!w) { snd_done(); mm_free(m->s); free(m); return NULL; }
    mmw = w;
    w->minw = 480; w->minh = 300;
    ctl_add(w, CT_VSCROLL, ID_VS, 0, 0, SB_W, 50, "", CF_NOFOCUS);
    ctl_add(w, CT_HSCROLL, ID_HS, 0, 0, 50, SB_W, "", CF_NOFOCUS);
    w->focus = NULL;
    if (args && *args) {
        char ext[8];
        str_ncpy(p, args, 96);
        while (strlen(p) && p[strlen(p) - 1] == ' ') p[strlen(p) - 1] = 0;
        path_ext(ext, p);
        if (!strcmp(ext, "MID")) mm_import_midi(m->s, p);
        else if (mm_load(m->s, p) != 1) msgbox(w, "Cannot open the song file.", "Music Maker", MB_OK | MB_ICONEXCLAM);
    }
    wm_maximize(w);
    after_load(w, m);
    if (args && *args && !m->s->path[0] && m->s->nch) m->s->dirty = 1;
    return w;
}

int music_open(void) { return mmw != NULL; }

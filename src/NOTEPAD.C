/* NOTEPAD.C - Notepad: a Windows 3.1 style plain text editor */
#include "wrld.h"
#include <ctype.h>

#define NP_MAX   48000U
#define NP_FONT  FNT_SYSTEM
#define TABW     32

typedef struct {
    char far *t;                    /* text, '\n' line breaks, not terminated */
    unsigned len, cap;
    char far *undo;
    unsigned ulen, ucap;
    int ucaret, canundo, utyping;
    unsigned far *ln;               /* line start offsets */
    unsigned nl, lcap;
    unsigned caret, anchor;
    int top, hx, maxw, lh;
    int wrap, dirty, dragging;
    int prefx;                      /* preferred x for up/down movement */
    char path[80];
    char find[64];
    int fcase, fup;
} NP;

#define CM_NEW 101
#define CM_OPEN 102
#define CM_SAVE 103
#define CM_SAVEAS 104
#define CM_PRINT 105
#define CM_PAGESET 106
#define CM_PRSETUP 107
#define CM_EXIT 108
#define CM_UNDO 201
#define CM_CUT 202
#define CM_COPY 203
#define CM_PASTE 204
#define CM_DEL 205
#define CM_SELALL 206
#define CM_TIME 207
#define CM_WRAP 208
#define CM_FIND 301
#define CM_FINDNEXT 302
#define CM_HELP 401
#define CM_ABOUT 402

static MENUITEM m_file[] = {
    {"&New", CM_NEW, 0, NULL}, {"&Open...", CM_OPEN, 0, NULL}, {"&Save", CM_SAVE, 0, NULL},
    {"Save &As...", CM_SAVEAS, 0, NULL}, {"-", 0, 0, NULL}, {"&Print", CM_PRINT, MF_GRAYED, NULL},
    {"Page Se&tup...", CM_PAGESET, MF_GRAYED, NULL}, {"P&rint Setup...", CM_PRSETUP, MF_GRAYED, NULL},
    {"-", 0, 0, NULL}, {"E&xit", CM_EXIT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_edit[] = {
    {"&Undo\tCtrl+Z", CM_UNDO, 0, NULL}, {"-", 0, 0, NULL},
    {"Cu&t\tCtrl+X", CM_CUT, 0, NULL}, {"&Copy\tCtrl+C", CM_COPY, 0, NULL},
    {"&Paste\tCtrl+V", CM_PASTE, 0, NULL}, {"De&lete\tDel", CM_DEL, 0, NULL}, {"-", 0, 0, NULL},
    {"Select &All", CM_SELALL, 0, NULL}, {"Time/&Date\tF5", CM_TIME, 0, NULL}, {"-", 0, 0, NULL},
    {"&Word Wrap", CM_WRAP, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_search[] = {
    {"&Find...", CM_FIND, 0, NULL}, {"Find &Next\tF3", CM_FINDNEXT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&Contents", CM_HELP, 0, NULL}, {"-", 0, 0, NULL}, {"&About Notepad...", CM_ABOUT, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file}, {"&Edit", 0, 0, m_edit}, {"&Search", 0, 0, m_search}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL}
};

/* ------------------------------------------------------------ buffer */
static void far *np_realloc(void far *p, long n)
{
    return p ? farrealloc(p, n) : farmalloc(n);
}

static int reserve(NP *n, unsigned need)
{
    char far *nt;
    unsigned nc;
    if (need <= n->cap) return 1;
    if (need > NP_MAX) return 0;
    nc = need + 4096 > NP_MAX ? NP_MAX : need + 4096;
    nt = (char far *)np_realloc(n->t, (long)nc);
    if (!nt) return 0;
    n->t = nt; n->cap = nc;
    return 1;
}

static int cw(int ch, int x)
{
    if (ch == '\t') return ((x / TABW) + 1) * TABW - x;
    return t_charw(NP_FONT, (unsigned char)ch);
}

static int seg_w(NP *n, unsigned s, unsigned e)
{
    int x = 0;
    while (s < e) x += cw(n->t[s++], x);
    return x;
}

static void relayout(WINDOW *w, NP *n)
{
    unsigned p = 0, ls, lastsp;
    int x, maxw = wm_cw(w) - 4, c;
    if (maxw < 40) maxw = 40;
    n->nl = 0;
    n->maxw = 0;
    for (;;) {
        if (n->nl >= n->lcap) {
            unsigned nc = n->lcap ? n->lcap * 2 : 256;
            unsigned far *nn = (unsigned far *)np_realloc(n->ln, (long)nc * 2);
            if (!nn) break;
            n->ln = nn; n->lcap = nc;
        }
        ls = p;
        n->ln[n->nl++] = p;
        x = 0; lastsp = 0xFFFF;
        while (p < n->len && n->t[p] != '\n') {
            c = cw(n->t[p], x);
            if (n->wrap && x + c > maxw && p > ls) {
                if (lastsp != 0xFFFF && lastsp > ls) p = lastsp + 1;
                break;
            }
            if (n->t[p] == ' ' || n->t[p] == '\t') lastsp = p;
            x += c;
            p++;
        }
        if (x > n->maxw) n->maxw = x;
        if (p >= n->len) break;
        if (n->t[p] == '\n') p++;
        if (p > n->len) break;
    }
}

static unsigned line_of(NP *n, unsigned pos)
{
    unsigned lo = 0, hi, mid;
    if (!n->nl) return 0;
    hi = n->nl - 1;
    while (lo < hi) {
        mid = (unsigned)(((long)lo + hi + 1) / 2);
        if (n->ln[mid] <= pos) lo = mid; else hi = mid - 1;
    }
    return lo;
}

static unsigned line_end(NP *n, unsigned l)
{
    unsigned e = (l + 1 < n->nl) ? n->ln[l + 1] : n->len;
    if (e > n->ln[l] && e <= n->len && n->t[e - 1] == '\n') e--;
    return e;
}

static int vis_lines(WINDOW *w, NP *n) { int v = wm_ch(w) / n->lh; return v < 1 ? 1 : v; }

static void update_title(WINDOW *w, NP *n)
{
    char t[100];
    sprintf(t, "Notepad - %s", n->path[0] ? path_file(n->path) : "(Untitled)");
    wm_settitle(w, t);
}

static void scrollbars(WINDOW *w, NP *n)
{
    int vis = vis_lines(w, n), maxl = (int)n->nl - vis;
    wm_setscroll(w, 1, 0, maxl > 0 ? maxl : 0, n->top, vis);
    if (!n->wrap) {
        int hm = (n->maxw - wm_cw(w) + 4 + 31) / 8;
        wm_setscroll(w, 0, 0, hm > 0 ? hm : 0, n->hx, wm_cw(w) / 8);
    }
}

static void caret_update(WINDOW *w, NP *n)
{
    unsigned l = line_of(n, n->caret);
    int x = 2 + seg_w(n, n->ln[l], n->caret) - n->hx * 8, y = ((int)l - n->top) * n->lh;
    if (y < 0 || y >= wm_ch(w) || x < 0 || x > wm_cw(w)) wm_hidecaret(w);
    else wm_setcaret(w, x, y, n->lh);
}

static void ensure_caret(WINDOW *w, NP *n)
{
    unsigned l = line_of(n, n->caret);
    int vis = vis_lines(w, n), x, cwid = wm_cw(w), old_top = n->top, old_hx = n->hx;
    if ((int)l < n->top) n->top = l;
    if ((int)l >= n->top + vis) n->top = l - vis + 1;
    if (!n->wrap) {
        x = seg_w(n, n->ln[l], n->caret);
        if (x - n->hx * 8 < 0) n->hx = x / 8 - 4;
        if (x - n->hx * 8 > cwid - 8) n->hx = (x - cwid) / 8 + 8;
        if (n->hx < 0) n->hx = 0;
    }
    if (n->top != old_top || n->hx != old_hx) wm_invalidate(w);
    scrollbars(w, n);
    caret_update(w, n);
}

static void changed(WINDOW *w, NP *n)
{
    relayout(w, n);
    if (n->top > (int)n->nl - 1) n->top = n->nl - 1;
    if (n->top < 0) n->top = 0;
    wm_invalidate(w);
    ensure_caret(w, n);
}

static void save_undo(NP *n, int typing)
{
    if (typing && n->utyping && n->canundo) return;
    n->utyping = typing;
    if (n->ucap < n->len + 1) {
        char far *u = (char far *)np_realloc(n->undo, (long)n->len + 1024);
        if (!u) { n->canundo = 0; return; }
        n->undo = u; n->ucap = n->len + 1024;
    }
    if (n->len) memcpy(n->undo, n->t, n->len);
    n->ulen = n->len;
    n->ucaret = n->caret;
    n->canundo = 1;
}

static void do_undo(WINDOW *w, NP *n)
{
    char far *tb;
    unsigned tl, tc;
    if (!n->canundo) return;
    tb = n->t; tl = n->len; tc = n->cap;
    n->t = n->undo; n->len = n->ulen; n->cap = n->ucap;
    n->undo = tb; n->ulen = tl; n->ucap = tc;
    n->caret = n->anchor = n->ucaret > (int)n->len ? n->len : n->ucaret;
    n->ucaret = n->caret;
    n->utyping = 0;
    n->dirty = 1;
    changed(w, n);
}

static void sel_range(NP *n, unsigned *s, unsigned *e)
{
    *s = n->caret < n->anchor ? n->caret : n->anchor;
    *e = n->caret < n->anchor ? n->anchor : n->caret;
}

static void del_sel(NP *n)
{
    unsigned s, e;
    sel_range(n, &s, &e);
    if (s == e) return;
    memmove(n->t + s, n->t + e, n->len - e);
    n->len -= e - s;
    n->caret = n->anchor = s;
}

static int insert(WINDOW *w, NP *n, const char far *s, unsigned cnt)
{
    unsigned k, j;
    unsigned s0, e0;
    sel_range(n, &s0, &e0);
    if (n->len - (e0 - s0) + cnt > NP_MAX || !reserve(n, n->len - (e0 - s0) + cnt)) {
        msgbox(w, "Not enough memory to complete this operation.\nThe file is too large for Notepad.", "Notepad", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    del_sel(n);
    memmove(n->t + n->caret + cnt, n->t + n->caret, n->len - n->caret);
    for (k = 0, j = 0; k < cnt; k++) {
        if (s[k] == '\r') continue;
        n->t[n->caret + j++] = s[k];
    }
    if (j < cnt) memmove(n->t + n->caret + j, n->t + n->caret + cnt, n->len - n->caret);
    n->len += j;
    n->caret += j;
    n->anchor = n->caret;
    n->dirty = 1;
    return 1;
}

/* ------------------------------------------------------------ files */
static int load_file(WINDOW *w, NP *n, const char *path)
{
    FILE *f = fopen(path, "rb");
    long sz;
    unsigned p = 0;
    int c;
    if (!f) {
        char m[120];
        sprintf(m, "Cannot open the file %s.", path);
        msgbox(w, m, "Notepad", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    fseek(f, 0L, SEEK_END);
    sz = ftell(f);
    fseek(f, 0L, SEEK_SET);
    if (sz > (long)NP_MAX - 100) {
        fclose(f);
        msgbox(w, "This file is too large for Notepad.\nUse another editor to edit the file.", "Notepad", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (!reserve(n, (unsigned)sz + 64)) { fclose(f); msgbox(w, "Not enough memory to open the file.", "Notepad", MB_OK | MB_ICONSTOP); return 0; }
    while ((c = fgetc(f)) != EOF) {
        if (c == '\r') continue;
        if (c == 26) break;
        n->t[p++] = (char)c;
    }
    fclose(f);
    n->len = p;
    n->caret = n->anchor = 0;
    n->top = 0; n->hx = 0;
    n->dirty = 0;
    n->canundo = 0;
    str_ncpy(n->path, path, 80);
    str_upper(n->path);
    if (n->len >= 4 && !memcmp(n->t, ".LOG", 4)) {
        struct date d;
        struct time t;
        char buf[40];
        getdate(&d); gettime(&t);
        sprintf(buf, "\n%d:%02d %s %d/%d/%d\n", t.ti_hour % 12 ? t.ti_hour % 12 : 12, t.ti_min, t.ti_hour < 12 ? "AM" : "PM",
                d.da_mon, d.da_day, d.da_year);
        n->caret = n->anchor = n->len;
        insert(w, n, (char far *)buf, strlen(buf));
    }
    return 1;
}

static int save_file(WINDOW *w, NP *n, const char *path)
{
    FILE *f = fopen(path, "wb");
    unsigned i;
    if (!f) {
        char m[120];
        sprintf(m, "Cannot create the file %s.\nMake sure the path and filename are correct.", path);
        msgbox(w, m, "Notepad", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    for (i = 0; i < n->len; i++) {
        if (n->t[i] == '\n') fputc('\r', f);
        fputc(n->t[i], f);
    }
    if (ferror(f)) { fclose(f); msgbox(w, "Error writing the file. The disk may be full.", "Notepad", MB_OK | MB_ICONSTOP); return 0; }
    fclose(f);
    str_ncpy(n->path, path, 80);
    str_upper(n->path);
    n->dirty = 0;
    update_title(w, n);
    return 1;
}

static int save_as(WINDOW *w, NP *n)
{
    char p[96];
    strcpy(p, n->path[0] ? n->path : "*.TXT");
    if (filedlg(w, "Save As", p, "Text Files (*.TXT)|*.TXT|All Files (*.*)|*.*", 1) != IDOK) return 0;
    return save_file(w, n, p);
}

static int do_save(WINDOW *w, NP *n)
{
    if (!n->path[0]) return save_as(w, n);
    return save_file(w, n, n->path);
}

static int query_save(WINDOW *w, NP *n)
{
    char m[160];
    int r;
    if (!n->dirty) return 1;
    sprintf(m, "The text in the %s file has changed.\n\nDo you want to save the changes?", n->path[0] ? path_file(n->path) : "(Untitled)");
    if (w->state == WST_MIN) wm_restore(w);
    r = msgbox(w, m, "Notepad", MB_YESNOCANCEL | MB_ICONEXCLAM);
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return do_save(w, n);
    return 1;
}

/* ------------------------------------------------------------ find */
static int find_next(WINDOW *w, NP *n)
{
    unsigned fl = strlen(n->find), i, k, s, e;
    long start;
    if (!fl) return 0;
    sel_range(n, &s, &e);
    if (!n->fup) {
        for (i = e; i + fl <= n->len; i++) {
            for (k = 0; k < fl; k++) {
                char a = n->t[i + k], b = n->find[k];
                if (!n->fcase) { a = toupper((unsigned char)a); b = toupper((unsigned char)b); }
                if (a != b) break;
            }
            if (k == fl) { n->anchor = i; n->caret = i + fl; wm_invalidate(w); ensure_caret(w, n); return 1; }
        }
    } else {
        for (start = (long)s - 1; start >= 0; start--) {
            i = (unsigned)start;
            if (i + fl > n->len) continue;
            for (k = 0; k < fl; k++) {
                char a = n->t[i + k], b = n->find[k];
                if (!n->fcase) { a = toupper((unsigned char)a); b = toupper((unsigned char)b); }
                if (a != b) break;
            }
            if (k == fl) { n->anchor = i; n->caret = i + fl; wm_invalidate(w); ensure_caret(w, n); return 1; }
        }
    }
    {
        char m[100];
        sprintf(m, "Cannot find \"%s\"", n->find);
        msgbox(w, m, "Notepad", MB_OK | MB_ICONINFO);
    }
    return 0;
}

typedef struct { WINDOW *np; } FINDD;

static long find_proc(WINDOW *w, int msg, int a, long b)
{
    FINDD *fd = (FINDD *)w->data;
    NP *n;
    if (msg == WM_COMMAND && b == CN_CLICKED && (a == IDOK || a == 20)) {
        if (!wm_isvalid(fd->np)) { dlg_end(w, IDCANCEL); return 1; }
        n = (NP *)fd->np->data;
        str_ncpy(n->find, ctl_gettext(w, 10), 64);
        n->fcase = ctl_getvalue(w, 11);
        n->fup = ctl_getvalue(w, 12);
        find_next(fd->np, n);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void find_dlg(WINDOW *w, NP *n)
{
    FINDD fd;
    WINDOW *d;
    fd.np = w;
    d = dlg_create(w, "Find", 370, 100, find_proc, &fd);
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 10, 14, 80, 18, "Fi&nd What:", 0);
    ctl_add(d, CT_EDIT, 10, 96, 10, 176, 24, n->find, 0);
    ctl_add(d, CT_CHECK, 11, 10, 66, 110, 20, "Match &Case", 0);
    ctl_add(d, CT_GROUP, 0, 138, 42, 134, 50, "Direction", 0);
    ctl_add(d, CT_RADIO, 12, 146, 62, 52, 20, "&Up", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 13, 204, 62, 64, 20, "&Down", 0);
    ctl_add(d, CT_BUTTON, 20, 284, 10, 76, 26, "&Find Next", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 284, 42, 76, 26, "Cancel", 0);
    ctl_setvalue(d, 11, n->fcase);
    ctl_setvalue(d, n->fup ? 12 : 13, 1);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
}

/* ------------------------------------------------------------ painting */
static void paint(WINDOW *w, NP *n)
{
    int vis = vis_lines(w, n) + 1, i, x, y;
    unsigned l, p, e, s0, s1;
    int foc = (w == active);
    sel_range(n, &s0, &s1);
    for (i = 0; i < vis; i++) {
        l = n->top + i;
        if (l >= n->nl) break;
        y = i * n->lh;
        if (!g_visible(0, y, wm_cw(w), n->lh)) continue;
        p = n->ln[l];
        e = line_end(n, l);
        x = 2 - n->hx * 8;
        while (p < e) {
            int ch = (unsigned char)n->t[p], wd = cw(ch, x + n->hx * 8 - 2);
            int sel = foc || 1;
            int insel = (p >= s0 && p < s1 && sel);
            if (x > wm_cw(w)) break;
            if (x + wd >= 0) {
                if (insel) {
                    g_fill(x, y, wd, n->lh, SYSC(SC_HIGHLIGHT));
                    if (ch != '\t') g_char(x, y, ch, NP_FONT, SYSC(SC_HIGHLIGHTTEXT));
                } else if (ch != '\t') g_char(x, y, ch, NP_FONT, SYSC(SC_WINDOWTEXT));
            }
            x += wd;
            p++;
        }
        if (s0 != s1 && e < s1 && e >= s0 && e < n->len && n->t[e] == '\n' && x >= 0)
            g_fill(x, y, 4, n->lh, SYSC(SC_HIGHLIGHT));
    }
}

static unsigned pos_from_xy(WINDOW *w, NP *n, int mx, int my)
{
    int li = n->top + (my < 0 ? -1 : my / n->lh), x;
    unsigned p, e;
    (void)w;
    if (li < 0) li = 0;
    if (li >= (int)n->nl) li = n->nl - 1;
    p = n->ln[li];
    e = line_end(n, li);
    x = 2 - n->hx * 8;
    while (p < e) {
        int wd = cw(n->t[p], x + n->hx * 8 - 2);
        if (mx < x + wd / 2) break;
        x += wd;
        p++;
    }
    return p;
}

static unsigned pos_at_x(NP *n, unsigned l, int px)
{
    unsigned p = n->ln[l], e = line_end(n, l);
    int x = 0;
    while (p < e) {
        int wd = cw(n->t[p], x);
        if (px < x + wd / 2) break;
        x += wd;
        p++;
    }
    return p;
}

static int isword(int c) { return isalnum(c) || c == '_' || c > 127; }

static void copy_sel(NP *n)
{
    unsigned s, e, i, k = 0;
    char far *buf;
    sel_range(n, &s, &e);
    if (s == e) return;
    buf = (char far *)farmalloc((long)(e - s) * 2 + 2);
    if (!buf) return;
    for (i = s; i < e; i++) {
        if (n->t[i] == '\n') buf[k++] = '\r';
        buf[k++] = n->t[i];
    }
    clip_settext(buf, k);
    farfree(buf);
}

static void time_date(WINDOW *w, NP *n)
{
    struct date d;
    struct time t;
    char buf[40];
    getdate(&d); gettime(&t);
    sprintf(buf, "%d:%02d %s %d/%d/%d", t.ti_hour % 12 ? t.ti_hour % 12 : 12, t.ti_min, t.ti_hour < 12 ? "AM" : "PM",
            d.da_mon, d.da_day, d.da_year);
    save_undo(n, 0);
    if (insert(w, n, (char far *)buf, strlen(buf))) changed(w, n);
}

static void set_wrap(WINDOW *w, NP *n, int on)
{
    n->wrap = on;
    if (on) w->style &= ~WS_HSCROLL; else w->style |= WS_HSCROLL;
    n->hx = 0;
    w->hs.pos = 0;
    changed(w, n);
    wm_invalidate(w);
    ini_setint(cfg, "Notepad", "WordWrap", on);
}

static int key(WINDOW *w, NP *n, int k, int sh)
{
    unsigned l = line_of(n, n->caret), p;
    int vis = vis_lines(w, n), move = 1, keepx = 0;
    char ch;
    switch (k) {
    case K_LEFT: if (n->caret > 0) n->caret--; break;
    case K_RIGHT: if (n->caret < n->len) n->caret++; break;
    case K_CLEFT:
        p = n->caret;
        while (p > 0 && !isword((unsigned char)n->t[p - 1])) p--;
        while (p > 0 && isword((unsigned char)n->t[p - 1])) p--;
        n->caret = p;
        break;
    case K_CRIGHT:
        p = n->caret;
        while (p < n->len && isword((unsigned char)n->t[p])) p++;
        while (p < n->len && !isword((unsigned char)n->t[p])) p++;
        n->caret = p;
        break;
    case K_UP: case K_DOWN: case K_PGUP: case K_PGDN: {
        int target = (int)l + (k == K_UP ? -1 : k == K_DOWN ? 1 : k == K_PGUP ? -vis : vis);
        if (n->prefx < 0) n->prefx = seg_w(n, n->ln[l], n->caret);
        if (target < 0) target = 0;
        if (target >= (int)n->nl) target = n->nl - 1;
        if (k == K_PGUP || k == K_PGDN) {
            n->top += target - (int)l;
            if (n->top > (int)n->nl - vis) n->top = n->nl - vis;
            if (n->top < 0) n->top = 0;
            wm_invalidate(w);
        }
        n->caret = pos_at_x(n, target, n->prefx);
        keepx = 1;
        break;
    }
    case K_HOME: n->caret = n->ln[l]; break;
    case K_END: n->caret = line_end(n, l); break;
    case K_CHOME: n->caret = 0; break;
    case K_CEND: n->caret = n->len; break;
    default: move = 0;
    }
    if (move) {
        if (!keepx) n->prefx = -1;
        if (!(sh & KS_SHIFT)) {
            if (n->anchor != n->caret) wm_invalidate(w);
            n->anchor = n->caret;
        } else wm_invalidate(w);
        ensure_caret(w, n);
        return 1;
    }
    n->prefx = -1;
    switch (k) {
    case K_BS:
        if (n->caret == n->anchor) { if (!n->caret) return 1; n->anchor = n->caret - 1; }
        save_undo(n, 1);
        del_sel(n);
        n->dirty = 1;
        changed(w, n);
        return 1;
    case K_DEL:
        if (n->caret == n->anchor) { if (n->caret >= n->len) return 1; n->anchor = n->caret + 1; }
        save_undo(n, 0);
        del_sel(n);
        n->dirty = 1;
        changed(w, n);
        return 1;
    case 3: copy_sel(n); return 1;
    case 24: if (n->caret != n->anchor) { save_undo(n, 0); copy_sel(n); del_sel(n); n->dirty = 1; changed(w, n); } return 1;
    case 22: {
        unsigned cl;
        char far *ct = clip_gettext(&cl);
        if (ct && cl) { save_undo(n, 0); if (insert(w, n, ct, cl)) changed(w, n); }
        return 1;
    }
    case 26: do_undo(w, n); return 1;
    case K_F3: if (n->find[0]) find_next(w, n); else find_dlg(w, n); return 1;
    case K_F5: time_date(w, n); return 1;
    case K_ENTER: ch = '\n'; break;
    case K_TAB: ch = '\t'; break;
    default:
        if (k >= 32 && k < 256 && k != 127) { ch = (char)k; break; }
        return 0;
    }
    save_undo(n, 1);
    if (insert(w, n, (char far *)&ch, 1)) changed(w, n);
    return 1;
}

static long proc(WINDOW *w, int msg, int a, long b)
{
    NP *n = (NP *)w->data;
    char path[96];
    unsigned s, e;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->cursor = CUR_IBEAM;
        w->icon = icon_get("NOTEPAD");
        if (n) relayout(w, n);
        return 0;
    case WM_PAINT:
        if (n) paint(w, n);
        return 1;
    case WM_SIZE:
        if (n && a > 0) { relayout(w, n); ensure_caret(w, n); wm_invalidate(w); }
        return 0;
    case WM_ACTIVATE:
        if (n) { if (a) caret_update(w, n); else wm_hidecaret(w); wm_invalidate(w); }
        return 0;
    case WM_VSCROLL:
        n->top = sb_newpos(&w->vs, a, b);
        w->vs.pos = n->top;
        wm_invalidate(w);
        caret_update(w, n);
        return 1;
    case WM_HSCROLL:
        n->hx = sb_newpos(&w->hs, a, b);
        w->hs.pos = n->hx;
        wm_invalidate(w);
        caret_update(w, n);
        return 1;
    case WM_LBUTTONDBLCLK:
        s = pos_from_xy(w, n, a, (int)b);
        e = s;
        while (s > 0 && isword((unsigned char)n->t[s - 1])) s--;
        while (e < n->len && isword((unsigned char)n->t[e])) e++;
        n->anchor = s; n->caret = e;
        wm_invalidate(w);
        ensure_caret(w, n);
        return 1;
    case WM_LBUTTONDOWN:
        n->caret = pos_from_xy(w, n, a, (int)b);
        if (!(kb_shift & KS_SHIFT)) n->anchor = n->caret;
        n->dragging = 1;
        n->prefx = -1;
        wm_invalidate(w);
        ensure_caret(w, n);
        return 1;
    case WM_MOUSEMOVE:
        if (n->dragging && (ms_b & 1)) {
            unsigned p = pos_from_xy(w, n, a, (int)b);
            if ((int)b < 0 && n->top > 0) n->top--;
            if ((int)b >= wm_ch(w) && n->top < (int)n->nl - vis_lines(w, n)) n->top++;
            if (p != n->caret) { n->caret = p; wm_invalidate(w); ensure_caret(w, n); }
        }
        return 1;
    case WM_LBUTTONUP:
        n->dragging = 0;
        return 1;
    case WM_KEY:
        return key(w, n, a, (int)b);
    case WM_INITMENU:
        sel_range(n, &s, &e);
        menu_gray(m_bar, CM_UNDO, !n->canundo);
        menu_gray(m_bar, CM_CUT, s == e);
        menu_gray(m_bar, CM_COPY, s == e);
        menu_gray(m_bar, CM_DEL, s == e);
        { unsigned cl; char far *ct = clip_gettext(&cl); menu_gray(m_bar, CM_PASTE, !ct || !cl); }
        menu_check(m_bar, CM_WRAP, n->wrap);
        return 0;
    case WM_COMMAND:
        switch (a) {
        case CM_NEW:
            if (!query_save(w, n)) return 1;
            n->len = 0; n->caret = n->anchor = 0; n->top = n->hx = 0; n->path[0] = 0; n->dirty = 0; n->canundo = 0;
            update_title(w, n);
            changed(w, n);
            return 1;
        case CM_OPEN:
            if (!query_save(w, n)) return 1;
            strcpy(path, "*.TXT");
            if (filedlg(w, "Open", path, "Text Files (*.TXT)|*.TXT|All Files (*.*)|*.*", 0) == IDOK && wm_isvalid(w)) {
                wm_busy(1);
                if (load_file(w, n, path)) { update_title(w, n); changed(w, n); }
                wm_busy(0);
            }
            return 1;
        case CM_SAVE: do_save(w, n); return 1;
        case CM_SAVEAS: save_as(w, n); return 1;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case CM_UNDO: do_undo(w, n); return 1;
        case CM_CUT: key(w, n, 24, 0); return 1;
        case CM_COPY: copy_sel(n); return 1;
        case CM_PASTE: key(w, n, 22, 0); return 1;
        case CM_DEL: if (n->caret != n->anchor) key(w, n, K_DEL, 0); return 1;
        case CM_SELALL: n->anchor = 0; n->caret = n->len; wm_invalidate(w); ensure_caret(w, n); return 1;
        case CM_TIME: time_date(w, n); return 1;
        case CM_WRAP: set_wrap(w, n, !n->wrap); return 1;
        case CM_FIND: find_dlg(w, n); return 1;
        case CM_FINDNEXT: if (n->find[0]) find_next(w, n); else find_dlg(w, n); return 1;
        case CM_HELP: app_run("NOTEPAD C:\\WRLD\\README.TXT", NULL); return 1;
        case CM_ABOUT: aboutbox(w, "Notepad", "A simple editor for plain text files up to 48 KB.", w->icon); return 1;
        }
        return 0;
    case WM_CLOSE:
        if (query_save(w, n) && wm_isvalid(w)) wm_destroy(w);
        return 1;
    case WM_QUERYEND:
        return query_save(w, n);
    case WM_SAVESTATE:
        if (b) strcpy((char *)(void far *)b, n->path);
        return 1;
    case WM_DESTROY:
        if (n) {
            if (n->t) farfree(n->t);
            if (n->undo) farfree(n->undo);
            if (n->ln) farfree(n->ln);
            free(n);
            w->data = NULL;
        }
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *notepad_main(const char *args)
{
    NP *n = (NP *)calloc(1, sizeof(NP));
    WINDOW *w;
    if (!n) { msgbox(active, "Not enough memory to start Notepad.", "Notepad", MB_OK | MB_ICONSTOP); return NULL; }
    n->lh = t_height(NP_FONT);
    n->prefx = -1;
    n->fup = 0;
    n->wrap = ini_getint(cfg, "Notepad", "WordWrap", 0);
    if (!reserve(n, 4096)) { free(n); msgbox(active, "Not enough memory to start Notepad.", "Notepad", MB_OK | MB_ICONSTOP); return NULL; }
    w = wm_create("Notepad - (Untitled)", CW_DEFAULT, CW_DEFAULT, 480, 320,
                  WS_OVERLAPPED | WS_VSCROLL | (n->wrap ? 0 : WS_HSCROLL), proc, n, NULL);
    if (!w) { farfree(n->t); free(n); return NULL; }
    if (args && *args) {
        char p[96];
        str_ncpy(p, args, 96);
        while (strlen(p) && p[strlen(p) - 1] == ' ') p[strlen(p) - 1] = 0;
        if (p[0]) {
            if (!strchr(p, '.')) strcat(p, ".TXT");
            if (load_file(w, n, p)) update_title(w, n);
            else { str_ncpy(n->path, p, 80); str_upper(n->path); update_title(w, n); }
        }
    }
    changed(w, n);
    return w;
}

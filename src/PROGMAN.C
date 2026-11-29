/*
 * PROGMAN.C - App Manager: the Program Manager of WRLDi486.
 * MDI group windows containing program items; groups/items are stored in
 * PROGMAN.INI.  Closing the App Manager ends the WRLDi486 session.
 */
#include "wrld.h"
#include <dir.h>

#define MAXGROUPS 16
#define CELL_H 70

typedef struct { char title[40]; char cmd[80]; char icon[9]; char dir[64]; } PITEM;
typedef struct {
    char name[40];
    PITEM *it;
    int n, cap, sel;
    WINDOW *w;
    RECT r;
    int state;
} PGROUP;

static PGROUP *grp[MAXGROUPS];
static int ngrp;
static WINDOW *pm;
static INI *pini;
static int opt_auto = 1, opt_minuse = 0, opt_save = 1;

/* drag state */
static int dg_on, dg_group, dg_item, dg_sx, dg_sy, dg_moved;
static RECT dg_r;

#define CM_NEW      101
#define CM_OPEN     102
#define CM_MOVE     103
#define CM_COPY     104
#define CM_DELETE   105
#define CM_PROPS    106
#define CM_RUN      107
#define CM_EXIT     108
#define CM_AUTO     201
#define CM_MINUSE   202
#define CM_SAVE     203
#define CM_CASCADE  301
#define CM_TILE     302
#define CM_ARRANGE  303
#define CM_WIN0     310
#define CM_ABOUT    401
#define CM_HELPIDX  402

static MENUITEM m_file[] = {
    {"&New...", CM_NEW, 0, NULL},
    {"&Open\tEnter", CM_OPEN, 0, NULL},
    {"&Move...\tF7", CM_MOVE, 0, NULL},
    {"&Copy...\tF8", CM_COPY, 0, NULL},
    {"&Delete\tDel", CM_DELETE, 0, NULL},
    {"&Properties...\tAlt+Enter", CM_PROPS, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Run...", CM_RUN, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit WRLDi486...", CM_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_opt[] = {
    {"&Auto Arrange", CM_AUTO, 0, NULL},
    {"&Minimize on Use", CM_MINUSE, 0, NULL},
    {"&Save Settings on Exit", CM_SAVE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static char winlbl[MAXGROUPS][44];
static MENUITEM m_win[MAXGROUPS + 5] = {
    {"&Cascade\tShift+F5", CM_CASCADE, 0, NULL},
    {"&Tile\tShift+F4", CM_TILE, 0, NULL},
    {"&Arrange Icons", CM_ARRANGE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&Contents", CM_HELPIDX, 0, NULL},
    {"-", 0, 0, NULL},
    {"&About App Manager...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file},
    {"&Options", 0, 0, m_opt},
    {"&Window", 0, 0, m_win},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static long group_proc(WINDOW *w, int msg, int a, long b);

/* ------------------------------------------------------------ data */
static PGROUP *find_group(WINDOW *w)
{
    int i;
    for (i = 0; i < ngrp; i++) if (grp[i]->w == w) return grp[i];
    return NULL;
}

static int group_index(PGROUP *g)
{
    int i;
    for (i = 0; i < ngrp; i++) if (grp[i] == g) return i;
    return -1;
}

static int add_item(PGROUP *g, const char *title, const char *cmd, const char *icon, const char *dir, int at)
{
    int i;
    if (g->n >= g->cap) {
        int nc = g->cap ? g->cap + 8 : 8;
        PITEM *ni = (PITEM *)realloc(g->it, nc * sizeof(PITEM));
        if (!ni) return -1;
        g->it = ni; g->cap = nc;
    }
    if (at < 0 || at > g->n) at = g->n;
    for (i = g->n; i > at; i--) g->it[i] = g->it[i - 1];
    str_ncpy(g->it[at].title, title, 40);
    str_ncpy(g->it[at].cmd, cmd, 80);
    str_ncpy(g->it[at].icon, icon, 9);
    str_ncpy(g->it[at].dir, dir ? dir : "", 64);
    g->n++;
    return at;
}

static void del_item(PGROUP *g, int i)
{
    int k;
    if (i < 0 || i >= g->n) return;
    for (k = i; k < g->n - 1; k++) g->it[k] = g->it[k + 1];
    g->n--;
    if (g->sel >= g->n) g->sel = g->n - 1;
}

static PGROUP *new_group(const char *name)
{
    PGROUP *g;
    if (ngrp >= MAXGROUPS) return NULL;
    g = (PGROUP *)calloc(1, sizeof(PGROUP));
    if (!g) return NULL;
    str_ncpy(g->name, name, 40);
    g->sel = 0;
    grp[ngrp++] = g;
    return g;
}

static void defaults(void)
{
    PGROUP *g;
    g = new_group("Main");
    if (g) {
        add_item(g, "File Manager", "WINFILE.EXE", "WINFILE", "", -1);
        add_item(g, "Control Panel", "CONTROL.EXE", "CONTROL", "", -1);
        add_item(g, "MS-DOS Prompt", "COMMAND.COM", "DOS", "C:\\", -1);
        add_item(g, "System Info", "WRLDINFO.EXE", "SYSINFO", "", -1);
        add_item(g, "Task List", "TASKMAN.EXE", "TASKMAN", "", -1);
        add_item(g, "Read Me", "NOTEPAD.EXE C:\\WRLD\\README.TXT", "README", "", -1);
        r_set(&g->r, 6, 6, 440, 200);
    }
    g = new_group("Programs");
    if (g) {
        add_item(g, "Notepad", "NOTEPAD.EXE", "NOTEPAD", "", -1);
        add_item(g, "Paint", "PBRUSH.EXE", "PAINT", "", -1);
        add_item(g, "Character Map", "CHARMAP.EXE", "CHARMAP", "", -1);
        add_item(g, "Clock", "CLOCK.EXE", "CLOCK", "", -1);
        add_item(g, "Calendar", "CALENDAR.EXE", "CALENDAR", "", -1);
        add_item(g, "Music Maker", "MUSIC.EXE", "MUSIC", "", -1);
        add_item(g, "Sound Recorder", "SOUNDREC.EXE", "SOUNDREC", "", -1);
        add_item(g, "Media Player", "MPLAYER.EXE", "MPLAYER", "", -1);
        r_set(&g->r, 26, 26, 440, 200);
        g->state = WST_MIN;
    }
    g = new_group("Games");
    if (g) {
        add_item(g, "Solitaire", "SOL.EXE", "SOL", "", -1);
        add_item(g, "Minesweeper", "WINMINE.EXE", "WINMINE", "", -1);
        add_item(g, "Reversi", "REVERSI.EXE", "REVERSI", "", -1);
        add_item(g, "Hangman", "HANGMAN.EXE", "HANGMAN", "", -1);
        add_item(g, "WRLDenstein 3D", "C:\\GAMES\\WOLF3D\\WOLF3D.EXE", "WOLF3D", "C:\\GAMES\\WOLF3D", -1);
        r_set(&g->r, 46, 46, 440, 200);
        g->state = WST_MIN;
    }
    g = new_group("MS-DOS Apps");
    if (g) {
        add_item(g, "MS-DOS Prompt", "COMMAND.COM", "DOS", "C:\\", -1);
        add_item(g, "Turbo C 2.01", "D:\\TC\\TC.EXE", "TC", "D:\\TC", -1);
        add_item(g, "Edit README", "NOTEPAD.EXE C:\\WRLD\\README.TXT", "README", "", -1);
        r_set(&g->r, 66, 66, 440, 200);
        g->state = WST_MIN;
    }
}

static void load_groups(void)
{
    char *keys[40];
    const char *v;
    int i, n, k, gi;
    PGROUP *g;
    {
        char path[96];
        path_join(path, g_home, "PROGMAN.INI");
        pini = ini_open(path);
    }
    opt_auto = ini_getint(pini, "Settings", "AutoArrange", 1);
    opt_minuse = ini_getint(pini, "Settings", "MinOnRun", 0);
    opt_save = ini_getint(pini, "Settings", "SaveSettings", 1);
    n = ini_getint(pini, "Groups", "Count", 0);
    for (gi = 1; gi <= n && gi <= MAXGROUPS; gi++) {
        char sec[16];
        sprintf(sec, "Group%d", gi);
        v = ini_get(pini, sec, "Name", NULL);
        if (!v) continue;
        g = new_group(v);
        if (!g) break;
        v = ini_get(pini, sec, "Window", "20 20 440 200 0");
        {
            int x = 20, y = 20, w = 440, h = 200, s = 0;
            sscanf(v, "%d %d %d %d %d", &x, &y, &w, &h, &s);
            r_set(&g->r, x, y, w, h);
            g->state = s;
        }
        k = ini_keys(pini, sec, keys, 40);
        for (i = 0; i < k; i++) {
            char line[220], *f[4], *p;
            int nf = 1;
            if (strnicmp(keys[i], "Item", 4)) continue;
            p = strchr(keys[i], '=');
            if (!p) continue;
            str_ncpy(line, p + 1, sizeof(line));
            f[0] = line;
            for (p = line; *p && nf < 4; p++) if (*p == '|') { *p = 0; f[nf++] = p + 1; }
            while (nf < 4) f[nf++] = "";
            add_item(g, f[0], f[1], f[2][0] ? f[2] : "APP", f[3], -1);
        }
    }
    if (!ngrp) defaults();
}

static void save_groups(void)
{
    int i, k;
    char sec[16], key[16], line[220];
    if (!pini) return;
    for (i = 1; i <= MAXGROUPS; i++) { sprintf(sec, "Group%d", i); ini_delsec(pini, sec); }
    ini_setint(pini, "Groups", "Count", ngrp);
    ini_setint(pini, "Settings", "AutoArrange", opt_auto);
    ini_setint(pini, "Settings", "MinOnRun", opt_minuse);
    ini_setint(pini, "Settings", "SaveSettings", opt_save);
    if (pm) {
        RECT r = (pm->state == WST_NORMAL) ? pm->r : pm->rnorm;
        sprintf(line, "%d %d %d %d %d", r.l, r.t, r.r - r.l, r.b - r.t, pm->state == WST_MAX ? 2 : 0);
        ini_set(pini, "Settings", "Window", line);
    }
    for (i = 0; i < ngrp; i++) {
        PGROUP *g = grp[i];
        RECT r = g->r, cl;
        int st = g->state;
        if (g->w && !g->w->dead && pm) {
            wm_client(pm, &cl);
            r = (g->w->state == WST_NORMAL) ? g->w->r : g->w->rnorm;
            r_off(&r, -cl.l, -cl.t);
            st = g->w->state;
        }
        sprintf(sec, "Group%d", i + 1);
        ini_set(pini, sec, "Name", g->name);
        sprintf(line, "%d %d %d %d %d", r.l, r.t, r.r - r.l, r.b - r.t, st);
        ini_set(pini, sec, "Window", line);
        for (k = 0; k < g->n; k++) {
            sprintf(key, "Item%d", k + 1);
            sprintf(line, "%s|%s|%s|%s", g->it[k].title, g->it[k].cmd, g->it[k].icon, g->it[k].dir);
            ini_set(pini, sec, key, line);
        }
    }
    ini_save(pini);
}

/* ------------------------------------------------------------ group window layout */
static int cols_of(WINDOW *w)
{
    int c = wm_cw(w) / cfg_icon_spacing;
    return c < 1 ? 1 : c;
}

static void item_pos(WINDOW *w, int i, int *x, int *y)
{
    int c = cols_of(w);
    *x = (i % c) * cfg_icon_spacing;
    *y = (i / c - w->vs.pos) * CELL_H;
}

static void update_scroll(WINDOW *w)
{
    PGROUP *g = find_group(w);
    int rows, vis, k;
    if (!g) return;
    for (k = 0; k < 2; k++) {
        rows = (g->n + cols_of(w) - 1) / cols_of(w);
        vis = wm_ch(w) / CELL_H;
        if (vis < 1) vis = 1;
        if ((rows > vis) != ((w->style & WS_VSCROLL) != 0)) {
            if (rows > vis) w->style |= WS_VSCROLL;
            else { w->style &= ~WS_VSCROLL; w->vs.pos = 0; }
            wm_invalidate(w);
            continue;
        }
        break;
    }
    wm_setscroll(w, 1, 0, rows > vis ? rows - vis : 0, w->vs.pos, vis);
}

static int item_at(WINDOW *w, int x, int y)
{
    PGROUP *g = find_group(w);
    int i, ix, iy;
    if (!g) return -1;
    for (i = 0; i < g->n; i++) {
        item_pos(w, i, &ix, &iy);
        if (x >= ix + cfg_icon_spacing / 2 - 20 && x < ix + cfg_icon_spacing / 2 + 20 && y >= iy + 2 && y < iy + 38) return i;
        if (x >= ix + 2 && x < ix + cfg_icon_spacing - 2 && y >= iy + 38 && y < iy + 38 + 2 * 14) return i;
    }
    return -1;
}

static void paint_label2(int cx, int y, const char *t, int sel, int maxw)
{
    int tw = t_width(FNT_SANS, t), h = t_height(FNT_SANS), n, last, lw, i, w1, w2;
    int tc = sel ? SYSC(SC_HIGHLIGHTTEXT) : SYSC(SC_WINDOWTEXT);
    const char *t2;
    if (tw <= maxw) {
        if (sel) g_fill(cx - tw / 2 - 2, y, tw + 4, h + 1, SYSC(SC_HIGHLIGHT));
        g_text(cx - tw / 2, y, t, FNT_SANS, tc);
        return;
    }
    n = 0; last = -1; lw = 0;
    while (t[n]) {
        lw += t_charw(FNT_SANS, (unsigned char)t[n]);
        if (lw > maxw) break;
        if (t[n] == ' ') last = n;
        n++;
    }
    if (last > 0) n = last;
    w1 = t_widthn(FNT_SANS, t, n);
    t2 = t + n;
    while (*t2 == ' ') t2++;
    i = strlen(t2);
    while (i > 0 && t_widthn(FNT_SANS, t2, i) > maxw) i--;
    w2 = t_widthn(FNT_SANS, t2, i);
    lw = w1 > w2 ? w1 : w2;
    if (sel) g_fill(cx - lw / 2 - 2, y, lw + 4, 2 * h + 1, SYSC(SC_HIGHLIGHT));
    g_textn(cx - w1 / 2, y, t, n, FNT_SANS, tc);
    g_textn(cx - w2 / 2, y + h, t2, i, FNT_SANS, tc);
}

static void group_paint(WINDOW *w)
{
    PGROUP *g = find_group(w);
    int i, x, y, act;
    IMAGE *ic;
    if (!g) return;
    act = (pm == active && pm->mdiact == w);
    for (i = 0; i < g->n; i++) {
        item_pos(w, i, &x, &y);
        if (!g_visible(x, y, cfg_icon_spacing, CELL_H)) continue;
        ic = icon_get(g->it[i].icon);
        if (ic) {
            if (dg_on && dg_moved && grp[dg_group] == g && dg_item == i) g_imagegray(ic, x + (cfg_icon_spacing - 32) / 2, y + 4);
            else g_image(ic, x + (cfg_icon_spacing - 32) / 2, y + 4);
        }
        paint_label2(x + cfg_icon_spacing / 2, y + 39, g->it[i].title, act && i == g->sel, cfg_icon_spacing - 4);
    }
}

static void inval_item(WINDOW *w, int i)
{
    int x, y;
    if (i < 0) return;
    item_pos(w, i, &x, &y);
    wm_invalrect(w, x, y, cfg_icon_spacing, CELL_H);
}

static void ensure_visible(WINDOW *w, int i)
{
    int row = i / cols_of(w), vis = wm_ch(w) / CELL_H;
    if (vis < 1) vis = 1;
    if (row < w->vs.pos) { w->vs.pos = row; wm_invalidate(w); }
    else if (row >= w->vs.pos + vis) { w->vs.pos = row - vis + 1; wm_invalidate(w); }
    update_scroll(w);
}

static WINDOW *open_group(PGROUP *g)
{
    RECT cl;
    WINDOW *w;
    wm_client(pm, &cl);
    w = wm_create(g->name, g->r.l, g->r.t, g->r.r - g->r.l, g->r.b - g->r.t,
                  WS_OVERLAPPED, group_proc, NULL, pm);
    if (!w) return NULL;
    g->w = w;
    w->icon = icon_get("GROUP");
    update_scroll(w);
    if (g->state == WST_MIN) wm_minimize(w);
    else if (g->state == WST_MAX) wm_maximize(w);
    return w;
}

/* ------------------------------------------------------------ launching */
static void launch(PGROUP *g, int i)
{
    WINDOW *w;
    if (!g || i < 0 || i >= g->n) return;
    w = app_run(g->it[i].cmd, g->it[i].dir[0] ? g->it[i].dir : NULL);
    if (w && opt_minuse && pm && wm_isvalid(pm)) wm_minimize(pm);
}

/* ------------------------------------------------------------ dialogs */
typedef struct { char title[40], cmd[80], dir[64], icon[9]; } PROPS;

static int icon_names(char names[][9], int max)
{
    struct ffblk ff;
    char spec[96];
    int n = 0, d;
    path_join(spec, g_home, "ICONS\\*.BMP");
    d = findfirst(spec, &ff, 0);
    while (!d && n < max) {
        char *dot;
        str_ncpy(names[n], ff.ff_name, 9);
        dot = strchr(names[n], '.');
        if (dot) *dot = 0;
        n++;
        d = findnext(&ff);
    }
    return n;
}

typedef struct { char (*names)[9]; int n, sel, top; char *out; } ICD;

static long icd_proc(WINDOW *w, int msg, int a, long b)
{
    ICD *d = (ICD *)w->data;
    int i, x;
    switch (msg) {
    case WM_PAINT:
        g_text(12, 10, "Current Icon:", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_rect(12, 32, 300, 48, SYSC(SC_WINDOWFRAME));
        for (i = 0; i < 7 && d->top + i < d->n; i++) {
            x = 18 + i * 42;
            if (d->top + i == d->sel) g_fill(x - 3, 35, 38, 42, SYSC(SC_HIGHLIGHT));
            g_image(icon_get(d->names[d->top + i]), x, 40);
        }
        if (d->sel >= 0 && d->sel < d->n) g_text(12, 86, d->names[d->sel], FNT_SANS, SYSC(SC_WINDOWTEXT));
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        if (b >= 32 && b < 80 && a >= 14 && a < 310) {
            i = d->top + (a - 15) / 42;
            if (i < d->n) { d->sel = i; wm_invalidate(w); }
            if (msg == WM_LBUTTONDBLCLK) wm_send(w, WM_COMMAND, IDOK, CN_CLICKED);
            return 1;
        }
        return 1;
    case WM_COMMAND:
        if (a == 10 && d->top > 0) { d->top -= 7; if (d->top < 0) d->top = 0; wm_invalidate(w); return 1; }
        if (a == 11 && d->top + 7 < d->n) { d->top += 7; wm_invalidate(w); return 1; }
        if (a == IDOK && b == CN_CLICKED) { if (d->sel >= 0) strcpy(d->out, d->names[d->sel]); dlg_end(w, IDOK); return 1; }
        break;
    case WM_KEY:
        if (a == K_LEFT && d->sel > 0) d->sel--;
        else if (a == K_RIGHT && d->sel < d->n - 1) d->sel++;
        else return 0;
        if (d->sel < d->top) d->top = (d->sel / 7) * 7;
        if (d->sel >= d->top + 7) d->top = (d->sel / 7) * 7;
        wm_invalidate(w);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void change_icon(WINDOW *owner, char *icon)
{
    ICD d;
    WINDOW *dl;
    int i;
    char (*names)[9] = (char (*)[9])malloc(64 * 9);
    if (!names) return;
    d.names = names;
    d.n = icon_names(names, 64);
    d.sel = 0; d.top = 0; d.out = icon;
    for (i = 0; i < d.n; i++) if (!str_icmp(names[i], icon)) d.sel = i;
    d.top = (d.sel / 7) * 7;
    dl = dlg_create(owner, "Change Icon", 410, 112, icd_proc, &d);
    if (dl) {
        ctl_add(dl, CT_BUTTON, IDOK, 322, 10, 76, 26, "OK", CF_DEFAULT);
        ctl_add(dl, CT_BUTTON, IDCANCEL, 322, 42, 76, 26, "Cancel", 0);
        ctl_add(dl, CT_BUTTON, 10, 210, 84, 48, 22, "<<", 0);
        ctl_add(dl, CT_BUTTON, 11, 262, 84, 48, 22, ">>", 0);
        dlg_run(dl);
    }
    free(names);
}

static long props_proc(WINDOW *w, int msg, int a, long b)
{
    PROPS *p = (PROPS *)w->data;
    char path[96];
    switch (msg) {
    case WM_PAINT:
        g_image(icon_get(p->icon), 120, 116);
        return 1;
    case WM_COMMAND:
        if (b != CN_CLICKED) break;
        if (a == IDOK) {
            str_ncpy(p->title, ctl_gettext(w, 10), 40);
            str_ncpy(p->cmd, ctl_gettext(w, 11), 80);
            str_ncpy(p->dir, ctl_gettext(w, 12), 64);
            if (!p->cmd[0]) { msgbox(w, "Please enter a command line.", "Program Item Properties", MB_OK | MB_ICONEXCLAM); return 1; }
            if (!p->title[0]) {
                char *d;
                str_ncpy(p->title, path_file(p->cmd), 40);
                d = strchr(p->title, '.');
                if (d) *d = 0;
            }
            dlg_end(w, IDOK);
            return 1;
        }
        if (a == 20) {
            path[0] = 0;
            if (filedlg(w, "Browse", path, "Programs|*.EXE|All Files (*.*)|*.*", 0) == IDOK) {
                APPDEF *ad;
                ctl_settext(w, 11, path);
                ad = app_find(path);
                if (ad) { str_ncpy(p->icon, ad->icon, 9); wm_invalidate(w); }
            }
            return 1;
        }
        if (a == 21) { change_icon(w, p->icon); wm_invalidate(w); return 1; }
        break;
    }
    return dlg_defproc(w, msg, a, b);
}

static int props_dlg(PROPS *p, const char *caption)
{
    WINDOW *d = dlg_create(pm, caption, 420, 160, props_proc, p);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_LABEL, 0, 12, 14, 120, 18, "&Description:", 0);
    ctl_add(d, CT_EDIT, 10, 140, 10, 180, 24, p->title, 0);
    ctl_add(d, CT_LABEL, 0, 12, 46, 120, 18, "&Command Line:", 0);
    ctl_add(d, CT_EDIT, 11, 140, 42, 180, 24, p->cmd, 0);
    ctl_add(d, CT_LABEL, 0, 12, 78, 128, 18, "&Working Directory:", 0);
    ctl_add(d, CT_EDIT, 12, 140, 74, 180, 24, p->dir, 0);
    ctl_add(d, CT_BUTTON, IDOK, 332, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 332, 42, 76, 26, "Cancel", 0);
    ctl_add(d, CT_BUTTON, 20, 332, 74, 76, 26, "&Browse...", 0);
    ctl_add(d, CT_BUTTON, 21, 332, 106, 76, 26, "Change &Icon...", 0);
    ctl_focus(d, ctl_find(d, 10));
    return dlg_run(d);
}

static PGROUP *cur_group(void)
{
    WINDOW *c = pm ? pm->mdiact : NULL;
    if (!c || c->dead) return NULL;
    return find_group(c);
}

/* dialog proc that remembers the value of control 10 in w->user when OK is pressed */
static long val_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        w->user = ctl_getvalue(w, 10);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void cmd_new(void)
{
    WINDOW *d;
    int r, isgroup;
    PGROUP *g;
    PROPS p;
    char name[40];
    d = dlg_create(pm, "New Program Object", 300, 110, val_proc, NULL);
    if (!d) return;
    ctl_add(d, CT_GROUP, 0, 12, 8, 190, 86, "New", 0);
    ctl_add(d, CT_RADIO, 10, 24, 30, 170, 22, "Program &Group", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 11, 24, 58, 170, 22, "Program &Item", 0);
    ctl_add(d, CT_BUTTON, IDOK, 214, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 214, 44, 76, 26, "Cancel", 0);
    g = cur_group();
    ctl_setvalue(d, g ? 11 : 10, 1);
    d->hold++;
    r = dlg_run(d);
    isgroup = (int)d->user;
    d->hold--;
    if (r != IDOK) return;
    if (isgroup) {
        name[0] = 0;
        if (inputbox(pm, "Program Group Properties", "&Description:", name, 40) != IDOK || !name[0]) return;
        g = new_group(name);
        if (!g) { msgbox(pm, "Cannot create any more groups.", "App Manager", MB_OK | MB_ICONEXCLAM); return; }
        r_set(&g->r, 10 + ngrp * 16, 10 + ngrp * 16, 420, 190);
        g->state = WST_NORMAL;
        open_group(g);
        return;
    }
    if (!g) { msgbox(pm, "Select a program group first.", "App Manager", MB_OK | MB_ICONINFO); return; }
    memset(&p, 0, sizeof(p));
    strcpy(p.icon, "APP");
    if (props_dlg(&p, "Program Item Properties") != IDOK) return;
    {
        APPDEF *ad = app_find(p.cmd);
        char ext[8];
        path_ext(ext, p.cmd);
        if (!strcmp(p.icon, "APP")) {
            if (ad) str_ncpy(p.icon, ad->icon, 9);
            else if (!strcmp(ext, "COM") || !strcmp(ext, "BAT") || !strcmp(ext, "EXE")) strcpy(p.icon, "DOSAPP");
        }
    }
    g->sel = add_item(g, p.title, p.cmd, p.icon, p.dir, -1);
    if (g->w) { update_scroll(g->w); wm_invalidate(g->w); }
}

static void cmd_props(void)
{
    PGROUP *g = cur_group();
    PROPS p;
    char name[40];
    if (!g) return;
    if (g->sel < 0 || g->sel >= g->n || (g->w && g->w->state == WST_MIN)) {
        str_ncpy(name, g->name, 40);
        if (inputbox(pm, "Program Group Properties", "&Description:", name, 40) == IDOK && name[0]) {
            str_ncpy(g->name, name, 40);
            if (g->w) wm_settitle(g->w, name);
        }
        return;
    }
    strcpy(p.title, g->it[g->sel].title);
    strcpy(p.cmd, g->it[g->sel].cmd);
    strcpy(p.dir, g->it[g->sel].dir);
    strcpy(p.icon, g->it[g->sel].icon);
    if (props_dlg(&p, "Program Item Properties") != IDOK) return;
    g = cur_group();
    if (!g || g->sel < 0 || g->sel >= g->n) return;
    strcpy(g->it[g->sel].title, p.title);
    strcpy(g->it[g->sel].cmd, p.cmd);
    strcpy(g->it[g->sel].dir, p.dir);
    strcpy(g->it[g->sel].icon, p.icon);
    if (g->w) wm_invalidate(g->w);
}

static void cmd_delete(void)
{
    PGROUP *g = cur_group();
    char m[100];
    int i;
    if (!g) return;
    if (g->w && g->w->state != WST_MIN && g->sel >= 0 && g->sel < g->n) {
        sprintf(m, "Are you sure you want to delete the item '%s'?", g->it[g->sel].title);
        if (msgbox(pm, m, "Delete", MB_YESNO | MB_ICONEXCLAM) != IDYES) return;
        del_item(g, g->sel);
        update_scroll(g->w);
        wm_invalidate(g->w);
        return;
    }
    sprintf(m, "Are you sure you want to delete the group '%s'?", g->name);
    if (msgbox(pm, m, "Delete", MB_YESNO | MB_ICONEXCLAM) != IDYES) return;
    i = group_index(g);
    if (g->w) { WINDOW *w = g->w; g->w = NULL; wm_destroy(w); }
    if (g->it) free(g->it);
    free(g);
    for (; i < ngrp - 1; i++) grp[i] = grp[i + 1];
    ngrp--;
}

static void cmd_movecopy(int copy)
{
    PGROUP *g = cur_group(), *t;
    WINDOW *d;
    int i, r, sel;
    char m[80];
    if (!g || g->sel < 0 || g->sel >= g->n) return;
    d = dlg_create(pm, copy ? "Copy Program Item" : "Move Program Item", 330, 110, val_proc, NULL);
    if (!d) return;
    sprintf(m, "%s Program Item: %s", copy ? "Copy" : "Move", g->it[g->sel].title);
    ctl_add(d, CT_LABEL, 0, 12, 10, 300, 18, m, 0);
    ctl_add(d, CT_LABEL, 0, 12, 36, 80, 18, "&To Group:", 0);
    ctl_add(d, CT_COMBO, 10, 96, 32, 140, 24, "", 0);
    ctl_add(d, CT_BUTTON, IDOK, 246, 32, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 246, 66, 76, 26, "Cancel", 0);
    for (i = 0; i < ngrp; i++) list_add(d, 10, grp[i]->name, NULL, i);
    ctl_setvalue(d, 10, 0);
    d->hold++;
    r = dlg_run(d);
    sel = (int)d->user;
    d->hold--;
    if (r != IDOK || sel < 0 || sel >= ngrp) return;
    g = cur_group();
    if (!g || g->sel < 0 || g->sel >= g->n) return;
    t = grp[sel];
    if (t == g && !copy) return;
    {
        PITEM it = g->it[g->sel];
        add_item(t, it.title, it.cmd, it.icon, it.dir, -1);
        if (!copy) del_item(g, g->sel);
    }
    if (g->w) { update_scroll(g->w); wm_invalidate(g->w); }
    if (t->w) { update_scroll(t->w); wm_invalidate(t->w); }
}

static long run_proc(WINDOW *w, int msg, int a, long b)
{
    char path[96];
    if (msg == WM_COMMAND && b == CN_CLICKED) {
        if (a == IDOK) {
            char cmd[100];
            int mn = ctl_getvalue(w, 11);
            WINDOW *nw;
            str_ncpy(cmd, ctl_gettext(w, 10), 100);
            if (!cmd[0]) return 1;
            dlg_end(w, IDOK);
            nw = app_run(cmd, NULL);
            if (nw && mn && wm_isvalid(nw)) wm_minimize(nw);
            return 1;
        }
        if (a == 20) {
            path[0] = 0;
            if (filedlg(w, "Browse", path, "Programs|*.EXE|*.COM|*.COM|*.BAT|*.BAT|All Files (*.*)|*.*", 0) == IDOK)
                ctl_settext(w, 10, path);
            return 1;
        }
    }
    return dlg_defproc(w, msg, a, b);
}

static void cmd_run(void)
{
    WINDOW *d = dlg_create(pm, "Run", 360, 104, run_proc, NULL);
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 12, 10, 200, 18, "&Command Line:", 0);
    ctl_add(d, CT_EDIT, 10, 12, 30, 250, 24, "", 0);
    ctl_add(d, CT_CHECK, 11, 12, 64, 200, 20, "Run &Minimized", 0);
    ctl_add(d, CT_BUTTON, IDOK, 274, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 274, 42, 76, 26, "Cancel", 0);
    ctl_add(d, CT_BUTTON, 20, 274, 74, 76, 26, "&Browse...", 0);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
}

/* ------------------------------------------------------------ drag & drop */
static void dg_paint(void *ctx)
{
    PGROUP *g;
    (void)ctx;
    if (dg_group < 0 || dg_group >= ngrp) return;
    g = grp[dg_group];
    if (dg_item < 0 || dg_item >= g->n) return;
    g_image(icon_get(g->it[dg_item].icon), dg_r.l, dg_r.t);
}

static void drop_item(int sx, int sy)
{
    WINDOW *c;
    PGROUP *src = grp[dg_group], *t = NULL;
    RECT cl;
    int idx = -1, i, copy = (kb_shift & KS_CTRL) != 0;
    if (!pm) return;
    for (c = pm->last; c; c = c->prev) {
        if (c->dead) continue;
        if (c->state != WST_MIN && r_in(&c->r, sx, sy)) { t = find_group(c); break; }
        if (c->state == WST_MIN && sx >= c->iconx - 16 && sx < c->iconx + 48 && sy >= c->icony && sy < c->icony + 50) { t = find_group(c); break; }
    }
    if (!t) return;
    if (t == src && !copy) {
        wm_client(t->w, &cl);
        i = item_at(t->w, sx - cl.l, sy - cl.t);
        if (i < 0) {
            int cx = (sx - cl.l) / cfg_icon_spacing, cy = (sy - cl.t) / CELL_H + t->w->vs.pos;
            i = cy * cols_of(t->w) + cx;
            if (i >= t->n) i = t->n - 1;
        }
        if (i == dg_item || i < 0) return;
        {
            PITEM it = src->it[dg_item];
            del_item(src, dg_item);
            add_item(src, it.title, it.cmd, it.icon, it.dir, i);
            src->sel = i;
        }
        wm_invalidate(t->w);
        return;
    }
    {
        PITEM it = src->it[dg_item];
        idx = add_item(t, it.title, it.cmd, it.icon, it.dir, -1);
        if (!copy) del_item(src, dg_item);
        if (idx >= 0) t->sel = idx;
    }
    if (src->w) { update_scroll(src->w); wm_invalidate(src->w); }
    if (t->w) { update_scroll(t->w); wm_invalidate(t->w); }
}

/* ------------------------------------------------------------ group window */
static void group_key(WINDOW *w, int key)
{
    PGROUP *g = find_group(w);
    int s, c;
    if (!g || !g->n) return;
    s = g->sel; c = cols_of(w);
    switch (key) {
    case K_LEFT: s--; break;
    case K_RIGHT: s++; break;
    case K_UP: s -= c; break;
    case K_DOWN: s += c; break;
    case K_HOME: s = 0; break;
    case K_END: s = g->n - 1; break;
    case K_ENTER: launch(g, g->sel); return;
    default:
        if (key > ' ' && key < 127) {
            int k;
            for (k = 1; k <= g->n; k++) {
                int j = (g->sel + k) % g->n;
                if ((g->it[j].title[0] & 0xDF) == (key & 0xDF)) { s = j; break; }
            }
            break;
        }
        return;
    }
    if (s < 0) s = 0;
    if (s >= g->n) s = g->n - 1;
    if (s != g->sel) { inval_item(w, g->sel); g->sel = s; ensure_visible(w, s); inval_item(w, s); }
}

static long group_proc(WINDOW *w, int msg, int a, long b)
{
    PGROUP *g = find_group(w);
    int i;
    switch (msg) {
    case WM_PAINT:
        group_paint(w);
        return 1;
    case WM_PAINTICON:
        g_image(icon_get("GROUP"), 0, 0);
        return 1;
    case WM_SIZE:
        if (a > 0) { update_scroll(w); wm_invalidate(w); }
        return 0;
    case WM_VSCROLL:
        i = sb_newpos(&w->vs, a, b);
        if (i != w->vs.pos || a == SB_THUMBTRACK) { w->vs.pos = i; wm_invalidate(w); }
        return 1;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (!g) return 1;
        i = item_at(w, a, (int)b);
        if (i >= 0 && i != g->sel) { inval_item(w, g->sel); g->sel = i; inval_item(w, i); }
        if (i >= 0 && msg == WM_LBUTTONDBLCLK) { launch(g, i); return 1; }
        if (i >= 0) {
            RECT cl;
            wm_client(w, &cl);
            dg_on = 1; dg_moved = 0; dg_group = group_index(g); dg_item = i;
            dg_sx = cl.l + a; dg_sy = cl.t + (int)b;
        }
        return 1;
    case WM_MOUSEMOVE:
        if (dg_on && (ms_b & 1)) {
            RECT cl;
            int sx, sy;
            wm_client(w, &cl);
            sx = cl.l + a; sy = cl.t + (int)b;
            if (!dg_moved && abs(sx - dg_sx) + abs(sy - dg_sy) > 4) { dg_moved = 1; wm_invalidate(w); }
            if (dg_moved) {
                r_set(&dg_r, sx - 16, sy - 16, 32, 32);
                wm_overlay(&dg_r, dg_paint, &dg_r);
            }
        }
        return 1;
    case WM_LBUTTONUP:
        if (dg_on) {
            RECT cl;
            int moved = dg_moved;
            wm_client(w, &cl);
            wm_overlay(NULL, NULL, &dg_r);
            dg_on = 0;
            wm_invalidate(w);
            if (moved) drop_item(cl.l + a, cl.t + (int)b);
        }
        return 1;
    case WM_KEY:
        group_key(w, a);
        return 1;
    case WM_ACTIVATE:
    case WM_MDIACTIVATE:
        wm_invalidate(w);
        return 0;
    case WM_CLOSE:
        wm_minimize(w);
        return 1;
    case WM_DESTROY:
        if (g) g->w = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

/* ------------------------------------------------------------ main window */
static void init_winmenu(void)
{
    int i, n = 3;
    m_win[n].text = "-"; m_win[n].id = 0; m_win[n].flags = 0; m_win[n].sub = NULL; n++;
    for (i = 0; i < ngrp && n < MAXGROUPS + 4; i++) {
        sprintf(winlbl[i], "&%d %s", (i + 1) % 10, grp[i]->name);
        m_win[n].text = winlbl[i];
        m_win[n].id = CM_WIN0 + i;
        m_win[n].flags = (pm && grp[i]->w && pm->mdiact == grp[i]->w) ? MF_CHECKED : 0;
        m_win[n].sub = NULL;
        n++;
    }
    m_win[n].text = NULL;
}

static long pm_proc(WINDOW *w, int msg, int a, long b)
{
    PGROUP *g;
    int i;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->bg = BG_WORK;
        return 0;
    case WM_INITMENU:
        menu_check(m_bar, CM_AUTO, opt_auto);
        menu_check(m_bar, CM_MINUSE, opt_minuse);
        menu_check(m_bar, CM_SAVE, opt_save);
        g = cur_group();
        {
            int noitem = !g || !g->w || g->w->state == WST_MIN || g->sel < 0 || g->sel >= g->n;
            menu_gray(m_bar, CM_OPEN, noitem);
            menu_gray(m_bar, CM_MOVE, noitem);
            menu_gray(m_bar, CM_COPY, noitem);
            menu_gray(m_bar, CM_DELETE, !g);
            menu_gray(m_bar, CM_PROPS, !g);
        }
        init_winmenu();
        return 0;
    case WM_COMMAND:
        g = cur_group();
        switch (a) {
        case CM_NEW: cmd_new(); return 1;
        case CM_OPEN:
            if (g && g->w && g->w->state == WST_MIN) wm_restore(g->w);
            else if (g) launch(g, g->sel);
            return 1;
        case CM_MOVE: cmd_movecopy(0); return 1;
        case CM_COPY: cmd_movecopy(1); return 1;
        case CM_DELETE: cmd_delete(); return 1;
        case CM_PROPS: cmd_props(); return 1;
        case CM_RUN: cmd_run(); return 1;
        case CM_EXIT: shell_exit(1); return 1;
        case CM_AUTO: opt_auto = !opt_auto; return 1;
        case CM_MINUSE: opt_minuse = !opt_minuse; return 1;
        case CM_SAVE: opt_save = !opt_save; return 1;
        case CM_CASCADE: wm_cascade(w); return 1;
        case CM_TILE: wm_tile(w, 1); return 1;
        case CM_ARRANGE:
            if (g && g->w && g->w->state != WST_MIN) { g->w->vs.pos = 0; update_scroll(g->w); wm_invalidate(g->w); }
            else wm_arrange_icons(w);
            return 1;
        case CM_HELPIDX:
            app_run("NOTEPAD.EXE C:\\WRLD\\README.TXT", NULL);
            return 1;
        case CM_ABOUT:
            aboutbox(w, "App Manager", "The App Manager starts your programs and games. Double-click an icon to run it; drag icons between groups to organise them.", w->icon);
            return 1;
        }
        if (a >= CM_WIN0 && a < CM_WIN0 + ngrp) {
            g = grp[a - CM_WIN0];
            if (!g->w) open_group(g);
            if (g->w) { if (g->w->state == WST_MIN) wm_restore(g->w); wm_activate(g->w); }
            return 1;
        }
        return 0;
    case WM_KEY:
        if (a == K_F5 && (b & KS_SHIFT)) { wm_cascade(w); return 1; }
        if (a == K_F4 && (b & KS_SHIFT)) { wm_tile(w, 1); return 1; }
        if (a == K_F7) { cmd_movecopy(0); return 1; }
        if (a == K_F8) { cmd_movecopy(1); return 1; }
        if (a == K_DEL) { cmd_delete(); return 1; }
        if (a == K_EXT + 0x1C) { cmd_props(); return 1; }
        if (w->mdiact && !w->mdiact->dead) {
            if (w->mdiact->state == WST_MIN && a == K_ENTER) { wm_restore(w->mdiact); return 1; }
            wm_send(w->mdiact, WM_KEY, a, b);
        }
        return 1;
    case WM_PAINTICON:
        g_image(w->icon, 0, 0);
        return 1;
    case WM_CLOSE:
        shell_exit(1);
        return 1;
    case WM_QUERYEND:
        return 1;
    case WM_DESTROY:
        if (opt_save) save_groups();
        else if (pini) {
            ini_setint(pini, "Settings", "SaveSettings", opt_save);
            ini_save(pini);
        }
        for (i = 0; i < ngrp; i++) { if (grp[i]->it) free(grp[i]->it); free(grp[i]); }
        ngrp = 0;
        if (pini) { ini_close(pini); pini = NULL; }
        pm = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *progman_main(const char *args)
{
    int x = 40, y = 24, ww = 540, hh = 380, st = 0, i;
    const char *v;
    WINDOW *first = NULL;
    (void)args;
    if (pm) { wm_activate(pm); return pm; }
    load_groups();
    v = ini_get(pini, "Settings", "Window", NULL);
    if (v) sscanf(v, "%d %d %d %d %d", &x, &y, &ww, &hh, &st);
    pm = wm_create("App Manager", x, y, ww, hh, WS_OVERLAPPED | WS_MDIPARENT, pm_proc, NULL, NULL);
    if (!pm) return NULL;
    pm->icon = icon_get("PROGMAN");
    strcpy(pm->app, "PROGMAN");
    pm->minw = 200;
    for (i = 0; i < ngrp; i++) {
        WINDOW *gw = open_group(grp[i]);
        if (gw && grp[i]->state != WST_MIN && !first) first = gw;
    }
    if (first) wm_activate(first);
    if (st == WST_MAX) wm_maximize(pm);
    wm_activate(pm);
    return pm;
}

WINDOW *progman_window(void) { return pm; }

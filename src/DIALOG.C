/* DIALOG.C - modal dialogs: message box, input box, common file dialog, font, colour, about */
#include "wrld.h"
#include <dir.h>
#include <ctype.h>

/* ------------------------------------------------------------ framework */
WINDOW *dlg_create(WINDOW *owner, const char *title, int cw, int ch, WNDPROC proc, void *data)
{
    WINDOW *d;
    RECT a;
    int w = cw + 2 * M_DLGFRAME, h = ch + 2 * M_DLGFRAME + M_CAPTION, x, y;
    if (owner && owner->dead) owner = NULL;
    while (owner && owner->parent && owner->parent != desk) owner = owner->parent;
    if (owner && owner->state != WST_MIN) a = owner->r; else r_set(&a, 0, 0, SCR_W, SCR_H);
    x = a.l + (a.r - a.l - w) / 2;
    y = a.t + (a.b - a.t - h) / 3;
    if (x + w > SCR_W) x = SCR_W - w;
    if (y + h > SCR_H) y = SCR_H - h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    d = wm_create(title, x, y, w, h, WS_DLGSTD, proc, data, NULL);
    if (!d) return NULL;
    d->bg = BG_WINDOW;
    d->owner = owner;
    if (owner) { d->modal = 1; owner->disabled++; }
    if (owner) d->icon = owner->icon;
    wm_activate(d);
    return d;
}

int dlg_run(WINDOW *d)
{
    int r;
    if (!d) return IDCANCEL;
    d->hold++;
    while (!d->dead && !wm_quit) wm_pump();
    r = d->result;
    d->hold--;
    if (!d->dead) { wm_destroy(d); r = IDCANCEL; }
    return r;
}

void dlg_end(WINDOW *d, int result)
{
    if (!d || d->dead) return;
    d->result = result;
    wm_destroy(d);
}

long dlg_defproc(WINDOW *w, int msg, int a, long b)
{
    switch (msg) {
    case WM_COMMAND:
        if (a == IDCANCEL && (b == CN_CLICKED)) { dlg_end(w, IDCANCEL); return 1; }
        if (a == IDOK && b == CN_CLICKED) { dlg_end(w, IDOK); return 1; }
        return 0;
    case WM_CLOSE:
        dlg_end(w, IDCANCEL);
        return 1;
    }
    return wm_defproc(w, msg, a, b);
}

static void measure(const char *s, int font, int maxw, int *ow, int *oh)
{
    int w = 0, h = t_height(font), n, last, lw, lines = 0, best = 0;
    const char *p;
    while (*s) {
        n = 0; last = -1; lw = 0;
        p = s;
        while (p[n] && p[n] != '\n') {
            int cw = t_charw(font, (unsigned char)p[n]);
            if (lw + cw > maxw && n > 0) break;
            if (p[n] == ' ') last = n;
            lw += cw;
            n++;
        }
        if (p[n] && p[n] != '\n' && last > 0) n = last;
        lw = t_widthn(font, s, n);
        if (lw > best) best = lw;
        lines++;
        s += n;
        if (*s == '\n' || *s == ' ') s++;
    }
    w = best;
    *ow = w;
    *oh = (lines ? lines : 1) * h;
}

/* ------------------------------------------------------------ message box */
typedef struct { const char *text; int flags; IMAGE *icon; int tx, tw, th; } MB;

static long mb_proc(WINDOW *w, int msg, int a, long b)
{
    MB *m = (MB *)w->data;
    switch (msg) {
    case WM_PAINT:
        if (m->icon) g_image(m->icon, 18, 18);
        g_textwrap(m->tx, 18 + (m->th < 32 ? (32 - m->th) / 2 : 0), m->tw + 4, m->text, FNT_SYSTEM, SYSC(SC_WINDOWTEXT), 1);
        return 1;
    case WM_COMMAND:
        if (b == CN_CLICKED || b == CN_DBLCLK) {
            if (a == IDCANCEL) {
                int t = m->flags & 15;
                if (t == MB_YESNO) return 1;
                if (t == MB_OK) a = IDOK;
            }
            if (a == IDOK || a == IDCANCEL || a == IDYES || a == IDNO || a == IDRETRY) dlg_end(w, a);
        }
        return 1;
    case WM_CLOSE:
        {
            int t = m->flags & 15;
            if (t == MB_YESNO) return 1;
            dlg_end(w, t == MB_OK ? IDOK : IDCANCEL);
        }
        return 1;
    }
    return wm_defproc(w, msg, a, b);
}

int msgbox(WINDOW *owner, const char *text, const char *title, int flags)
{
    MB m;
    WINDOW *d;
    int ids[3], n = 0, i, cw, ch, bw = 76, bh = 26, gap = 12, x, by, t = flags & 15, ic = flags & 0xF0;
    static const char *lbl[8] = {"", "OK", "Cancel", "Abort", "&Retry", "&Ignore", "&Yes", "&No"};
    m.text = text; m.flags = flags;
    m.icon = NULL;
    if (ic == MB_ICONSTOP) m.icon = icon_get("STOP");
    else if (ic == MB_ICONQUESTION) m.icon = icon_get("QUESTION");
    else if (ic == MB_ICONEXCLAM) m.icon = icon_get("EXCLAM");
    else if (ic == MB_ICONINFO) m.icon = icon_get("INFO");
    if (ic == MB_ICONSTOP || ic == MB_ICONEXCLAM) wm_beep();
    switch (t) {
    case MB_OKCANCEL: ids[0] = IDOK; ids[1] = IDCANCEL; n = 2; break;
    case MB_YESNO: ids[0] = IDYES; ids[1] = IDNO; n = 2; break;
    case MB_YESNOCANCEL: ids[0] = IDYES; ids[1] = IDNO; ids[2] = IDCANCEL; n = 3; break;
    case MB_RETRYCANCEL: ids[0] = IDRETRY; ids[1] = IDCANCEL; n = 2; break;
    default: ids[0] = IDOK; n = 1;
    }
    measure(text, FNT_SYSTEM, 380, &m.tw, &m.th);
    m.tx = m.icon ? 70 : 18;
    cw = m.tx + m.tw + 22;
    if (cw < n * (bw + gap) + 40) cw = n * (bw + gap) + 40;
    if (cw < 180) cw = 180;
    ch = (m.th > 32 ? m.th : 32) + 18 + 20 + bh + 14;
    d = dlg_create(owner ? owner : active, title ? title : "WRLDi486", cw, ch, mb_proc, &m);
    if (!d) return IDCANCEL;
    by = ch - bh - 14;
    x = (cw - (n * bw + (n - 1) * gap)) / 2;
    for (i = 0; i < n; i++) {
        CONTROL *c = ctl_add(d, CT_BUTTON, ids[i], x + i * (bw + gap), by, bw, bh, lbl[ids[i]], i == 0 ? CF_DEFAULT : 0);
        if (i == 0) d->focus = c;
    }
    return dlg_run(d);
}

/* ------------------------------------------------------------ input box */
typedef struct { const char *prompt; char *buf; int max; } IB;

static long ib_proc(WINDOW *w, int msg, int a, long b)
{
    IB *ib = (IB *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        str_ncpy(ib->buf, ctl_gettext(w, 10), ib->max);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

int inputbox(WINDOW *owner, const char *title, const char *prompt, char *buf, int max)
{
    IB ib;
    WINDOW *d;
    CONTROL *e;
    ib.prompt = prompt; ib.buf = buf; ib.max = max;
    d = dlg_create(owner ? owner : active, title, 360, 104, ib_proc, &ib);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_LABEL, 0, 12, 12, 250, 18, prompt, 0);
    e = ctl_add(d, CT_EDIT, 10, 12, 34, 250, 24, buf, 0);
    if (e && max - 1 > e->textmax) {
        char *nt = (char *)malloc(max);
        if (nt) { strcpy(nt, e->text); free(e->text); e->text = nt; e->textmax = max - 1; }
    }
    ctl_add(d, CT_BUTTON, IDOK, 272, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 272, 46, 76, 26, "Cancel", 0);
    ctl_focus(d, e);
    return dlg_run(d);
}

/* ------------------------------------------------------------ file dialog */
#define FD_NAME 10
#define FD_FILES 11
#define FD_DIRLBL 12
#define FD_DIRS 13
#define FD_TYPE 14
#define FD_DRIVE 15

typedef struct {
    char *path;
    int save;
    char dir[80];
    char pat[16];
    char filt[8][2][32];
    int nfilt;
} FD;

static int drive_ok(int d)
{
    union REGS r;
    int fl;
    if (d < 2) {
        int86(0x11, &r, &r);
        if (!(r.x.ax & 1)) return 0;
        fl = ((r.x.ax >> 6) & 3) + 1;
        return d < fl;
    }
    r.h.ah = 0x36; r.h.dl = d + 1;
    int86(0x21, &r, &r);
    return r.x.ax != 0xFFFF;
}

static void fd_fill(WINDOW *w, FD *fd)
{
    struct ffblk ff;
    char spec[96], part[80];
    int done, depth = 0, i, n;
    char *p;
    wm_busy(1);
    list_clear(w, FD_FILES);
    path_join(spec, fd->dir, fd->pat);
    done = findfirst(spec, &ff, 0);
    while (!done) {
        char lw[16];
        str_ncpy(lw, ff.ff_name, 16);
        strlwr(lw);
        list_add(w, FD_FILES, lw, NULL, 0);
        done = findnext(&ff);
    }
    list_clear(w, FD_DIRS);
    {
        CONTROL *c = ctl_find(w, FD_DIRS);
        str_ncpy(part, fd->dir, 80);
        sprintf(spec, "%c:\\", tolower(part[0]));
        n = list_add(w, FD_DIRS, spec, sysbmp("FOLDOPEN"), 0);
        if (c && n >= 0) c->items[n].indent = 0;
        p = part + 3;
        while (*p) {
            char name[16];
            i = 0;
            while (*p && *p != '\\' && i < 15) name[i++] = *p++;
            name[i] = 0;
            if (*p == '\\') p++;
            if (!name[0]) break;
            depth++;
            strlwr(name);
            n = list_add(w, FD_DIRS, name, sysbmp("FOLDOPEN"), 1);
            if (c && n >= 0) c->items[n].indent = depth * 8;
        }
        if (c) c->value = c->nitems - 1;
        path_join(spec, fd->dir, "*.*");
        done = findfirst(spec, &ff, FA_DIREC);
        while (!done) {
            if ((ff.ff_attrib & FA_DIREC) && ff.ff_name[0] != '.') {
                char lw[16];
                str_ncpy(lw, ff.ff_name, 16);
                strlwr(lw);
                n = list_add(w, FD_DIRS, lw, sysbmp("FOLDER"), 2);
                if (c && n >= 0) c->items[n].indent = (depth + 1) * 8;
            }
            done = findnext(&ff);
        }
    }
    {
        char lw[80];
        str_ncpy(lw, fd->dir, 80);
        strlwr(lw);
        ctl_settext(w, FD_DIRLBL, lw);
    }
    wm_busy(0);
}

static void fd_chdir(WINDOW *w, FD *fd, int idx)
{
    CONTROL *c = ctl_find(w, FD_DIRS);
    char nd[80];
    int i, kind;
    if (!c || idx < 0 || idx >= c->nitems) return;
    kind = (int)c->items[idx].data;
    if (kind == 2) {
        path_join(nd, fd->dir, c->items[idx].text);
    } else {
        nd[0] = fd->dir[0]; nd[1] = ':'; nd[2] = '\\'; nd[3] = 0;
        for (i = 1; i <= idx; i++) path_join(nd, nd, c->items[i].text);
    }
    str_upper(nd);
    str_ncpy(fd->dir, nd, 80);
    fd_fill(w, fd);
}

static long fd_proc(WINDOW *w, int msg, int a, long b)
{
    FD *fd = (FD *)w->data;
    CONTROL *c;
    char full[96], *t;
    int i;
    if (msg == WM_COMMAND) {
        switch (a) {
        case FD_FILES:
            c = ctl_find(w, FD_FILES);
            if (b == CN_SELCHANGE && c && c->value >= 0) ctl_settext(w, FD_NAME, c->items[c->value].text);
            if (b == CN_DBLCLK) { wm_send(w, WM_COMMAND, IDOK, CN_CLICKED); }
            return 1;
        case FD_DIRS:
            if (b == CN_DBLCLK) { c = ctl_find(w, FD_DIRS); if (c) fd_chdir(w, fd, c->value); }
            return 1;
        case FD_TYPE:
            if (b == CN_SELCHANGE) {
                i = ctl_getvalue(w, FD_TYPE);
                if (i >= 0 && i < fd->nfilt) { str_ncpy(fd->pat, fd->filt[i][1], 16); ctl_settext(w, FD_NAME, fd->pat); fd_fill(w, fd); }
            }
            return 1;
        case FD_DRIVE:
            if (b == CN_SELCHANGE) {
                c = ctl_find(w, FD_DRIVE);
                if (c && c->value >= 0) {
                    int d = (int)c->items[c->value].data;
                    char cwd[80];
                    if (!drive_ok(d)) { msgbox(w, "The drive is not ready.", "File", MB_OK | MB_ICONEXCLAM); return 1; }
                    cwd[0] = 'A' + d; cwd[1] = ':'; cwd[2] = '\\';
                    getcurdir(d + 1, cwd + 3);
                    str_ncpy(fd->dir, cwd, 80);
                    fd_fill(w, fd);
                }
            }
            return 1;
        case IDOK:
            if (b != CN_CLICKED) return 1;
            t = ctl_gettext(w, FD_NAME);
            while (*t == ' ') t++;
            if (!*t) return 1;
            if (strchr(t, '*') || strchr(t, '?')) {
                str_ncpy(fd->pat, path_file(t), 16);
                fd_fill(w, fd);
                return 1;
            }
            if (t[1] == ':' || t[0] == '\\') {
                if (t[0] == '\\') { full[0] = fd->dir[0]; full[1] = ':'; str_ncpy(full + 2, t, 90); }
                else str_ncpy(full, t, 96);
            } else path_join(full, fd->dir, t);
            str_upper(full);
            {
                struct ffblk ff;
                if (!findfirst(full, &ff, FA_DIREC) && (ff.ff_attrib & FA_DIREC)) {
                    str_ncpy(fd->dir, full, 80);
                    ctl_settext(w, FD_NAME, fd->pat);
                    fd_fill(w, fd);
                    return 1;
                }
                if (!strchr(path_file(full), '.') && fd->pat[0] == '*' && fd->pat[1] == '.' && fd->pat[2] != '*') {
                    strcat(full, fd->pat + 1);
                }
                if (!fd->save && findfirst(full, &ff, 0)) {
                    char msg2[140];
                    sprintf(msg2, "%s\nFile not found.\nPlease verify that the correct path and file name are given.", full);
                    msgbox(w, msg2, w->title, MB_OK | MB_ICONEXCLAM);
                    return 1;
                }
                if (fd->save && !findfirst(full, &ff, 0)) {
                    char msg2[140];
                    sprintf(msg2, "%s already exists.\nDo you want to replace it?", full);
                    if (msgbox(w, msg2, w->title, MB_YESNO | MB_ICONEXCLAM) != IDYES) return 1;
                }
            }
            strcpy(fd->path, full);
            dlg_end(w, IDOK);
            return 1;
        }
    }
    return dlg_defproc(w, msg, a, b);
}

int filedlg(WINDOW *owner, const char *title, char *path, const char *filters, int save)
{
    FD fd;
    WINDOW *d;
    const char *p;
    int i, n, dr, cur;
    char cwd[80];
    memset(&fd, 0, sizeof(fd));
    fd.path = path; fd.save = save;
    p = filters ? filters : "All Files (*.*)|*.*";
    while (*p && fd.nfilt < 8) {
        for (i = 0; *p && *p != '|' && i < 31; i++) fd.filt[fd.nfilt][0][i] = *p++;
        if (*p == '|') p++;
        for (i = 0; *p && *p != '|' && i < 31; i++) fd.filt[fd.nfilt][1][i] = *p++;
        if (*p == '|') p++;
        fd.nfilt++;
    }
    str_ncpy(fd.pat, fd.filt[0][1], 16);
    if (path[0] && strchr(path, '\\')) {
        str_ncpy(fd.dir, path, 80);
        *(char *)path_file(fd.dir) = 0;
        n = strlen(fd.dir);
        if (n > 3 && fd.dir[n - 1] == '\\') fd.dir[n - 1] = 0;
    } else {
        cwd[0] = 'A' + getdisk(); cwd[1] = ':'; cwd[2] = '\\';
        getcurdir(0, cwd + 3);
        str_ncpy(fd.dir, cwd, 80);
    }
    str_upper(fd.dir);
    d = dlg_create(owner ? owner : active, title, 424, 252, fd_proc, &fd);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_LABEL, 0, 8, 8, 150, 18, "File &Name:", 0);
    ctl_add(d, CT_EDIT, FD_NAME, 8, 26, 152, 24, path[0] ? path_file(path) : fd.pat, 0);
    ctl_add(d, CT_LIST, FD_FILES, 8, 54, 152, 132, "", CF_SORT);
    ctl_add(d, CT_LABEL, 0, 172, 8, 150, 18, "&Directories:", 0);
    ctl_add(d, CT_LABEL, FD_DIRLBL, 172, 30, 156, 18, "", 0);
    ctl_add(d, CT_LIST, FD_DIRS, 172, 54, 152, 132, "", CF_ICONS);
    ctl_add(d, CT_LABEL, 0, 8, 194, 160, 18, "List Files of &Type:", 0);
    ctl_add(d, CT_COMBO, FD_TYPE, 8, 212, 152, 24, "", 0);
    ctl_add(d, CT_LABEL, 0, 172, 194, 150, 18, "Dri&ves:", 0);
    ctl_add(d, CT_COMBO, FD_DRIVE, 172, 212, 152, 24, "", CF_ICONS);
    ctl_add(d, CT_BUTTON, IDOK, 338, 26, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 338, 58, 76, 26, "Cancel", 0);
    for (i = 0; i < fd.nfilt; i++) list_add(d, FD_TYPE, fd.filt[i][0], NULL, i);
    ctl_setvalue(d, FD_TYPE, 0);
    cur = 0;
    for (dr = 0; dr < 26; dr++) {
        char lbl[8];
        if (dr >= 2 && !drive_ok(dr)) continue;
        if (dr < 2 && !drive_ok(dr)) continue;
        sprintf(lbl, "%c:", 'a' + dr);
        n = list_add(d, FD_DRIVE, lbl, sysbmp(dr < 2 ? "FLOPPY" : "DRIVE"), dr);
        if (dr == fd.dir[0] - 'A') cur = n;
    }
    ctl_setvalue(d, FD_DRIVE, cur);
    fd_fill(d, &fd);
    ctl_focus(d, ctl_find(d, FD_NAME));
    return dlg_run(d);
}

/* ------------------------------------------------------------ font dialog */
typedef struct { int *font; int cur; } FDL;
static const int fsizes[] = {12, 16, 20, 24, 32, 40, 48, 64};

static int fdl_build(WINDOW *w)
{
    int id = ctl_getvalue(w, 10), sz = ctl_getvalue(w, 11), st = 0;
    if (id < 0) id = 0;
    if (ctl_getvalue(w, 12)) st |= FS_BOLD;
    if (ctl_getvalue(w, 13)) st |= FS_ITALIC;
    if (ctl_getvalue(w, 14)) st |= FS_ULINE;
    if (id >= FNT_TRIPLEX) return FONT(id, fsizes[sz < 0 ? 3 : sz], st & ~FS_ITALIC);
    return id | st;
}

static long fdl_proc(WINDOW *w, int msg, int a, long b)
{
    FDL *f = (FDL *)w->data;
    GSTATE gs;
    if (msg == WM_PAINT) {
        int font = fdl_build(w);
        g_rect(216, 150, 200, 74, SYSC(SC_WINDOWFRAME));
        g_save(&gs);
        g_cliprel(217, 151, 198, 72);
        g_text(224, 158, "AaBbYyZz 123", font, SYSC(SC_WINDOWTEXT));
        g_restore(&gs);
        return 1;
    }
    if (msg == WM_COMMAND) {
        if (a == IDOK && b == CN_CLICKED) { *f->font = fdl_build(w); dlg_end(w, IDOK); return 1; }
        if (a >= 10 && a <= 14) {
            int id = ctl_getvalue(w, 10);
            ctl_enable(w, 11, id >= FNT_TRIPLEX);
            wm_invalrect(w, 216, 150, 200, 74);
            return 1;
        }
    }
    return dlg_defproc(w, msg, a, b);
}

int fontdlg(WINDOW *owner, int *font)
{
    FDL f;
    WINDOW *d;
    int i, sz = (*font >> 8) & 0xFF, si = 3;
    char b[8];
    f.font = font;
    d = dlg_create(owner ? owner : active, "Font", 430, 236, fdl_proc, &f);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_LABEL, 0, 12, 8, 120, 18, "&Font:", 0);
    ctl_add(d, CT_LIST, 10, 12, 28, 190, 196, "", 0);
    ctl_add(d, CT_LABEL, 0, 216, 8, 80, 18, "&Size:", 0);
    ctl_add(d, CT_COMBO, 11, 216, 28, 80, 24, "", 0);
    ctl_add(d, CT_GROUP, 0, 216, 60, 110, 84, "Style", 0);
    ctl_add(d, CT_CHECK, 12, 224, 78, 96, 20, "&Bold", 0);
    ctl_add(d, CT_CHECK, 13, 224, 98, 96, 20, "&Italic", 0);
    ctl_add(d, CT_CHECK, 14, 224, 118, 96, 20, "&Underline", 0);
    ctl_add(d, CT_BUTTON, IDOK, 340, 28, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 340, 60, 76, 26, "Cancel", 0);
    for (i = 0; i < FNT_COUNT; i++) list_add(d, 10, font_names[i], NULL, i);
    for (i = 0; i < 8; i++) {
        sprintf(b, "%d", fsizes[i]);
        list_add(d, 11, b, NULL, i);
        if (fsizes[i] == sz) si = i;
    }
    ctl_setvalue(d, 10, *font & 31);
    ctl_setvalue(d, 11, si);
    ctl_setvalue(d, 12, (*font & FS_BOLD) != 0);
    ctl_setvalue(d, 13, (*font & FS_ITALIC) != 0);
    ctl_setvalue(d, 14, (*font & FS_ULINE) != 0);
    ctl_enable(d, 11, (*font & 31) >= FNT_TRIPLEX);
    ctl_focus(d, ctl_find(d, 10));
    return dlg_run(d);
}

/* ------------------------------------------------------------ colour dialog */
typedef struct { int *col; int cur; } CDL;

static long cdl_proc(WINDOW *w, int msg, int a, long b)
{
    CDL *c = (CDL *)w->data;
    int i, x, y;
    switch (msg) {
    case WM_PAINT:
        g_text(12, 8, "&Basic Colors:", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        for (i = 0; i < 16; i++) {
            x = 12 + (i % 8) * 34; y = 32 + (i / 8) * 30;
            if (i == c->cur) g_rect(x - 3, y - 3, 30, 26, SYSC(SC_WINDOWTEXT));
            g_rect(x, y, 24, 20, C_BLACK);
            g_fill(x + 1, y + 1, 22, 18, i);
        }
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        for (i = 0; i < 16; i++) {
            x = 12 + (i % 8) * 34; y = 32 + (i / 8) * 30;
            if (a >= x && a < x + 24 && b >= y && b < y + 20) {
                c->cur = i;
                wm_invalidate(w);
                if (msg == WM_LBUTTONDBLCLK) { *c->col = i; dlg_end(w, IDOK); }
                return 1;
            }
        }
        return 1;
    case WM_KEY:
        if (a == K_LEFT && c->cur > 0) c->cur--;
        else if (a == K_RIGHT && c->cur < 15) c->cur++;
        else if (a == K_UP && c->cur >= 8) c->cur -= 8;
        else if (a == K_DOWN && c->cur < 8) c->cur += 8;
        else return 0;
        wm_invalidate(w);
        return 1;
    case WM_COMMAND:
        if (a == IDOK && b == CN_CLICKED) { *c->col = c->cur; dlg_end(w, IDOK); return 1; }
        break;
    }
    return dlg_defproc(w, msg, a, b);
}

int colordlg(WINDOW *owner, int *color)
{
    CDL c;
    WINDOW *d;
    c.col = color; c.cur = *color & 15;
    d = dlg_create(owner ? owner : active, "Color", 290, 136, cdl_proc, &c);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_BUTTON, IDOK, 60, 98, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 150, 98, 76, 26, "Cancel", 0);
    return dlg_run(d);
}

/* ------------------------------------------------------------ about box */
typedef struct { const char *app, *extra; IMAGE *icon; } AB;
extern int cpu_type(void);

static long ab_proc(WINDOW *w, int msg, int a, long b)
{
    AB *ab = (AB *)w->data;
    IMAGE *logo;
    char buf[80];
    int y;
    if (msg == WM_PAINT) {
        logo = sysbmp("LOGO");
        if (logo) g_image(logo, 16, 14);
        else if (ab->icon) g_image(ab->icon, 16, 14);
        y = 14;
        g_text(118, y, "WRLDi486", FNT_SYSTEM | FS_BOLD, SYSC(SC_WINDOWTEXT)); y += 18;
        g_text(118, y, ab->app, FNT_SYSTEM, SYSC(SC_WINDOWTEXT)); y += 18;
        sprintf(buf, "Version %s", WRLD_VERSION);
        g_text(118, y, buf, FNT_SYSTEM, SYSC(SC_WINDOWTEXT)); y += 18;
        g_text(118, y, "Copyright (C) 1993-2026 THE WRLD", FNT_SYSTEM, SYSC(SC_WINDOWTEXT)); y += 26;
        if (ab->extra) { g_textwrap(118, y, 250, ab->extra, FNT_SANS, SYSC(SC_WINDOWTEXT), 1); }
        g_hline(118, 150, 266, SYSC(SC_WINDOWTEXT));
        sprintf(buf, "Processor:   %s", cpu_type() >= 4 ? "Intel i486 compatible" : cpu_type() == 3 ? "Intel 386" : "Intel 286 or older");
        g_text(118, 158, buf, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        sprintf(buf, "Memory:       %ld KB Free", farcoreleft() / 1024L);
        g_text(118, 176, buf, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

void aboutbox(WINDOW *owner, const char *app, const char *extra, IMAGE *icon)
{
    AB ab;
    WINDOW *d;
    char t[80];
    ab.app = app; ab.extra = extra; ab.icon = icon;
    sprintf(t, "About %s", app);
    d = dlg_create(owner ? owner : active, t, 400, 240, ab_proc, &ab);
    if (!d) return;
    ctl_add(d, CT_BUTTON, IDOK, 308, 202, 76, 26, "OK", CF_DEFAULT);
    dlg_run(d);
}

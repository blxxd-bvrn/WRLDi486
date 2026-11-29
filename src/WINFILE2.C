/* WINFILE2.C - File Manager: file operations, dialogs, search */
#include "wrld.h"
#include <dir.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ctype.h>

#define YESALL   10
#define FMF_FILES 1
#define FMF_DIRS  2
#define MAXITEMS 1000
#define CBUF     16384
#define ALLATTR  (FA_DIREC | FA_HIDDEN | FA_SYSTEM | FA_RDONLY | FA_ARCH)

typedef struct {
    WINDOW *w;
    const char *title;
    int yesall, cancel, changed, move, count;
    char *buf;
} OPS;

/* ------------------------------------------------------------ helpers */
int fm_drive_ok(int d)
{
    union REGS r;
    r.h.ah = 0x36; r.h.dl = d + 1;
    int86(0x21, &r, &r);
    return r.x.ax != 0xFFFF;
}

int fm_floppies(void)
{
    union REGS r;
    int86(0x11, &r, &r);
    if (!(r.x.ax & 1)) return 0;
    return ((r.x.ax >> 6) & 3) + 1;
}

void fm_label(int d, char *out)
{
    struct ffblk ff;
    char spec[8];
    int i, j = 0;
    out[0] = 0;
    sprintf(spec, "%c:\\*.*", 'A' + d);
    if (findfirst(spec, &ff, FA_LABEL)) return;
    do {
        if (ff.ff_attrib & FA_LABEL) {
            for (i = 0; ff.ff_name[i] && j < 11; i++) if (ff.ff_name[i] != '.') out[j++] = ff.ff_name[i];
            out[j] = 0;
            str_upper(out);
            return;
        }
    } while (!findnext(&ff));
}

void fm_fmtnum(unsigned long v, char *out)
{
    char t[16];
    int n, i, k = 0;
    sprintf(t, "%lu", v);
    n = strlen(t);
    for (i = 0; i < n; i++) {
        out[k++] = t[i];
        if (i < n - 1 && (n - 1 - i) % 3 == 0) out[k++] = ',';
    }
    out[k] = 0;
}

int fm_isprog(const char *name)
{
    char e[8];
    path_ext(e, name);
    return !strcmp(e, "EXE") || !strcmp(e, "COM") || !strcmp(e, "BAT") || !strcmp(e, "PIF");
}

void fm_launch(const char *path)
{
    char dir[80];
    int n;
    if (fm_isprog(path)) {
        str_ncpy(dir, path, 80);
        *(char *)path_file(dir) = 0;
        n = strlen(dir);
        if (n > 3 && dir[n - 1] == '\\') dir[n - 1] = 0;
        app_run(path, dir);
    } else open_document(path);
}

static int is_root(const char *p)
{
    return p[0] && p[1] == ':' && (p[2] == 0 || (p[2] == '\\' && p[3] == 0));
}

/* attributes of a path, -1 if it does not exist */
static int path_attr(const char *p)
{
    struct ffblk ff;
    if (is_root(p)) return fm_drive_ok(toupper(p[0]) - 'A') ? FA_DIREC : -1;
    if (strchr(p, '*') || strchr(p, '?')) return -1;
    if (findfirst(p, &ff, ALLATTR)) return -1;
    return ff.ff_attrib;
}

static void full_path(char *out, const char *cur, const char *tok)
{
    char t[128];
    int n;
    if (tok[0] && tok[1] == ':') str_ncpy(t, tok, 100);
    else if (tok[0] == '\\') { t[0] = cur[0]; t[1] = ':'; str_ncpy(t + 2, tok, 98); }
    else path_join(t, cur, tok);
    str_upper(t);
    /* resolve "." and ".." components */
    {
        char res[128], *p = t + 2, comp[20];
        int k;
        res[0] = t[0]; res[1] = ':'; res[2] = 0;
        while (*p) {
            while (*p == '\\') p++;
            k = 0;
            while (*p && *p != '\\' && k < 19) comp[k++] = *p++;
            comp[k] = 0;
            if (!k || !strcmp(comp, ".")) continue;
            if (!strcmp(comp, "..")) {
                char *s = strrchr(res, '\\');
                if (s) *s = 0;
                continue;
            }
            strcat(res, "\\");
            strncat(res, comp, 120 - strlen(res));
        }
        if (!res[2]) strcat(res, "\\");
        str_ncpy(t, res, 128);
    }
    n = strlen(t);
    if (n > 3 && t[n - 1] == '\\') t[n - 1] = 0;
    str_ncpy(out, t, 80);
}

static void parent_of(char *out, const char *p)
{
    int n;
    str_ncpy(out, p, 80);
    *(char *)path_file(out) = 0;
    n = strlen(out);
    if (n > 3 && out[n - 1] == '\\') out[n - 1] = 0;
}

/* ------------------------------------------------------------ item lists */
typedef struct { char **p; int n; } ILIST;

static void il_free(ILIST *l)
{
    int i;
    for (i = 0; i < l->n; i++) free(l->p[i]);
    if (l->p) free(l->p);
    l->p = NULL; l->n = 0;
}

static int il_add(ILIST *l, const char *s)
{
    char *c;
    if (!l->p) { l->p = (char **)malloc(MAXITEMS * sizeof(char *)); if (!l->p) return 0; }
    if (l->n >= MAXITEMS) return 0;
    c = (char *)malloc(strlen(s) + 1);
    if (!c) return 0;
    strcpy(c, s);
    l->p[l->n++] = c;
    return 1;
}

/* expands a space separated list of names (wildcards allowed) */
static int il_build(WINDOW *w, const char *cur, const char *src, ILIST *l, const char *title)
{
    char tok[96], full[96], dir[80], m[160];
    int i;
    l->p = NULL; l->n = 0;
    while (*src) {
        while (*src == ' ') src++;
        if (!*src) break;
        for (i = 0; *src && *src != ' ' && i < 95; i++) tok[i] = *src++;
        tok[i] = 0;
        full_path(full, cur, tok);
        if (strchr(path_file(full), '*') || strchr(path_file(full), '?')) {
            struct ffblk ff;
            int done, any = 0;
            parent_of(dir, full);
            done = findfirst(full, &ff, FA_DIREC | FA_RDONLY | FA_ARCH);
            while (!done) {
                if (strcmp(ff.ff_name, ".") && strcmp(ff.ff_name, "..")) {
                    path_join(tok, dir, ff.ff_name);
                    il_add(l, tok);
                    any = 1;
                }
                done = findnext(&ff);
            }
            if (!any) {
                sprintf(m, "No files match %s.", full);
                msgbox(w, m, title, MB_OK | MB_ICONEXCLAM);
                il_free(l);
                return 0;
            }
        } else if (path_attr(full) < 0 || is_root(full)) {
            sprintf(m, "Cannot find %s.\nMake sure the path and file name are correct.", full);
            msgbox(w, m, title, MB_OK | MB_ICONEXCLAM);
            il_free(l);
            return 0;
        } else il_add(l, full);
    }
    return 1;
}

/* ------------------------------------------------------------ confirmation dialog */
static long cf_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && b == CN_CLICKED && (a == IDYES || a == IDNO || a == YESALL || a == IDCANCEL)) {
        dlg_end(w, a);
        return 1;
    }
    if (msg == WM_PAINT) { g_image(icon_get("QUESTION"), 14, 16); return 1; }
    return dlg_defproc(w, msg, a, b);
}

static int confirm(OPS *o, const char *text)
{
    WINDOW *d;
    CONTROL *c;
    if (o->yesall) return IDYES;
    d = dlg_create(o->w, o->title, 400, 132, cf_proc, NULL);
    if (!d) return IDCANCEL;
    ctl_add(d, CT_LABEL, 0, 60, 16, 330, 60, text, CF_WRAP);
    c = ctl_add(d, CT_BUTTON, IDYES, 16, 94, 84, 26, "&Yes", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, YESALL, 110, 94, 84, 26, "Yes to &All", 0);
    ctl_add(d, CT_BUTTON, IDNO, 204, 94, 84, 26, "&No", 0);
    ctl_add(d, CT_BUTTON, IDCANCEL, 298, 94, 84, 26, "Cancel", 0);
    ctl_focus(d, c);
    switch (dlg_run(d)) {
    case IDYES: return IDYES;
    case YESALL: o->yesall = 1; return IDYES;
    case IDNO: return IDNO;
    }
    o->cancel = 1;
    return IDCANCEL;
}

static void fail(OPS *o, const char *what, const char *path, const char *why)
{
    char m[200];
    sprintf(m, "Cannot %s %s:\n%s", what, path, why);
    if (msgbox(o->w, m, o->title, MB_OKCANCEL | MB_ICONSTOP) != IDOK) o->cancel = 1;
}

/* ------------------------------------------------------------ two-field dialog */
typedef struct { char *b1, *b2; int max; int *check; } DLG2;

static long d2_proc(WINDOW *w, int msg, int a, long b)
{
    DLG2 *d = (DLG2 *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        str_ncpy(d->b1, ctl_gettext(w, 10), d->max);
        if (d->b2) str_ncpy(d->b2, ctl_gettext(w, 11), d->max);
        if (d->check) *d->check = ctl_getvalue(w, 12);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void grow_edit(CONTROL *e, int max)
{
    char *nt;
    if (!e || max - 1 <= e->textmax) return;
    nt = (char *)malloc(max);
    if (!nt) return;
    strcpy(nt, e->text);
    free(e->text);
    e->text = nt;
    e->textmax = max - 1;
}

static int dlg2(WINDOW *w, const char *title, const char *cur, const char *l1, char *b1, const char *l2, char *b2, int max)
{
    WINDOW *d;
    DLG2 s;
    char t[100];
    int y = 40;
    s.b1 = b1; s.b2 = b2; s.max = max; s.check = NULL;
    d = dlg_create(w, title, 420, b2 ? 128 : 96, d2_proc, &s);
    if (!d) return IDCANCEL;
    sprintf(t, "Current Directory: %s", cur);
    ctl_add(d, CT_LABEL, 0, 12, 12, 300, 18, t, 0);
    ctl_add(d, CT_LABEL, 0, 12, y + 3, 50, 18, l1, 0);
    grow_edit(ctl_add(d, CT_EDIT, 10, 66, y, 246, 24, b1, 0), max);
    if (b2) {
        ctl_add(d, CT_LABEL, 0, 12, y + 37, 50, 18, l2, 0);
        grow_edit(ctl_add(d, CT_EDIT, 11, 66, y + 34, 246, 24, b2, 0), max);
    }
    ctl_add(d, CT_BUTTON, IDOK, 330, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 330, 46, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, b2 && b1[0] ? 11 : 10));
    return dlg_run(d);
}

/* ------------------------------------------------------------ copy / move / delete primitives */
static int copy_file(OPS *o, const char *src, const char *dst)
{
    int in, out, n, ok = 1;
    struct ftime ft;
    in = open(src, O_RDONLY | O_BINARY);
    if (in < 0) { fail(o, "read", src, "The file could not be opened."); return 0; }
    out = open(dst, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, S_IREAD | S_IWRITE);
    if (out < 0) {
        close(in);
        fail(o, "create", dst, "The disk may be write-protected or the directory is full.");
        return 0;
    }
    for (;;) {
        n = read(in, o->buf, CBUF);
        if (n < 0) { ok = 0; fail(o, "read", src, "Read error."); break; }
        if (n == 0) break;
        if (write(out, o->buf, n) != n) { ok = 0; fail(o, "write", dst, "The destination disk is full."); break; }
    }
    if (ok && !getftime(in, &ft)) setftime(out, &ft);
    close(in);
    if (close(out)) ok = 0;
    if (!ok) unlink(dst);
    else o->changed |= FMF_FILES;
    return ok;
}

static int remove_file(OPS *o, const char *p)
{
    int a = _chmod(p, 0);
    if (a != -1 && (a & (FA_RDONLY | FA_HIDDEN | FA_SYSTEM))) _chmod(p, 1, a & FA_ARCH);
    if (unlink(p)) { fail(o, "delete", p, "Access denied or the disk is write-protected."); return 0; }
    o->changed |= FMF_FILES;
    return 1;
}

static int delete_tree(OPS *o, const char *dir)
{
    struct ffblk ff;
    char spec[96], p[96];
    int done, ok = 1;
    path_join(spec, dir, "*.*");
    done = findfirst(spec, &ff, ALLATTR);
    while (!done && !o->cancel) {
        if (strcmp(ff.ff_name, ".") && strcmp(ff.ff_name, "..")) {
            path_join(p, dir, ff.ff_name);
            if (ff.ff_attrib & FA_DIREC) { if (!delete_tree(o, p)) ok = 0; }
            else if (!remove_file(o, p)) ok = 0;
        }
        done = findnext(&ff);
    }
    if (o->cancel || !ok) return 0;
    if (rmdir(dir)) { fail(o, "remove directory", dir, "The directory is not empty or is in use."); return 0; }
    o->changed |= FMF_DIRS | FMF_FILES;
    return 1;
}

static int same_drive(const char *a, const char *b) { return toupper(a[0]) == toupper(b[0]); }

static int inside(const char *dir, const char *p)
{
    int n = strlen(dir);
    return !strnicmp(dir, p, n) && (p[n] == '\\' || p[n] == 0);
}

static int copy_tree(OPS *o, const char *src, const char *dst);

/* copies / moves one file, asking before a file is replaced */
static int xfer_file(OPS *o, const char *src, const char *dst)
{
    int a = path_attr(dst);
    char m[200];
    if (!str_icmp(src, dst)) { fail(o, o->move ? "move" : "copy", src, "A file cannot be copied onto itself."); return 0; }
    if (a >= 0) {
        if (a & FA_DIREC) { fail(o, o->move ? "move" : "copy", src, "A directory with that name already exists."); return 0; }
        sprintf(m, "Replace %s\nwith %s?", dst, src);
        if (confirm(o, m) != IDYES) return 0;
        if (!remove_file(o, dst)) return 0;
    }
    if (o->move && same_drive(src, dst) && !rename(src, dst)) { o->changed |= FMF_FILES; return 1; }
    if (!copy_file(o, src, dst)) return 0;
    if (o->move) return remove_file(o, src);
    return 1;
}

static int copy_tree(OPS *o, const char *src, const char *dst)
{
    struct ffblk ff;
    char spec[96], s[96], d[96];
    int done, a = path_attr(dst);
    if (a < 0) {
        if (mkdir(dst)) { fail(o, "create directory", dst, "Access denied or the disk is full."); return 0; }
        o->changed |= FMF_DIRS;
    } else if (!(a & FA_DIREC)) { fail(o, "create directory", dst, "A file with that name already exists."); return 0; }
    path_join(spec, src, "*.*");
    done = findfirst(spec, &ff, ALLATTR);
    while (!done && !o->cancel) {
        if (strcmp(ff.ff_name, ".") && strcmp(ff.ff_name, "..")) {
            path_join(s, src, ff.ff_name);
            path_join(d, dst, ff.ff_name);
            if (ff.ff_attrib & FA_DIREC) copy_tree(o, s, d);
            else xfer_file(o, s, d);
        }
        done = findnext(&ff);
    }
    if (o->cancel) return 0;
    /* skipped files stay in the source, so only an emptied directory is removed */
    if (o->move && !rmdir(src)) o->changed |= FMF_DIRS;
    return 1;
}

/* ------------------------------------------------------------ commands */
static void sel_default(char *b, const char *sel, int max)
{
    str_ncpy(b, sel ? sel : "", max);
}

int fm_copymove(WINDOW *w, const char *cur, const char *sel, int move)
{
    OPS o;
    ILIST l;
    char *from, to[100], dst[96], tgt[96], m[160];
    int i, da;
    memset(&o, 0, sizeof(o));
    o.w = w; o.move = move; o.title = move ? "Move" : "Copy";
    from = (char *)malloc(512);
    if (!from) return 0;
    sel_default(from, sel, 512);
    to[0] = 0;
    if (dlg2(w, o.title, cur, "&From:", from, "&To:", to, 100) != IDOK || !wm_isvalid(w)) { free(from); return 0; }
    while (to[0] == ' ') memmove(to, to + 1, strlen(to));
    if (!from[0] || !to[0]) { free(from); return 0; }
    if (!il_build(w, cur, from, &l, o.title)) { free(from); return 0; }
    free(from);
    full_path(dst, cur, to);
    da = path_attr(dst);
    if (l.n > 1 && !(da >= 0 && (da & FA_DIREC))) {
        sprintf(m, "%s is not an existing directory.\nSeveral files can only be %s into a directory.", dst, move ? "moved" : "copied");
        msgbox(w, m, o.title, MB_OK | MB_ICONEXCLAM);
        il_free(&l);
        return 0;
    }
    o.buf = (char *)malloc(CBUF);
    if (!o.buf) { msgbox(w, "Not enough memory.", o.title, MB_OK | MB_ICONSTOP); il_free(&l); return 0; }
    wm_busy(1);
    for (i = 0; i < l.n && !o.cancel; i++) {
        int sa = path_attr(l.p[i]);
        if (sa < 0) continue;
        if (da >= 0 && (da & FA_DIREC)) path_join(tgt, dst, path_file(l.p[i]));
        else str_ncpy(tgt, dst, 96);
        if (sa & FA_DIREC) {
            if (inside(l.p[i], tgt)) { fail(&o, move ? "move" : "copy", l.p[i], "The destination is inside the source directory."); continue; }
            if (move && same_drive(l.p[i], tgt) && path_attr(tgt) < 0 && !rename(l.p[i], tgt)) { o.changed |= FMF_DIRS | FMF_FILES; continue; }
            copy_tree(&o, l.p[i], tgt);
        } else xfer_file(&o, l.p[i], tgt);
    }
    wm_busy(0);
    free(o.buf);
    il_free(&l);
    return o.changed;
}

int fm_delete(WINDOW *w, const char *cur, const char *sel)
{
    OPS o;
    ILIST l;
    char *b, m[160];
    int i, a;
    memset(&o, 0, sizeof(o));
    o.w = w; o.title = "Delete";
    b = (char *)malloc(512);
    if (!b) return 0;
    sel_default(b, sel, 512);
    if (dlg2(w, "Delete", cur, "&Delete:", b, NULL, NULL, 512) != IDOK || !wm_isvalid(w) || !b[0]) { free(b); return 0; }
    if (!il_build(w, cur, b, &l, o.title)) { free(b); return 0; }
    free(b);
    for (i = 0; i < l.n && !o.cancel; i++) {
        a = path_attr(l.p[i]);
        if (a < 0) continue;
        if (a & FA_DIREC) sprintf(m, "Delete directory %s\nand all the files and directories it contains?", l.p[i]);
        else sprintf(m, "Delete file %s?", l.p[i]);
        if (confirm(&o, m) != IDYES) continue;
        wm_busy(1);
        if (a & FA_DIREC) delete_tree(&o, l.p[i]);
        else remove_file(&o, l.p[i]);
        wm_busy(0);
    }
    il_free(&l);
    return o.changed;
}

int fm_rename(WINDOW *w, const char *cur, const char *sel)
{
    OPS o;
    ILIST l;
    char from[100], to[100], dst[96], dir[80], m[200];
    int a;
    memset(&o, 0, sizeof(o));
    o.w = w; o.title = "Rename";
    sel_default(from, sel, 100);
    to[0] = 0;
    if (dlg2(w, "Rename", cur, "&From:", from, "&To:", to, 100) != IDOK || !wm_isvalid(w)) return 0;
    while (to[0] == ' ') memmove(to, to + 1, strlen(to));
    if (!from[0] || !to[0]) return 0;
    if (strchr(to, '\\') || strchr(to, ':') || strchr(to, '*') || strchr(to, '?') || strchr(to, ' ')) {
        msgbox(w, "The new name must be a single file or directory name.\nUse Move to put files in another directory.", "Rename", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (!il_build(w, cur, from, &l, "Rename")) return 0;
    if (l.n != 1) {
        msgbox(w, "Only one file or directory can be renamed at a time.", "Rename", MB_OK | MB_ICONEXCLAM);
        il_free(&l);
        return 0;
    }
    parent_of(dir, l.p[0]);
    path_join(dst, dir, to);
    str_upper(dst);
    a = path_attr(l.p[0]);
    if (str_icmp(dst, l.p[0])) {
        if (path_attr(dst) >= 0) {
            sprintf(m, "Cannot rename %s:\n%s already exists.", l.p[0], dst);
            msgbox(w, m, "Rename", MB_OK | MB_ICONEXCLAM);
        } else if (rename(l.p[0], dst)) {
            sprintf(m, "Cannot rename %s:\nAccess denied or invalid name.", l.p[0]);
            msgbox(w, m, "Rename", MB_OK | MB_ICONEXCLAM);
        } else o.changed = FMF_FILES | ((a & FA_DIREC) ? FMF_DIRS : 0);
    }
    il_free(&l);
    return o.changed;
}

int fm_mkdir(WINDOW *w, const char *cur, char *made)
{
    char name[100], full[96], m[160];
    name[0] = 0;
    if (dlg2(w, "Create Directory", cur, "&Name:", name, NULL, NULL, 100) != IDOK || !wm_isvalid(w)) return 0;
    while (name[0] == ' ') memmove(name, name + 1, strlen(name));
    if (!name[0]) return 0;
    full_path(full, cur, name);
    if (path_attr(full) >= 0) {
        sprintf(m, "Cannot create directory %s:\nA file or directory with that name already exists.", full);
        msgbox(w, m, "Create Directory", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (mkdir(full)) {
        sprintf(m, "Cannot create directory %s:\nThe name is invalid or the disk is full or write-protected.", full);
        msgbox(w, m, "Create Directory", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (made) str_ncpy(made, full, 80);
    return FMF_DIRS | FMF_FILES;
}

/* ------------------------------------------------------------ properties */
static long pr_proc(WINDOW *w, int msg, int a, long b)
{
    int *attr = (int *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        int n = *attr & ~(FA_RDONLY | FA_ARCH | FA_HIDDEN | FA_SYSTEM);
        if (ctl_getvalue(w, 10)) n |= FA_RDONLY;
        if (ctl_getvalue(w, 11)) n |= FA_ARCH;
        if (ctl_getvalue(w, 12)) n |= FA_HIDDEN;
        if (ctl_getvalue(w, 13)) n |= FA_SYSTEM;
        *attr = n;
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

int fm_props(WINDOW *w, const char *path)
{
    struct ffblk ff;
    WINDOW *d;
    char t[120], n[20], dir[80];
    int attr, old, h, isdir;
    if (findfirst(path, &ff, ALLATTR)) {
        sprintf(t, "Cannot find %s.", path);
        msgbox(w, t, "Properties", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    attr = old = ff.ff_attrib;
    isdir = (attr & FA_DIREC) != 0;
    sprintf(t, "Properties for %s", ff.ff_name);
    d = dlg_create(w, t, 400, 196, pr_proc, &attr);
    if (!d) return 0;
    ctl_add(d, CT_LABEL, 0, 12, 12, 90, 18, "File Name:", 0);
    ctl_add(d, CT_LABEL, 0, 108, 12, 200, 18, ff.ff_name, 0);
    ctl_add(d, CT_LABEL, 0, 12, 32, 90, 18, "Size:", 0);
    if (isdir) strcpy(t, "(directory)");
    else { fm_fmtnum(ff.ff_fsize, n); sprintf(t, "%s bytes", n); }
    ctl_add(d, CT_LABEL, 0, 108, 32, 200, 18, t, 0);
    ctl_add(d, CT_LABEL, 0, 12, 52, 90, 18, "Last Change:", 0);
    h = (ff.ff_ftime >> 11) & 31;
    sprintf(t, "%d/%d/%d   %d:%02d:%02d %s", (ff.ff_fdate >> 5) & 15, ff.ff_fdate & 31, ((ff.ff_fdate >> 9) & 127) + 1980,
            h % 12 ? h % 12 : 12, (ff.ff_ftime >> 5) & 63, (ff.ff_ftime & 31) * 2, h < 12 ? "AM" : "PM");
    ctl_add(d, CT_LABEL, 0, 108, 52, 240, 18, t, 0);
    ctl_add(d, CT_LABEL, 0, 12, 72, 90, 18, "Path:", 0);
    parent_of(dir, path);
    ctl_add(d, CT_LABEL, 0, 108, 72, 280, 18, dir, 0);
    ctl_add(d, CT_GROUP, 0, 12, 98, 280, 86, "Attributes", 0);
    ctl_add(d, CT_CHECK, 10, 24, 118, 120, 20, "&Read Only", 0);
    ctl_add(d, CT_CHECK, 11, 24, 142, 120, 20, "&Archive", 0);
    ctl_add(d, CT_CHECK, 12, 154, 118, 120, 20, "&Hidden", 0);
    ctl_add(d, CT_CHECK, 13, 154, 142, 120, 20, "&System", 0);
    ctl_setvalue(d, 10, (attr & FA_RDONLY) != 0);
    ctl_setvalue(d, 11, (attr & FA_ARCH) != 0);
    ctl_setvalue(d, 12, (attr & FA_HIDDEN) != 0);
    ctl_setvalue(d, 13, (attr & FA_SYSTEM) != 0);
    ctl_add(d, CT_BUTTON, IDOK, 310, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 310, 46, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, IDOK));
    if (dlg_run(d) != IDOK || !wm_isvalid(w) || attr == old) return 0;
    if (_chmod(path, 1, attr & (FA_RDONLY | FA_ARCH | FA_HIDDEN | FA_SYSTEM)) == -1) {
        sprintf(t, "Cannot change the attributes of %s.", path);
        msgbox(w, t, "Properties", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    return FMF_FILES;
}

/* ------------------------------------------------------------ search */
typedef struct { char pat[16]; int n, full; WINDOW *d; } SRCH;

static int wild_match(const char *p, const char *s)
{
    for (;;) {
        if (*p == '*') {
            p++;
            if (!*p) return 1;
            for (; *s; s++) if (wild_match(p, s)) return 1;
            return wild_match(p, s);
        }
        if (!*p) return !*s;
        if (!*s) return 0;
        if (*p != '?' && toupper((unsigned char)*p) != toupper((unsigned char)*s)) return 0;
        p++; s++;
    }
}

/* DOS style: "*.TXT" matches names; a pattern without '.' matches any extension */
static int name_match(const char *pat, const char *name)
{
    char pb[20], nb[20], *pd, *nd;
    str_ncpy(pb, pat, 20); str_ncpy(nb, name, 20);
    pd = strchr(pb, '.'); nd = strchr(nb, '.');
    if (!pd) return wild_match(pb, nb);
    *pd = 0;
    if (nd) *nd = 0;
    return wild_match(pb, nb) && wild_match(pd + 1, nd ? nd + 1 : "");
}

static void search_dir(SRCH *s, const char *dir, int sub)
{
    struct ffblk ff;
    char spec[96], p[96];
    int done;
    if (s->full) return;
    path_join(spec, dir, "*.*");
    done = findfirst(spec, &ff, FA_DIREC | FA_RDONLY | FA_ARCH);
    while (!done && !s->full) {
        if (strcmp(ff.ff_name, ".") && strcmp(ff.ff_name, "..")) {
            path_join(p, dir, ff.ff_name);
            if (name_match(s->pat, ff.ff_name)) {
                char lw[96];
                str_ncpy(lw, p, 96);
                strlwr(lw);
                if (s->n >= 500) { s->full = 1; break; }
                list_add(s->d, 10, lw, sysbmp((ff.ff_attrib & FA_DIREC) ? "FOLDER" : fm_isprog(ff.ff_name) ? "EXEFILE" : "DOCFILE"), (ff.ff_attrib & FA_DIREC) ? 1 : 0);
                s->n++;
            }
            if ((ff.ff_attrib & FA_DIREC) && sub) search_dir(s, p, sub);
        }
        done = findnext(&ff);
    }
}

static long sr_proc(WINDOW *w, int msg, int a, long b)
{
    char *res = (char *)w->data;
    CONTROL *c;
    if (msg == WM_COMMAND && (a == 11 || a == 12 || (a == 10 && b == CN_DBLCLK)) && (b == CN_CLICKED || b == CN_DBLCLK)) {
        c = ctl_find(w, 10);
        if (!c || c->value < 0) return 1;
        str_ncpy(res, c->items[c->value].text, 96);
        str_upper(res);
        dlg_end(w, a == 12 ? 12 : (c->items[c->value].data ? 12 : 11));
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

/* returns 11 = open result, 12 = go to result (path in res) */
int fm_search(WINDOW *w, const char *cur, char *res)
{
    WINDOW *d;
    SRCH s;
    char pat[100], start[100], full[96], t[140];
    int r, sub = 1;
    static char lastpat[16] = "*.*";
    DLG2 s2;
    str_ncpy(pat, lastpat, 100);
    str_ncpy(start, cur, 100);
    s2.b1 = pat; s2.b2 = start; s2.max = 100; s2.check = &sub;
    d = dlg_create(w, "Search", 420, 116, d2_proc, &s2);
    if (!d) return 0;
    ctl_add(d, CT_LABEL, 0, 12, 15, 90, 18, "&Search For:", 0);
    ctl_add(d, CT_EDIT, 10, 104, 12, 210, 24, pat, 0);
    ctl_add(d, CT_LABEL, 0, 12, 49, 90, 18, "S&tart From:", 0);
    ctl_add(d, CT_EDIT, 11, 104, 46, 210, 24, start, 0);
    ctl_add(d, CT_CHECK, 12, 104, 84, 210, 20, "Search &All Subdirectories", 0);
    ctl_setvalue(d, 12, 1);
    ctl_add(d, CT_BUTTON, IDOK, 330, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 330, 46, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 10));
    r = dlg_run(d);
    if (r != IDOK || !wm_isvalid(w)) return 0;
    while (pat[0] == ' ') memmove(pat, pat + 1, strlen(pat));
    if (!pat[0] || strchr(pat, '\\') || strchr(pat, ':') || strlen(pat) > 12) {
        msgbox(w, "Type a file name or a pattern such as *.TXT.", "Search", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    str_upper(pat);
    str_ncpy(lastpat, pat, 16);
    full_path(full, cur, start[0] ? start : cur);
    r = path_attr(full);
    if (r < 0 || !(r & FA_DIREC)) {
        sprintf(t, "Cannot find the directory %s.", full);
        msgbox(w, t, "Search", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    sprintf(t, "Search Results: %s", pat);
    d = dlg_create(w, t, 460, 280, sr_proc, res);
    if (!d) return 0;
    ctl_add(d, CT_LIST, 10, 10, 10, 440, 222, "", CF_ICONS);
    ctl_add(d, CT_BUTTON, 11, 150, 242, 92, 26, "&Open", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, 12, 252, 242, 92, 26, "&Go To", 0);
    ctl_add(d, CT_BUTTON, IDCANCEL, 354, 242, 92, 26, "Close", 0);
    memset(&s, 0, sizeof(s));
    str_ncpy(s.pat, pat, 16);
    s.d = d;
    wm_busy(1);
    search_dir(&s, full, sub);
    wm_busy(0);
    if (!s.n) {
        dlg_end(d, IDCANCEL);
        sprintf(t, "No matching files were found in %s.", full);
        msgbox(w, t, "Search", MB_OK | MB_ICONINFO);
        return 0;
    }
    if (s.full) msgbox(d, "More than 500 files were found. Only the first 500 are listed.", "Search", MB_OK | MB_ICONINFO);
    ctl_setvalue(d, 10, 0);
    ctl_focus(d, ctl_find(d, 10));
    r = dlg_run(d);
    return (r == 11 || r == 12) ? r : 0;
}

/* ------------------------------------------------------------ select drive */
static long sd_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && ((a == 10 && b == CN_DBLCLK) || (a == IDOK && b == CN_CLICKED))) {
        *(int *)w->data = ctl_getvalue(w, 10);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

int fm_seldrive(WINDOW *w, int *drv, int n, int cur)
{
    WINDOW *d;
    int i, r, v = -1;
    char t[24], lb[16];
    d = dlg_create(w, "Select Drive", 300, 170, sd_proc, &v);
    if (!d) return -1;
    ctl_add(d, CT_LABEL, 0, 10, 8, 120, 18, "&Drives:", 0);
    ctl_add(d, CT_LIST, 10, 10, 28, 190, 132, "", CF_ICONS);
    ctl_add(d, CT_BUTTON, IDOK, 212, 28, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 212, 62, 76, 26, "Cancel", 0);
    wm_busy(1);
    for (i = 0; i < n; i++) {
        lb[0] = 0;
        if (drv[i] >= 2) fm_label(drv[i], lb);
        if (lb[0]) sprintf(t, "%c:  [%s]", 'a' + drv[i], lb); else sprintf(t, "%c:", 'a' + drv[i]);
        list_add(d, 10, t, sysbmp(drv[i] < 2 ? "FLOPPY" : "DRIVE"), drv[i]);
    }
    wm_busy(0);
    ctl_setvalue(d, 10, cur);
    ctl_focus(d, ctl_find(d, 10));
    r = dlg_run(d);
    if (r != IDOK) return -1;
    return v;
}

/* WINFILE.C - File Manager (like Windows 3.1 WINFILE.EXE): drive bar, directory tree,
   directory contents, status bar. File operations and dialogs are in WINFILE2.C. */
#include "wrld.h"
#include <dir.h>
#include <ctype.h>

#define FMF_FILES 1
#define FMF_DIRS  2
#define MAXTREE  2000
#define MAXENT   2000
#define ROW      18
#define DRV_H    26
#define LBL_H    20
#define STAT_H   23
#define TF_EXP   1
#define TF_SUB   2
#define TF_LAST  4
#define MAXDEPTH 40

#define CM_OPEN     101
#define CM_MOVE     102
#define CM_COPY     103
#define CM_DELETE   104
#define CM_RENAME   105
#define CM_PROPS    106
#define CM_RUN      107
#define CM_MKDIR    108
#define CM_SEARCH   109
#define CM_SELALL   110
#define CM_DESELALL 111
#define CM_EXIT     112
#define CM_DRIVE    121
#define CM_EXP1     131
#define CM_EXPBR    132
#define CM_EXPALL   133
#define CM_COLLAPSE 134
#define CM_BOTH     141
#define CM_TREE     142
#define CM_DIRONLY  143
#define CM_NAME     144
#define CM_DETAILS  145
#define CM_SNAME    146
#define CM_STYPE    147
#define CM_SSIZE    148
#define CM_SDATE    149
#define CM_REFRESH  150
#define CM_ABOUT    161

int  fm_drive_ok(int d);
int  fm_floppies(void);
void fm_label(int d, char *out);
void fm_fmtnum(unsigned long v, char *out);
int  fm_isprog(const char *name);
void fm_launch(const char *path);
int  fm_copymove(WINDOW *w, const char *cur, const char *sel, int move);
int  fm_delete(WINDOW *w, const char *cur, const char *sel);
int  fm_rename(WINDOW *w, const char *cur, const char *sel);
int  fm_mkdir(WINDOW *w, const char *cur, char *made);
int  fm_props(WINDOW *w, const char *path);
int  fm_search(WINDOW *w, const char *cur, char *res);
int  fm_seldrive(WINDOW *w, int *drv, int n, int cur);

extern int sb_cur_part;

typedef struct { char name[13]; BYTE depth, flags; int parent; } TNODE;
typedef struct { char name[13]; BYTE attr, sel; long size; unsigned date, time; } FENT;

typedef struct {
    char dir[80];
    int drive;
    char label[16];
    int drv[26], ndrv, dfocus;
    TNODE *tree;
    int ntree, tcap, tsel, ttop;
    FENT *ent;
    int nent, ecap, cur, anchor, dtop;
    int nfiles;
    unsigned long fbytes;
    int pane, mode, details, sort, split, colw;
    SCROLL tsb, dsb;
    int sbtrack, dragsplit;
    unsigned long freek, totk;
    int dfok;
} FM;

typedef struct {
    int cw, ch, pt, ph;
    int tw, sx, dx, dw;
    int trows, tsbv;
    int drows, dvis, ncols, hsb, vsb;
} LAY;

static MENUITEM m_file[] = {
    {"&Open\tEnter", CM_OPEN, 0, NULL},
    {"&Move...\tF7", CM_MOVE, 0, NULL},
    {"&Copy...\tF8", CM_COPY, 0, NULL},
    {"&Delete...\tDel", CM_DELETE, 0, NULL},
    {"Re&name...", CM_RENAME, 0, NULL},
    {"Proper&ties...\tAlt+Enter", CM_PROPS, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Run...", CM_RUN, 0, NULL},
    {"-", 0, 0, NULL},
    {"Cr&eate Directory...", CM_MKDIR, 0, NULL},
    {"Searc&h...", CM_SEARCH, 0, NULL},
    {"&Select All\tCtrl+/", CM_SELALL, 0, NULL},
    {"Deselect A&ll\tCtrl+\\", CM_DESELALL, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", CM_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_disk[] = {
    {"&Select Drive...", CM_DRIVE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_tree[] = {
    {"E&xpand One Level\t+", CM_EXP1, 0, NULL},
    {"Expand &Branch\t*", CM_EXPBR, 0, NULL},
    {"Expand &All\tCtrl+*", CM_EXPALL, 0, NULL},
    {"&Collapse Branch\t-", CM_COLLAPSE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_view[] = {
    {"T&ree and Directory", CM_BOTH, 0, NULL},
    {"Tr&ee Only", CM_TREE, 0, NULL},
    {"Directory &Only", CM_DIRONLY, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Name", CM_NAME, 0, NULL},
    {"&All File Details", CM_DETAILS, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Sort by Name", CM_SNAME, 0, NULL},
    {"Sort &by Type", CM_STYPE, 0, NULL},
    {"Sort by Si&ze", CM_SSIZE, 0, NULL},
    {"Sort by &Date", CM_SDATE, 0, NULL},
    {"-", 0, 0, NULL},
    {"Re&fresh\tF5", CM_REFRESH, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About File Manager...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file},
    {"&Disk", 0, 0, m_disk},
    {"&Tree", 0, 0, m_tree},
    {"&View", 0, 0, m_view},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static int g_sort;

/* ------------------------------------------------------------ small helpers */
static int is_rootp(const char *p) { return p[0] && p[1] == ':' && (!p[2] || (p[2] == '\\' && !p[3])); }

static int is_dir(const char *p)
{
    struct ffblk ff;
    if (is_rootp(p)) return fm_drive_ok(toupper(p[0]) - 'A');
    if (strchr(p, '*') || strchr(p, '?')) return 0;
    if (findfirst(p, &ff, FA_DIREC | FA_HIDDEN | FA_SYSTEM | FA_RDONLY | FA_ARCH)) return 0;
    return (ff.ff_attrib & FA_DIREC) != 0;
}

static void parent_dir(char *p)
{
    char *s;
    if (is_rootp(p)) return;
    s = strrchr(p, '\\');
    if (!s) return;
    if (s == p + 2) p[3] = 0; else *s = 0;
}

static void get_free(FM *d)
{
    struct dfree df;
    getdfree(d->drive + 1, &df);
    d->dfok = df.df_sclus != 0xFFFF;
    if (!d->dfok) return;
    d->freek = (unsigned long)df.df_avail * df.df_sclus * df.df_bsec / 1024UL;
    d->totk = (unsigned long)df.df_total * df.df_sclus * df.df_bsec / 1024UL;
}

/* ------------------------------------------------------------ tree */
static void tree_fix(FM *d)
{
    int last[MAXDEPTH], prev[MAXDEPTH], i, k, dep;
    for (k = 0; k < MAXDEPTH; k++) { last[k] = -1; prev[k] = -1; }
    for (i = 0; i < d->ntree; i++) {
        TNODE *n = &d->tree[i];
        dep = n->depth < MAXDEPTH ? n->depth : MAXDEPTH - 1;
        n->parent = dep ? last[dep - 1] : -1;
        n->flags |= TF_LAST;
        if (prev[dep] >= 0) d->tree[prev[dep]].flags &= ~TF_LAST;
        prev[dep] = i;
        for (k = dep + 1; k < MAXDEPTH; k++) prev[k] = -1;
        last[dep] = i;
    }
}

static void node_path(FM *d, int i, char *out)
{
    int chain[MAXDEPTH], n = 0, k;
    while (i >= 0 && n < MAXDEPTH) { chain[n++] = i; i = d->tree[i].parent; }
    sprintf(out, "%c:\\", 'A' + d->drive);
    for (k = n - 2; k >= 0; k--) {
        if (k != n - 2) strcat(out, "\\");
        if (strlen(out) + strlen(d->tree[chain[k]].name) < 78) strcat(out, d->tree[chain[k]].name);
    }
}

static int has_subdirs(const char *path)
{
    struct ffblk ff;
    char spec[96];
    int done;
    path_join(spec, path, "*.*");
    done = findfirst(spec, &ff, FA_DIREC | FA_RDONLY | FA_ARCH);
    while (!done) {
        if ((ff.ff_attrib & FA_DIREC) && ff.ff_name[0] != '.') return 1;
        done = findnext(&ff);
    }
    return 0;
}

static int tree_grow(FM *d, int need)
{
    TNODE *n;
    int nc;
    if (d->ntree + need <= d->tcap) return 1;
    if (d->ntree + need > MAXTREE) return 0;
    nc = d->tcap ? d->tcap : 64;
    while (nc < d->ntree + need) nc *= 2;
    if (nc > MAXTREE) nc = MAXTREE;
    n = (TNODE *)realloc(d->tree, nc * sizeof(TNODE));
    if (!n) return 0;
    d->tree = n;
    d->tcap = nc;
    return 1;
}

static int cmp_name(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* returns 0 when the tree is full */
static int tree_expand(FM *d, int i)
{
    struct ffblk ff;
    char path[96], spec[96], cp[96];
    char (*names)[13] = NULL;
    int n = 0, cap = 0, done, k, ok = 1;
    TNODE *t;
    if (i < 0 || i >= d->ntree || (d->tree[i].flags & TF_EXP)) return 1;
    node_path(d, i, path);
    path_join(spec, path, "*.*");
    done = findfirst(spec, &ff, FA_DIREC | FA_RDONLY | FA_ARCH);
    while (!done) {
        if ((ff.ff_attrib & FA_DIREC) && ff.ff_name[0] != '.') {
            if (n >= cap) {
                char (*nn)[13] = (char (*)[13])realloc(names, (cap ? cap * 2 : 32) * 13);
                if (!nn) break;
                names = nn;
                cap = cap ? cap * 2 : 32;
            }
            strcpy(names[n++], ff.ff_name);
        }
        done = findnext(&ff);
    }
    if (n && !tree_grow(d, n)) ok = 0;
    if (n && ok) {
        qsort(names, n, 13, cmp_name);
        memmove(&d->tree[i + 1 + n], &d->tree[i + 1], (d->ntree - i - 1) * sizeof(TNODE));
        for (k = 0; k < n; k++) {
            t = &d->tree[i + 1 + k];
            strcpy(t->name, names[k]);
            t->depth = d->tree[i].depth + 1;
            path_join(cp, path, names[k]);
            t->flags = has_subdirs(cp) ? TF_SUB : 0;
            t->parent = i;
        }
        d->ntree += n;
        if (d->tsel > i) d->tsel += n;
        d->tree[i].flags |= TF_EXP | TF_SUB;
    } else if (!n) {
        d->tree[i].flags &= ~TF_SUB;
        d->tree[i].flags |= TF_EXP;
    }
    if (names) free(names);
    tree_fix(d);
    return ok;
}

/* returns 1 if the selected node was inside the collapsed branch */
static int tree_collapse(FM *d, int i)
{
    int j = i + 1, n, r = 0;
    if (i < 0 || i >= d->ntree) return 0;
    while (j < d->ntree && d->tree[j].depth > d->tree[i].depth) j++;
    n = j - i - 1;
    if (d->tsel > i && d->tsel < j) { d->tsel = i; r = 1; }
    else if (d->tsel >= j) d->tsel -= n;
    if (n) memmove(&d->tree[i + 1], &d->tree[j], (d->ntree - j) * sizeof(TNODE));
    d->ntree -= n;
    d->tree[i].flags &= ~TF_EXP;
    tree_fix(d);
    return r;
}

static int tree_expand_branch(FM *d, int i)
{
    int k = i;
    while (k < d->ntree && (k == i || d->tree[k].depth > d->tree[i].depth)) {
        if ((d->tree[k].flags & TF_SUB) && !(d->tree[k].flags & TF_EXP))
            if (!tree_expand(d, k)) return 0;
        k++;
    }
    return 1;
}

static void tree_reset(FM *d)
{
    char p[8];
    d->ntree = 0;
    if (!tree_grow(d, 1)) return;
    sprintf(d->tree[0].name, "%c:", 'A' + d->drive);
    d->tree[0].depth = 0;
    d->tree[0].parent = -1;
    sprintf(p, "%c:\\", 'A' + d->drive);
    d->tree[0].flags = has_subdirs(p) ? TF_SUB : 0;
    d->ntree = 1;
    d->tsel = 0;
    d->ttop = 0;
    tree_fix(d);
    tree_expand(d, 0);
}

/* finds (expanding on the way) the node of path; returns the deepest existing node */
static int tree_find(FM *d, const char *path, int *exact)
{
    int node = 0, j, found;
    char comp[16];
    const char *p = path + 3;
    *exact = 1;
    if (!d->ntree) { *exact = 0; return -1; }
    while (*p) {
        int k = 0;
        while (*p == '\\') p++;
        while (*p && *p != '\\' && k < 15) comp[k++] = *p++;
        comp[k] = 0;
        if (!k) break;
        if (!(d->tree[node].flags & TF_EXP)) tree_expand(d, node);
        found = -1;
        for (j = node + 1; j < d->ntree && d->tree[j].depth > d->tree[node].depth; j++)
            if (d->tree[j].depth == d->tree[node].depth + 1 && !str_icmp(d->tree[j].name, comp)) { found = j; break; }
        if (found < 0) { *exact = 0; return node; }
        node = found;
    }
    return node;
}

static void tree_reload(FM *d)
{
    char **list;
    char p[96];
    int n = 0, i, ex;
    list = (char **)malloc(100 * sizeof(char *));
    if (list)
        for (i = 0; i < d->ntree && n < 100; i++)
            if ((d->tree[i].flags & TF_EXP) && i) {
                node_path(d, i, p);
                list[n] = (char *)malloc(strlen(p) + 1);
                if (!list[n]) break;
                strcpy(list[n++], p);
            }
    tree_reset(d);
    for (i = 0; i < n; i++) {
        int k = tree_find(d, list[i], &ex);
        if (ex && k >= 0) tree_expand(d, k);
        free(list[i]);
    }
    if (list) free(list);
    d->tsel = tree_find(d, d->dir, &ex);
    if (d->tsel < 0) d->tsel = 0;
    if (!ex) node_path(d, d->tsel, d->dir);
}

/* ------------------------------------------------------------ directory contents */
static int ent_kind(FENT *e)
{
    if (!strcmp(e->name, "..")) return 0;
    if (e->attr & FA_DIREC) return 1;
    return 2;
}

static int cmp_ent(const void *pa, const void *pb)
{
    FENT *a = (FENT *)pa, *b = (FENT *)pb;
    int ka = ent_kind(a), kb = ent_kind(b), r;
    const char *ea, *eb;
    if (ka != kb) return ka - kb;
    if (ka == 2) {
        switch (g_sort) {
        case 1:
            ea = strchr(a->name, '.'); eb = strchr(b->name, '.');
            r = strcmp(ea ? ea : "", eb ? eb : "");
            if (r) return r;
            break;
        case 2:
            if (a->size != b->size) return a->size > b->size ? -1 : 1;
            break;
        case 3:
            if (a->date != b->date) return a->date > b->date ? -1 : 1;
            if (a->time != b->time) return a->time > b->time ? -1 : 1;
            break;
        }
    }
    return strcmp(a->name, b->name);
}

static IMAGE *ent_icon(FENT *e)
{
    char x[8];
    if (!strcmp(e->name, "..")) return sysbmp("UPDIR");
    if (e->attr & FA_DIREC) return sysbmp("FOLDER");
    if (fm_isprog(e->name)) return sysbmp("EXEFILE");
    path_ext(x, e->name);
    if (!strcmp(x, "TXT") || !strcmp(x, "INI") || !strcmp(x, "BMP") || !strcmp(x, "WRI") || !strcmp(x, "DOC") ||
        !strcmp(x, "CAL") || !strcmp(x, "LOG") || !strcmp(x, "C") || !strcmp(x, "H") || !strcmp(x, "CFG") ||
        !strcmp(x, "SCR") || !strcmp(x, "ME") || !strcmp(x, "HLP") || !strcmp(x, "ASM") || !strcmp(x, "PAS") ||
        !strcmp(x, "SYS") || !strcmp(x, "MAK"))
        return sysbmp("DOCFILE");
    return sysbmp("FILE");
}

static void read_dir(FM *d, const char *keep)
{
    struct ffblk ff;
    char spec[96], lw[16];
    int done, i, maxw = 0;
    FENT *e;
    wm_busy(1);
    d->nent = 0;
    d->nfiles = 0;
    d->fbytes = 0;
    path_join(spec, d->dir, "*.*");
    done = findfirst(spec, &ff, FA_DIREC | FA_RDONLY | FA_ARCH);
    while (!done) {
        if (strcmp(ff.ff_name, ".") && (strcmp(ff.ff_name, "..") || !is_rootp(d->dir))) {
            if (d->nent >= d->ecap) {
                int nc = d->ecap ? d->ecap * 2 : 64;
                FENT *ne;
                if (nc > MAXENT) nc = MAXENT;
                if (d->nent >= nc) break;
                ne = (FENT *)realloc(d->ent, nc * sizeof(FENT));
                if (!ne) break;
                d->ent = ne;
                d->ecap = nc;
            }
            e = &d->ent[d->nent++];
            strcpy(e->name, ff.ff_name);
            e->attr = ff.ff_attrib;
            e->sel = 0;
            e->size = ff.ff_fsize;
            e->date = ff.ff_fdate;
            e->time = ff.ff_ftime;
            if (!(e->attr & FA_DIREC)) { d->nfiles++; d->fbytes += e->size; }
            str_ncpy(lw, e->name, 16);
            strlwr(lw);
            i = t_width(FNT_SYSTEM, lw);
            if (i > maxw) maxw = i;
        }
        done = findnext(&ff);
    }
    g_sort = d->sort;
    if (d->nent > 1) qsort(d->ent, d->nent, sizeof(FENT), cmp_ent);
    d->colw = 16 + 4 + maxw + 14;
    if (d->colw < 80) d->colw = 80;
    d->cur = d->anchor = 0;
    d->dtop = 0;
    if (keep && keep[0])
        for (i = 0; i < d->nent; i++)
            if (!str_icmp(d->ent[i].name, keep)) { d->cur = d->anchor = i; break; }
    if (keep && keep[0] && d->nent && d->pane == 1) d->ent[d->cur].sel = 1;
    get_free(d);
    wm_busy(0);
}

/* ------------------------------------------------------------ layout */
static void layout(WINDOW *w, FM *d, LAY *L)
{
    int rows, vc;
    L->cw = wm_cw(w);
    L->ch = wm_ch(w);
    L->pt = DRV_H + 1 + LBL_H + 1;
    L->ph = L->ch - STAT_H - L->pt;
    if (L->ph < ROW + 2) L->ph = ROW + 2;
    if (d->mode == 1) { L->tw = L->cw; L->sx = -1; L->dx = L->cw; L->dw = 0; }
    else if (d->mode == 2) { L->tw = 0; L->sx = -1; L->dx = 0; L->dw = L->cw; }
    else {
        if (d->split > L->cw - 60) d->split = L->cw - 60;
        if (d->split < 60) d->split = 60;
        L->tw = d->split; L->sx = d->split; L->dx = d->split + 4; L->dw = L->cw - L->dx;
        if (L->dw < 1) L->dw = 1;
    }
    L->trows = (L->ph - 2) / ROW;
    if (L->trows < 1) L->trows = 1;
    L->tsbv = L->tw > 0 && d->ntree > L->trows;
    L->hsb = L->vsb = 0;
    rows = (L->ph - 2) / ROW;
    if (rows < 1) rows = 1;
    if (d->details) {
        L->drows = rows;
        L->vsb = d->nent > rows;
        L->ncols = 1;
        L->dvis = rows;
    } else {
        vc = L->dw / d->colw;
        if (vc < 1) vc = 1;
        L->ncols = (d->nent + rows - 1) / rows;
        if (L->ncols > vc) {
            L->hsb = 1;
            rows = (L->ph - 2 - 16) / ROW;
            if (rows < 1) rows = 1;
            L->ncols = (d->nent + rows - 1) / rows;
        }
        L->drows = rows;
        L->dvis = vc;
    }
    d->tsb.min = 0; d->tsb.max = d->ntree - L->trows; if (d->tsb.max < 0) d->tsb.max = 0;
    if (d->ttop > d->tsb.max) d->ttop = d->tsb.max;
    if (d->ttop < 0) d->ttop = 0;
    d->tsb.pos = d->ttop; d->tsb.page = L->trows;
    d->dsb.min = 0;
    d->dsb.max = d->details ? d->nent - L->drows : L->ncols - L->dvis;
    if (d->dsb.max < 0) d->dsb.max = 0;
    if (d->dtop > d->dsb.max) d->dtop = d->dsb.max;
    if (d->dtop < 0) d->dtop = 0;
    d->dsb.pos = d->dtop;
    d->dsb.page = d->details ? L->drows : L->dvis;
}

static void tree_vis(WINDOW *w, FM *d)
{
    LAY L;
    layout(w, d, &L);
    if (d->tsel < d->ttop) d->ttop = d->tsel;
    if (d->tsel >= d->ttop + L.trows) d->ttop = d->tsel - L.trows + 1;
    layout(w, d, &L);
}

static void dir_vis(WINDOW *w, FM *d)
{
    LAY L;
    int p;
    layout(w, d, &L);
    if (!d->nent) return;
    p = d->details ? d->cur : d->cur / L.drows;
    if (p < d->dtop) d->dtop = p;
    if (p >= d->dtop + L.dvis) d->dtop = p - L.dvis + 1;
    layout(w, d, &L);
}

static void inval_tree(WINDOW *w, FM *d)
{
    LAY L;
    layout(w, d, &L);
    if (L.tw) wm_invalrect(w, 0, L.pt - 1, L.tw, L.ph + 2);
    wm_invalrect(w, 0, L.ch - STAT_H, L.cw, STAT_H);
}

static void inval_dir(WINDOW *w, FM *d)
{
    LAY L;
    layout(w, d, &L);
    if (L.dw) wm_invalrect(w, L.dx, L.pt - 1, L.dw, L.ph + 2);
    wm_invalrect(w, 0, L.ch - STAT_H, L.cw, STAT_H);
}

/* ------------------------------------------------------------ painting */
static int has_focus(WINDOW *w, FM *d, int pane) { return w == active && d->pane == pane; }

static void paint_drives(WINDOW *w, FM *d, LAY *L)
{
    int i, x, tc = SYSC(SC_WINDOWTEXT);
    char s[4];
    if (!g_visible(0, 0, L->cw, DRV_H + 1)) return;
    g_fill(0, 0, L->cw, DRV_H, SYSC(SC_WINDOW));
    g_hline(0, DRV_H, L->cw, SYSC(SC_WINDOWFRAME));
    for (i = 0; i < d->ndrv; i++) {
        x = 8 + i * 40;
        g_image(sysbmp(d->drv[i] < 2 ? "FLOPPY" : "DRIVE"), x, 6);
        s[0] = 'a' + d->drv[i]; s[1] = 0;
        g_text(x + 19, 4, s, FNT_SYSTEM | FS_BOLD, tc);
        if (d->drv[i] == d->drive) g_rect(x - 3, 2, 34, 22, tc);
        if (has_focus(w, d, 2) && i == d->dfocus) g_focusrect(x - 1, 4, 30, 18);
    }
}

static void paint_label(FM *d, LAY *L)
{
    char s[100], lw[96];
    int y = DRV_H + 1;
    if (!g_visible(0, y, L->cw, LBL_H + 1)) return;
    g_fill(0, y, L->cw, LBL_H, SYSC(SC_WINDOW));
    g_hline(0, y + LBL_H, L->cw, SYSC(SC_WINDOWFRAME));
    if (d->label[0]) sprintf(s, "%c: [%s]", 'A' + d->drive, d->label);
    else sprintf(s, "%c:", 'A' + d->drive);
    g_text(6, y + 2, s, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
    if (L->dw > 0 && d->mode == 0) {
        GSTATE gs;
        path_join(lw, d->dir, "*.*");
        g_save(&gs);
        g_cliprel(L->dx, y, L->dw, LBL_H);
        g_text(L->dx + 6, y + 2, lw, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_restore(&gs);
    } else if (d->mode == 2) {
        path_join(lw, d->dir, "*.*");
        g_text(6 + t_width(FNT_SYSTEM, s) + 24, y + 2, lw, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
    }
}

static void paint_sign(int x, int y, int plus)
{
    g_fill(x + 5, y + 5, 7, 7, C_WHITE);
    g_rect(x + 5, y + 5, 7, 7, C_BLACK);
    g_hline(x + 7, y + 8, 3, C_BLACK);
    if (plus) g_vline(x + 8, y + 7, 3, C_BLACK);
}

static void paint_tree(WINDOW *w, FM *d, LAY *L)
{
    int k, i, y, x, p, lx, aw, tc, foc = has_focus(w, d, 0), lc = SYSC(SC_WINDOWTEXT);
    char nm[16];
    GSTATE gs;
    TNODE *n;
    if (!L->tw || !g_visible(0, L->pt, L->tw, L->ph)) return;
    aw = L->tw - (L->tsbv ? 16 : 0);
    g_save(&gs);
    g_cliprel(0, L->pt, aw, L->ph);
    g_fill(0, L->pt, aw, L->ph, SYSC(SC_WINDOW));
    for (k = 0; k <= L->trows; k++) {
        i = d->ttop + k;
        if (i >= d->ntree) break;
        y = L->pt + 1 + k * ROW;
        if (!g_visible(0, y, aw, ROW)) continue;
        n = &d->tree[i];
        x = 4 + n->depth * 16;
        for (p = i; p >= 0 && d->tree[p].depth >= 1; p = d->tree[p].parent) {
            lx = 12 + (d->tree[p].depth - 1) * 16;
            if (p == i) {
                g_vline(lx, y, (n->flags & TF_LAST) ? ROW / 2 + 1 : ROW, lc);
                g_hline(lx, y + ROW / 2, x - lx - 1, lc);
            } else if (!(d->tree[p].flags & TF_LAST)) g_vline(lx, y, ROW, lc);
        }
        g_image(sysbmp(i == d->tsel ? "FOLDOPEN" : "FOLDER"), x, y + 2);
        if (n->flags & TF_SUB) paint_sign(x, y + 1, !(n->flags & TF_EXP));
        if (i == 0) sprintf(nm, "%c:\\", 'a' + d->drive);
        else { str_ncpy(nm, n->name, 16); strlwr(nm); }
        tc = SYSC(SC_WINDOWTEXT);
        if (i == d->tsel) {
            int tw = t_width(FNT_SYSTEM, nm) + 4;
            if (foc) { g_fill(x + 19, y, tw, ROW, SYSC(SC_HIGHLIGHT)); tc = SYSC(SC_HIGHLIGHTTEXT); }
            else g_rect(x + 19, y, tw, ROW, SYSC(SC_WINDOWTEXT));
            g_text(x + 21, y + 1, nm, FNT_SYSTEM, tc);
            if (foc) g_focusrect(x + 19, y, tw, ROW);
        } else g_text(x + 21, y + 1, nm, FNT_SYSTEM, tc);
    }
    g_restore(&gs);
    if (L->tsbv) sb_paint(L->tw - 16, L->pt - 1, L->ph + 2, 1, &d->tsb, d->sbtrack == 1 ? sb_cur_part : 0);
}

static void fmt_date(unsigned dt, char *b)
{
    sprintf(b, "%d/%d/%02d", (dt >> 5) & 15, dt & 31, (((dt >> 9) & 127) + 80) % 100);
}

static void fmt_time(unsigned t, char *b)
{
    int h = (t >> 11) & 31;
    sprintf(b, "%d:%02d:%02d%s", h % 12 ? h % 12 : 12, (t >> 5) & 63, (t & 31) * 2, h < 12 ? "am" : "pm");
}

static void paint_entry(WINDOW *w, FM *d, LAY *L, int i, int x, int y, int full)
{
    FENT *e = &d->ent[i];
    char nm[16], b[24];
    int tc = SYSC(SC_WINDOWTEXT), tw, hw;
    str_ncpy(nm, e->name, 16);
    strlwr(nm);
    g_image(ent_icon(e), x, y + 1);
    tw = t_width(FNT_SYSTEM, nm) + 4;
    hw = full ? 392 - 19 : tw;
    if (e->sel) { g_fill(x + 18, y, hw, ROW, SYSC(SC_HIGHLIGHT)); tc = SYSC(SC_HIGHLIGHTTEXT); }
    g_text(x + 20, y + 1, nm, FNT_SYSTEM, tc);
    if (full && strcmp(e->name, "..")) {
        if (!(e->attr & FA_DIREC)) {
            fm_fmtnum(e->size, b);
            g_text(x + 176 - t_width(FNT_SYSTEM, b), y + 1, b, FNT_SYSTEM, tc);
        }
        fmt_date(e->date, b);
        g_text(x + 256 - t_width(FNT_SYSTEM, b), y + 1, b, FNT_SYSTEM, tc);
        fmt_time(e->time, b);
        g_text(x + 342 - t_width(FNT_SYSTEM, b), y + 1, b, FNT_SYSTEM, tc);
        b[0] = 0;
        if (e->attr & FA_RDONLY) strcat(b, "r");
        if (e->attr & FA_HIDDEN) strcat(b, "h");
        if (e->attr & FA_SYSTEM) strcat(b, "s");
        if (e->attr & FA_ARCH) strcat(b, "a");
        g_text(x + 354, y + 1, b, FNT_SYSTEM, tc);
    }
    if (i == d->cur && has_focus(w, d, 1)) g_focusrect(x + 18, y, hw, ROW);
    (void)L;
}

static void paint_dir(WINDOW *w, FM *d, LAY *L)
{
    int aw, ah, c, r, i, x, y;
    GSTATE gs;
    if (!L->dw || !g_visible(L->dx, L->pt, L->dw, L->ph)) return;
    aw = L->dw - (L->vsb ? 16 : 0);
    ah = L->ph - (L->hsb ? 16 : 0);
    g_save(&gs);
    g_cliprel(L->dx, L->pt, aw, ah);
    g_fill(L->dx, L->pt, aw, ah, SYSC(SC_WINDOW));
    if (d->details) {
        for (r = 0; r <= L->drows; r++) {
            i = d->dtop + r;
            if (i >= d->nent) break;
            y = L->pt + 1 + r * ROW;
            if (g_visible(L->dx, y, aw, ROW)) paint_entry(w, d, L, i, L->dx + 3, y, 1);
        }
    } else {
        for (c = d->dtop; c <= d->dtop + L->dvis && c < L->ncols; c++) {
            x = L->dx + 3 + (c - d->dtop) * d->colw;
            if (!g_visible(x, L->pt, d->colw, ah)) continue;
            for (r = 0; r < L->drows; r++) {
                i = c * L->drows + r;
                if (i >= d->nent) break;
                y = L->pt + 1 + r * ROW;
                if (g_visible(x, y, d->colw, ROW)) paint_entry(w, d, L, i, x, y, 0);
            }
        }
    }
    if (!d->nent) g_text(L->dx + 8, L->pt + 4, "No files found.", FNT_SYSTEM, SYSC(SC_GRAYTEXT));
    g_restore(&gs);
    if (L->vsb) sb_paint(L->cw - 17, L->pt - 1, L->ph + 2, 1, &d->dsb, d->sbtrack == 2 ? sb_cur_part : 0);
    if (L->hsb) sb_paint(L->dx - 1, L->ch - STAT_H - 16, L->dw + 1, 0, &d->dsb, d->sbtrack == 2 ? sb_cur_part : 0);
}

static void paint_status(FM *d, LAY *L)
{
    int y = L->ch - STAT_H, i, n = 0, half = L->cw / 2;
    unsigned long sb = 0;
    char a[80], b[80], n1[16], n2[16];
    GSTATE gs;
    if (!g_visible(0, y, L->cw, STAT_H)) return;
    g_hline(0, y, L->cw, SYSC(SC_WINDOWFRAME));
    g_fill(0, y + 1, L->cw, STAT_H - 1, SYSC(SC_BTNFACE));
    for (i = 0; i < d->nent; i++) if (d->ent[i].sel && strcmp(d->ent[i].name, "..")) { n++; sb += d->ent[i].size; }
    if (d->pane == 0 || d->mode == 1) {
        if (d->dfok) {
            fm_fmtnum(d->freek, n1); fm_fmtnum(d->totk, n2);
            sprintf(a, "%c: %sKB free,  %sKB total", 'A' + d->drive, n1, n2);
        } else sprintf(a, "%c:", 'A' + d->drive);
    } else {
        fm_fmtnum(sb, n1);
        sprintf(a, "Selected %d file(s) (%s bytes)", n, n1);
    }
    fm_fmtnum(d->fbytes, n2);
    sprintf(b, "Total %d file(s) (%s bytes)", d->nfiles, n2);
    g_bevel(3, y + 3, half - 6, STAT_H - 5, 0, 1);
    g_hline(3, y + STAT_H - 3, half - 6, SYSC(SC_BTNHIGHLIGHT));
    g_vline(half - 4, y + 3, STAT_H - 5, SYSC(SC_BTNHIGHLIGHT));
    g_bevel(half + 3, y + 3, L->cw - half - 6, STAT_H - 5, 0, 1);
    g_hline(half + 3, y + STAT_H - 3, L->cw - half - 6, SYSC(SC_BTNHIGHLIGHT));
    g_vline(L->cw - 4, y + 3, STAT_H - 5, SYSC(SC_BTNHIGHLIGHT));
    g_save(&gs);
    g_cliprel(5, y + 4, half - 10, STAT_H - 7);
    g_text(7, y + 4, a, FNT_SYSTEM, SYSC(SC_BTNTEXT));
    g_restore(&gs);
    g_save(&gs);
    g_cliprel(half + 5, y + 4, L->cw - half - 10, STAT_H - 7);
    g_text(half + 7, y + 4, b, FNT_SYSTEM, SYSC(SC_BTNTEXT));
    g_restore(&gs);
}

static void paint(WINDOW *w, FM *d)
{
    LAY L;
    layout(w, d, &L);
    paint_drives(w, d, &L);
    paint_label(d, &L);
    paint_tree(w, d, &L);
    if (L.sx >= 0 && g_visible(L.sx, L.pt, 4, L.ph)) {
        g_vline(L.sx, L.pt, L.ph, SYSC(SC_WINDOWFRAME));
        g_fill(L.sx + 1, L.pt, 2, L.ph, SYSC(SC_BTNFACE));
        g_vline(L.sx + 3, L.pt, L.ph, SYSC(SC_WINDOWFRAME));
    }
    paint_dir(w, d, &L);
    paint_status(d, &L);
}

/* ------------------------------------------------------------ navigation */
static void select_node(WINDOW *w, FM *d, int i, const char *keep)
{
    if (i < 0) i = 0;
    if (i >= d->ntree) i = d->ntree - 1;
    d->tsel = i;
    node_path(d, i, d->dir);
    tree_vis(w, d);
    read_dir(d, keep);
    dir_vis(w, d);
    wm_invalidate(w);
}

static void go_dir(WINDOW *w, FM *d, const char *path, const char *keep)
{
    int ex, i;
    wm_busy(1);
    i = tree_find(d, path, &ex);
    wm_busy(0);
    select_node(w, d, i, keep);
}

static void go_up(WINDOW *w, FM *d)
{
    char p[80], leaf[16];
    if (is_rootp(d->dir)) return;
    str_ncpy(leaf, path_file(d->dir), 16);
    str_ncpy(p, d->dir, 80);
    parent_dir(p);
    go_dir(w, d, p, leaf);
}

static int set_drive(WINDOW *w, FM *d, int drv)
{
    char p[80], m[120];
    int i;
    if (!fm_drive_ok(drv)) {
        sprintf(m, "There is no disk in drive %c:, or the drive is not ready.\n\nInsert a disk and try again.", 'A' + drv);
        msgbox(w, m, "File Manager", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    wm_busy(1);
    sprintf(p, "%c:\\", 'A' + drv);
    if (getcurdir(drv + 1, p + 3)) p[3] = 0;
    str_upper(p);
    if (!is_dir(p)) p[3] = 0;
    d->drive = drv;
    str_ncpy(d->dir, p, 80);
    fm_label(drv, d->label);
    for (i = 0; i < d->ndrv; i++) if (d->drv[i] == drv) d->dfocus = i;
    tree_reset(d);
    wm_busy(0);
    go_dir(w, d, p, NULL);
    return 1;
}

static void refresh(WINDOW *w, FM *d, int flags)
{
    char keep[16];
    keep[0] = 0;
    if (d->nent && d->cur < d->nent) strcpy(keep, d->ent[d->cur].name);
    wm_busy(1);
    if (flags & FMF_DIRS) { tree_reload(d); fm_label(d->drive, d->label); }
    if (!is_dir(d->dir)) {
        while (!is_rootp(d->dir) && !is_dir(d->dir)) parent_dir(d->dir);
        tree_reload(d);
    }
    wm_busy(0);
    select_node(w, d, d->tsel, keep);
}

static void clear_sel(FM *d) { int i; for (i = 0; i < d->nent; i++) d->ent[i].sel = 0; }

static void sel_range(FM *d, int a, int b)
{
    int i;
    if (a > b) { i = a; a = b; b = i; }
    for (i = a; i <= b && i < d->nent; i++) if (i >= 0) d->ent[i].sel = 1;
}

/* space separated selection for the file commands ("" = nothing) */
static void build_sel(FM *d, char *buf, int max)
{
    int i, n;
    buf[0] = 0;
    if (d->pane == 1 && d->mode != 1) {
        for (i = 0; i < d->nent; i++) {
            if (!d->ent[i].sel || !strcmp(d->ent[i].name, "..")) continue;
            n = strlen(buf);
            if (n + 14 >= max) break;
            if (n) strcat(buf, " ");
            strcat(buf, d->ent[i].name);
        }
    } else if (!is_rootp(d->dir)) str_ncpy(buf, d->dir, max);
}

static void open_entry(WINDOW *w, FM *d, int i)
{
    FENT *e;
    char p[96];
    if (i < 0 || i >= d->nent) return;
    e = &d->ent[i];
    if (!strcmp(e->name, "..")) { go_up(w, d); return; }
    path_join(p, d->dir, e->name);
    if (e->attr & FA_DIREC) { go_dir(w, d, p, NULL); return; }
    fm_launch(p);
}

static void toggle_node(WINDOW *w, FM *d, int i)
{
    if (i < 0 || i >= d->ntree) return;
    if (d->tree[i].flags & TF_EXP) {
        if (d->ntree > i + 1 && d->tree[i + 1].depth > d->tree[i].depth) {
            if (tree_collapse(d, i)) select_node(w, d, d->tsel, NULL);
        } else d->tree[i].flags &= ~(TF_EXP | TF_SUB);
    } else if (d->tree[i].flags & TF_SUB) {
        wm_busy(1);
        if (!tree_expand(d, i)) msgbox(w, "The directory tree is too large to be expanded completely.", "File Manager", MB_OK | MB_ICONEXCLAM);
        wm_busy(0);
    }
    tree_vis(w, d);
    inval_tree(w, d);
}

static void set_pane(WINDOW *w, FM *d, int p)
{
    if (d->mode == 1 && p == 1) p = 0;
    if (d->mode == 2 && p == 0) p = 1;
    if (p == d->pane) return;
    d->pane = p;
    wm_invalidate(w);
}

/* ------------------------------------------------------------ commands */
static void do_command(WINDOW *w, FM *d, int id)
{
    char *sel, p[96];
    int r, i, ex;
    switch (id) {
    case CM_OPEN:
        if (d->pane == 1) open_entry(w, d, d->cur);
        else if (d->pane == 0) toggle_node(w, d, d->tsel);
        else set_drive(w, d, d->drv[d->dfocus]);
        return;
    case CM_MOVE: case CM_COPY: case CM_DELETE: case CM_RENAME:
        sel = (char *)malloc(512);
        if (!sel) return;
        build_sel(d, sel, 512);
        if (id == CM_MOVE || id == CM_COPY) r = fm_copymove(w, d->dir, sel, id == CM_MOVE);
        else if (id == CM_DELETE) r = fm_delete(w, d->dir, sel);
        else r = fm_rename(w, d->dir, sel);
        free(sel);
        if (r && wm_isvalid(w)) refresh(w, d, r);
        return;
    case CM_PROPS:
        if (d->pane == 1 && d->nent && strcmp(d->ent[d->cur].name, "..")) path_join(p, d->dir, d->ent[d->cur].name);
        else if (!is_rootp(d->dir)) str_ncpy(p, d->dir, 96);
        else { msgbox(w, "Select a file or directory first.", "Properties", MB_OK | MB_ICONINFO); return; }
        if (fm_props(w, p) && wm_isvalid(w)) refresh(w, d, FMF_FILES);
        return;
    case CM_RUN:
        p[0] = 0;
        if (d->pane == 1 && d->nent && !(d->ent[d->cur].attr & FA_DIREC) && fm_isprog(d->ent[d->cur].name)) path_join(p, d->dir, d->ent[d->cur].name);
        if (inputbox(w, "Run", "&Command Line:", p, 96) == IDOK && wm_isvalid(w) && p[0]) app_run(p, d->dir);
        return;
    case CM_MKDIR:
        r = fm_mkdir(w, d->dir, p);
        if (r && wm_isvalid(w)) {
            refresh(w, d, r);
            i = tree_find(d, d->dir, &ex);
            if (i >= 0 && !(d->tree[i].flags & TF_EXP)) { tree_expand(d, i); inval_tree(w, d); }
        }
        return;
    case CM_SEARCH:
        r = fm_search(w, d->dir, p);
        if (!r || !wm_isvalid(w)) return;
        if (r == 11) { if (is_dir(p)) go_dir(w, d, p, NULL); else fm_launch(p); }
        else {
            char dir[96], leaf[16];
            str_ncpy(dir, p, 96);
            str_ncpy(leaf, path_file(dir), 16);
            parent_dir(dir);
            if (toupper(dir[0]) - 'A' != d->drive && !set_drive(w, d, toupper(dir[0]) - 'A')) return;
            go_dir(w, d, dir, leaf);
            if (d->nent && !str_icmp(d->ent[d->cur].name, leaf)) { clear_sel(d); d->ent[d->cur].sel = 1; }
            set_pane(w, d, 1);
            dir_vis(w, d);
            wm_invalidate(w);
        }
        return;
    case CM_SELALL: case CM_DESELALL:
        for (i = 0; i < d->nent; i++) d->ent[i].sel = (id == CM_SELALL) && strcmp(d->ent[i].name, "..");
        if (id == CM_SELALL) set_pane(w, d, 1);
        inval_dir(w, d);
        return;
    case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return;
    case CM_DRIVE:
        r = fm_seldrive(w, d->drv, d->ndrv, d->dfocus);
        if (r >= 0 && wm_isvalid(w)) set_drive(w, d, d->drv[r]);
        return;
    case CM_EXP1:
        if (!(d->tree[d->tsel].flags & TF_EXP)) toggle_node(w, d, d->tsel);
        return;
    case CM_EXPBR: case CM_EXPALL:
        wm_busy(1);
        r = tree_expand_branch(d, id == CM_EXPALL ? 0 : d->tsel);
        wm_busy(0);
        if (!r) msgbox(w, "The directory tree is too large to be expanded completely.", "File Manager", MB_OK | MB_ICONEXCLAM);
        tree_vis(w, d);
        inval_tree(w, d);
        return;
    case CM_COLLAPSE:
        if (d->tree[d->tsel].flags & TF_EXP) toggle_node(w, d, d->tsel);
        return;
    case CM_BOTH: case CM_TREE: case CM_DIRONLY:
        d->mode = id - CM_BOTH;
        if (d->mode == 1 && d->pane == 1) d->pane = 0;
        if (d->mode == 2 && d->pane == 0) d->pane = 1;
        tree_vis(w, d);
        dir_vis(w, d);
        wm_invalidate(w);
        return;
    case CM_NAME: case CM_DETAILS:
        d->details = id == CM_DETAILS;
        d->dtop = 0;
        dir_vis(w, d);
        wm_invalidate(w);
        return;
    case CM_SNAME: case CM_STYPE: case CM_SSIZE: case CM_SDATE: {
        char keep[16];
        keep[0] = 0;
        if (d->nent) strcpy(keep, d->ent[d->cur].name);
        d->sort = id - CM_SNAME;
        g_sort = d->sort;
        if (d->nent > 1) qsort(d->ent, d->nent, sizeof(FENT), cmp_ent);
        for (i = 0; i < d->nent; i++) if (!strcmp(d->ent[i].name, keep)) d->cur = d->anchor = i;
        dir_vis(w, d);
        inval_dir(w, d);
        return;
    }
    case CM_REFRESH:
        refresh(w, d, FMF_DIRS | FMF_FILES);
        return;
    case CM_ABOUT:
        aboutbox(w, "File Manager", "Manage files and directories: copy, move, delete, rename and search.", w->icon);
        return;
    }
}

/* ------------------------------------------------------------ keyboard */
static int tree_key(WINDOW *w, FM *d, int key)
{
    LAY L;
    int ni = d->tsel, k, n;
    layout(w, d, &L);
    switch (key) {
    case K_UP: ni--; break;
    case K_DOWN: ni++; break;
    case K_PGUP: ni -= L.trows; break;
    case K_PGDN: ni += L.trows; break;
    case K_HOME: ni = 0; break;
    case K_END: ni = d->ntree - 1; break;
    case K_LEFT: if (d->tree[ni].parent >= 0) ni = d->tree[ni].parent; break;
    case K_RIGHT:
        if (d->tree[ni].flags & TF_SUB) {
            if (!(d->tree[ni].flags & TF_EXP)) toggle_node(w, d, ni);
            if (ni + 1 < d->ntree && d->tree[ni + 1].depth > d->tree[ni].depth) ni++;
        }
        break;
    case '+': do_command(w, d, CM_EXP1); return 1;
    case '-': do_command(w, d, CM_COLLAPSE); return 1;
    case '*': do_command(w, d, CM_EXPBR); return 1;
    case K_ENTER: toggle_node(w, d, d->tsel); return 1;
    default:
        if (key > ' ' && key < 127 && isalnum(key)) {
            n = d->ntree;
            for (k = 1; k <= n; k++) {
                int j = (d->tsel + k) % n;
                if (toupper((unsigned char)d->tree[j].name[0]) == toupper(key) && j) { ni = j; break; }
            }
            break;
        }
        return 0;
    }
    if (ni < 0) ni = 0;
    if (ni >= d->ntree) ni = d->ntree - 1;
    if (ni != d->tsel) select_node(w, d, ni, NULL);
    return 1;
}

static int dir_key(WINDOW *w, FM *d, int key, int shift)
{
    LAY L;
    int ni = d->cur, k, n = d->nent, page;
    layout(w, d, &L);
    page = d->details ? L.drows : L.drows * L.dvis;
    switch (key) {
    case K_UP: ni--; break;
    case K_DOWN: ni++; break;
    case K_LEFT: if (d->details) return 1; ni -= L.drows; break;
    case K_RIGHT: if (d->details) return 1; ni += L.drows; break;
    case K_PGUP: ni -= page; break;
    case K_PGDN: ni += page; break;
    case K_HOME: ni = 0; break;
    case K_END: ni = n - 1; break;
    case K_ENTER: open_entry(w, d, d->cur); return 1;
    case ' ':
        if (n) { d->ent[d->cur].sel = !d->ent[d->cur].sel; d->anchor = d->cur; inval_dir(w, d); }
        return 1;
    default:
        if (key > ' ' && key < 127 && isalnum(key) && n) {
            for (k = 1; k <= n; k++) {
                int j = (d->cur + k) % n;
                if (toupper((unsigned char)d->ent[j].name[0]) == toupper(key)) { ni = j; break; }
            }
            shift = 0;
            break;
        }
        return 0;
    }
    if (!n) return 1;
    if (ni < 0) ni = 0;
    if (ni >= n) ni = n - 1;
    if (shift & KS_SHIFT) { if (!(shift & KS_CTRL)) clear_sel(d); sel_range(d, d->anchor, ni); }
    else if (!(shift & KS_CTRL)) { clear_sel(d); d->ent[ni].sel = 1; d->anchor = ni; }
    d->cur = ni;
    dir_vis(w, d);
    inval_dir(w, d);
    return 1;
}

static int on_key(WINDOW *w, FM *d, int key, int shift)
{
    int i, np;
    if ((shift & KS_CTRL) && key >= 1 && key <= 26) {
        for (i = 0; i < d->ndrv; i++) if (d->drv[i] == key - 1) { set_drive(w, d, key - 1); return 1; }
        return 1;
    }
    switch (key) {
    case K_TAB: case K_STAB:
        np = d->pane;
        for (i = 0; i < 3; i++) {
            np = (np + (key == K_TAB ? 1 : 2)) % 3;
            if (!(d->mode == 1 && np == 1) && !(d->mode == 2 && np == 0)) break;
        }
        set_pane(w, d, np);
        return 1;
    case K_F5: do_command(w, d, CM_REFRESH); return 1;
    case K_F7: do_command(w, d, CM_MOVE); return 1;
    case K_F8: do_command(w, d, CM_COPY); return 1;
    case K_DEL: do_command(w, d, CM_DELETE); return 1;
    case 0x11C: do_command(w, d, CM_PROPS); return 1;
    case 0x1F: do_command(w, d, CM_SELALL); return 1;
    case 0x1C: do_command(w, d, CM_DESELALL); return 1;
    case K_BS: go_up(w, d); return 1;
    }
    if (d->pane == 0) return tree_key(w, d, key);
    if (d->pane == 1) return dir_key(w, d, key, shift);
    if (key == K_LEFT || key == K_RIGHT) {
        d->dfocus += key == K_LEFT ? -1 : 1;
        if (d->dfocus < 0) d->dfocus = d->ndrv - 1;
        if (d->dfocus >= d->ndrv) d->dfocus = 0;
        wm_invalrect(w, 0, 0, wm_cw(w), DRV_H);
        return 1;
    }
    if (key == K_ENTER || key == ' ') { set_drive(w, d, d->drv[d->dfocus]); return 1; }
    return 0;
}

/* ------------------------------------------------------------ mouse */
static int dir_hit(FM *d, LAY *L, int x, int y)
{
    int c, r, i;
    if (x < L->dx || y < L->pt + 1 || x >= L->dx + L->dw - (L->vsb ? 16 : 0) || y >= L->pt + L->ph - (L->hsb ? 16 : 0)) return -1;
    r = (y - L->pt - 1) / ROW;
    if (r >= L->drows) return -1;
    if (d->details) i = d->dtop + r;
    else {
        c = d->dtop + (x - L->dx - 3) / d->colw;
        i = c * L->drows + r;
    }
    return i < d->nent ? i : -1;
}

static void track_sb(WINDOW *w, FM *d, int which, int sx, int sy, int len, int vert, int pos)
{
    RECT cl;
    SCROLL *s = which == 1 ? &d->tsb : &d->dsb;
    wm_client(w, &cl);
    d->sbtrack = which;
    sb_track(w, cl.l + sx, cl.t + sy, len, vert, s, sb_hit(len, vert, s, pos), NULL);
    if (wm_isvalid(w)) { d->sbtrack = 0; wm_invalidate(w); }
}

static void on_scroll(WINDOW *w, FM *d, int code, long pos)
{
    LAY L;
    layout(w, d, &L);
    if (d->sbtrack == 1) {
        d->tsb.pos = sb_newpos(&d->tsb, code, pos);
        if (d->tsb.pos != d->ttop) { d->ttop = d->tsb.pos; inval_tree(w, d); }
    } else if (d->sbtrack == 2) {
        d->dsb.pos = sb_newpos(&d->dsb, code, pos);
        if (d->dsb.pos != d->dtop) { d->dtop = d->dsb.pos; inval_dir(w, d); }
    }
}

static void on_click(WINDOW *w, FM *d, int x, int y, int dbl)
{
    LAY L;
    int i, ctrl = kb_shift & KS_CTRL, shift = kb_shift & KS_SHIFT;
    layout(w, d, &L);
    if (y < DRV_H) {
        i = (x - 5) / 40;
        if (x >= 5 && i < d->ndrv && (x - 5) % 40 < 34) {
            set_pane(w, d, 2);
            d->dfocus = i;
            wm_invalrect(w, 0, 0, L.cw, DRV_H);
            if (d->drv[i] != d->drive || dbl) set_drive(w, d, d->drv[i]);
        }
        return;
    }
    if (y < L.pt || y >= L.pt + L.ph) return;
    if (L.sx >= 0 && x >= L.sx - 1 && x < L.sx + 5) { d->dragsplit = 1; return; }
    if (x < L.tw) {
        if (L.tsbv && x >= L.tw - 16) { track_sb(w, d, 1, L.tw - 16, L.pt - 1, L.ph + 2, 1, y - (L.pt - 1)); return; }
        set_pane(w, d, 0);
        i = d->ttop + (y - L.pt - 1) / ROW;
        if (y < L.pt + 1 || i >= d->ntree) return;
        if (i != d->tsel) select_node(w, d, i, NULL);
        if (dbl) toggle_node(w, d, i);
        inval_tree(w, d);
        return;
    }
    if (x >= L.dx) {
        if (L.vsb && x >= L.cw - 17) { track_sb(w, d, 2, L.cw - 17, L.pt - 1, L.ph + 2, 1, y - (L.pt - 1)); return; }
        if (L.hsb && y >= L.ch - STAT_H - 16) { track_sb(w, d, 2, L.dx - 1, L.ch - STAT_H - 16, L.dw + 1, 0, x - (L.dx - 1)); return; }
        set_pane(w, d, 1);
        i = dir_hit(d, &L, x, y);
        if (i < 0) { inval_dir(w, d); return; }
        if (dbl) ctrl = shift = 0;
        if (shift) { if (!ctrl) clear_sel(d); sel_range(d, d->anchor, i); }
        else if (ctrl) { d->ent[i].sel = !d->ent[i].sel; d->anchor = i; }
        else { clear_sel(d); d->ent[i].sel = 1; d->anchor = i; }
        d->cur = i;
        inval_dir(w, d);
        if (dbl) open_entry(w, d, i);
    }
}

/* ------------------------------------------------------------ window procedure */
static void save_cfg(FM *d)
{
    ini_set(cfg, "WinFile", "Dir", d->dir);
    ini_setint(cfg, "WinFile", "View", d->mode);
    ini_setint(cfg, "WinFile", "Details", d->details);
    ini_setint(cfg, "WinFile", "Sort", d->sort);
    ini_setint(cfg, "WinFile", "Split", d->split);
}

static long proc(WINDOW *w, int msg, int a, long b)
{
    FM *d = (FM *)w->data;
    LAY L;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("WINFILE");
        w->bg = BG_NONE;
        return 0;
    case WM_PAINT:
        paint(w, d);
        return 1;
    case WM_SIZE:
        if (w->state != WST_MIN) { tree_vis(w, d); dir_vis(w, d); }
        wm_invalidate(w);
        return 0;
    case WM_ACTIVATE: case WM_SETTINGS:
        wm_invalidate(w);
        return 0;
    case WM_KEY:
        return on_key(w, d, a, (int)b);
    case WM_LBUTTONDOWN:
        on_click(w, d, a, (int)b, 0);
        return 1;
    case WM_LBUTTONDBLCLK:
        on_click(w, d, a, (int)b, 1);
        return 1;
    case WM_MOUSEMOVE:
        layout(w, d, &L);
        if (d->dragsplit && (ms_b & 1)) {
            int ns = a;
            if (ns < 60) ns = 60;
            if (ns > L.cw - 60) ns = L.cw - 60;
            if (ns != d->split) { d->split = ns; wm_invalrect(w, 0, L.pt - DRV_H, L.cw, L.ch); }
            w->cursor = CUR_SIZEWE;
            return 1;
        }
        d->dragsplit = 0;
        w->cursor = (L.sx >= 0 && a >= L.sx - 1 && a < L.sx + 5 && (int)b >= L.pt && (int)b < L.pt + L.ph) ? CUR_SIZEWE : CUR_ARROW;
        return 1;
    case WM_LBUTTONUP:
        if (d->dragsplit) { d->dragsplit = 0; tree_vis(w, d); dir_vis(w, d); wm_invalidate(w); }
        return 1;
    case WM_VSCROLL: case WM_HSCROLL:
        on_scroll(w, d, a, b);
        return 1;
    case WM_INITMENU: {
        int any = 0, i;
        for (i = 0; i < d->nent; i++) if (d->ent[i].sel && strcmp(d->ent[i].name, "..")) any = 1;
        if (d->pane != 1) any = !is_rootp(d->dir);
        menu_gray(m_bar, CM_MOVE, !any);
        menu_gray(m_bar, CM_COPY, !any);
        menu_gray(m_bar, CM_DELETE, !any);
        menu_gray(m_bar, CM_RENAME, !any);
        menu_check(m_bar, CM_BOTH, d->mode == 0);
        menu_check(m_bar, CM_TREE, d->mode == 1);
        menu_check(m_bar, CM_DIRONLY, d->mode == 2);
        menu_check(m_bar, CM_NAME, !d->details);
        menu_check(m_bar, CM_DETAILS, d->details);
        menu_check(m_bar, CM_SNAME, d->sort == 0);
        menu_check(m_bar, CM_STYPE, d->sort == 1);
        menu_check(m_bar, CM_SSIZE, d->sort == 2);
        menu_check(m_bar, CM_SDATE, d->sort == 3);
        menu_gray(m_bar, CM_EXP1, d->mode == 2);
        menu_gray(m_bar, CM_EXPBR, d->mode == 2);
        menu_gray(m_bar, CM_EXPALL, d->mode == 2);
        menu_gray(m_bar, CM_COLLAPSE, d->mode == 2);
        return 0;
    }
    case WM_COMMAND:
        do_command(w, d, a);
        return 1;
    case WM_SAVESTATE:
        if (b) str_ncpy((char *)(void far *)b, d->dir, 128);
        return 1;
    case WM_DESTROY:
        if (d) {
            save_cfg(d);
            if (d->tree) free(d->tree);
            if (d->ent) free(d->ent);
            free(d);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *winfile_main(const char *args)
{
    FM *d;
    WINDOW *w;
    char start[80];
    int i, nf, drv;
    d = (FM *)calloc(1, sizeof(FM));
    if (!d) { msgbox(active, "Not enough memory to run File Manager.", "File Manager", MB_OK | MB_ICONSTOP); return NULL; }
    d->mode = ini_getint(cfg, "WinFile", "View", 0);
    if (d->mode < 0 || d->mode > 2) d->mode = 0;
    d->details = ini_getint(cfg, "WinFile", "Details", 0) ? 1 : 0;
    d->sort = ini_getint(cfg, "WinFile", "Sort", 0) & 3;
    d->split = ini_getint(cfg, "WinFile", "Split", 200);
    d->pane = d->mode == 2 ? 1 : 0;
    d->colw = 100;
    nf = fm_floppies();
    for (i = 0; i < nf && i < 2; i++) d->drv[d->ndrv++] = i;
    for (i = 2; i < 26; i++) if (fm_drive_ok(i)) d->drv[d->ndrv++] = i;
    while (args && *args == ' ') args++;
    if (args && *args) str_ncpy(start, args, 80);
    else str_ncpy(start, ini_get(cfg, "WinFile", "Dir", g_home), 80);
    str_upper(start);
    i = strlen(start);
    if (i > 3 && start[i - 1] == '\\') start[i - 1] = 0;
    if (!(start[0] >= 'A' && start[0] <= 'Z' && start[1] == ':' && start[2] == '\\') || !is_dir(start)) str_ncpy(start, g_home, 80);
    drv = start[0] - 'A';
    d->drive = drv;
    for (i = 0; i < d->ndrv; i++) if (d->drv[i] == drv) d->dfocus = i;
    str_ncpy(d->dir, start, 80);
    w = wm_create("File Manager", CW_DEFAULT, CW_DEFAULT, 620, 420, WS_OVERLAPPED, proc, d, NULL);
    if (!w) { free(d); return NULL; }
    w->minw = 260;
    w->minh = 200;
    wm_busy(1);
    fm_label(drv, d->label);
    tree_reset(d);
    wm_busy(0);
    if (!d->ntree) { msgbox(w, "Not enough memory to read the directory tree.", "File Manager", MB_OK | MB_ICONSTOP); wm_destroy(w); return NULL; }
    go_dir(w, d, start, NULL);
    return w;
}

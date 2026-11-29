/* CALENDAR.C - Calendar (day / month views, appointments, notes, alarms; like Windows 3.1 CALENDAR.EXE) */
#include "wrld.h"
#include <ctype.h>

#define CM_NEW      101
#define CM_OPEN     102
#define CM_SAVE     103
#define CM_SAVEAS   104
#define CM_EXIT     105
#define CM_CUT      111
#define CM_COPY     112
#define CM_PASTE    113
#define CM_DAY      121
#define CM_MONTH    122
#define CM_TODAY    131
#define CM_PREV     132
#define CM_NEXT     133
#define CM_DATE     134
#define CM_ALARM    141
#define CM_MARK     151
#define CM_SPECIAL  152
#define CM_SETTINGS 153
#define CM_ABOUT    161

#define TXTMAX   80
#define NOTEMAX  64
#define MAXSLOT  200
#define STAT_H   26
#define ROW_H    18
#define NOTES_H  58
#define TIMEX    18                 /* bell column width */
#define TXTX     104                /* appointment text column */
#define DAY0     1980
#define DAY1     2099

typedef struct { long day; int min; int flags; char *text; } ENT;   /* min >= 0 appt, -1..-3 notes, -10 marks */
typedef struct { int min; int alarm; char text[TXTMAX + 1]; } SLOT;

typedef struct {
    ENT *ent;
    int nent, cap;
    char path[80];
    int dirty;
    int view;                       /* 0 day, 1 month */
    long sel, today;
    int interval, h24, start;
    SLOT *slot;
    int nslot, cur, top;
    char notes[3][NOTEMAX + 1];
    int focus;                      /* 0 appointments / month grid, 1 notes */
    int nline;
    int caret, anchor, hscroll;
    SCROLL vs;
    int sbtrack, mdrag;
    int lastmin, alarmbusy;
} CAL;

extern int sb_cur_part;

static MENUITEM m_file[] = {
    {"&New", CM_NEW, 0, NULL},
    {"&Open...", CM_OPEN, 0, NULL},
    {"&Save", CM_SAVE, 0, NULL},
    {"Save &As...", CM_SAVEAS, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", CM_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_edit[] = {
    {"Cu&t\tCtrl+X", CM_CUT, 0, NULL},
    {"&Copy\tCtrl+C", CM_COPY, 0, NULL},
    {"&Paste\tCtrl+V", CM_PASTE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_view[] = {
    {"&Day\tF8", CM_DAY, 0, NULL},
    {"&Month\tF9", CM_MONTH, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_show[] = {
    {"&Today", CM_TODAY, 0, NULL},
    {"&Previous\tCtrl+PgUp", CM_PREV, 0, NULL},
    {"&Next\tCtrl+PgDn", CM_NEXT, 0, NULL},
    {"&Date...\tF4", CM_DATE, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_alarm[] = {
    {"&Set\tF5", CM_ALARM, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_opt[] = {
    {"&Mark...\tF6", CM_MARK, 0, NULL},
    {"&Special Time...\tF7", CM_SPECIAL, 0, NULL},
    {"&Day Settings...", CM_SETTINGS, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About Calendar...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&File", 0, 0, m_file},
    {"&Edit", 0, 0, m_edit},
    {"&View", 0, 0, m_view},
    {"&Show", 0, 0, m_show},
    {"&Alarm", 0, 0, m_alarm},
    {"&Options", 0, 0, m_opt},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static const char *mnames[12] = {"January", "February", "March", "April", "May", "June", "July",
                                 "August", "September", "October", "November", "December"};
static const char *wnames[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static unsigned bell[11] = {0x0400, 0x0E00, 0x1F00, 0x1F00, 0x1F00, 0x1F00, 0x3F80, 0x7FC0, 0x0000, 0x0E00, 0x0400};

/* ------------------------------------------------------------ dates (day 0 = 1 Jan 1980, a Tuesday) */
static int leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int mdays(int y, int m)
{
    /* note: no local static const BYTE table - TC 2.01 miscompiles those here */
    if (m == 2) return leap(y) ? 29 : 28;
    if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
    return 31;
}

static long ymd2day(int y, int m, int d)
{
    long n = 0;
    int i;
    for (i = DAY0; i < y; i++) n += leap(i) ? 366 : 365;
    for (i = 1; i < m; i++) n += mdays(y, i);
    return n + d - 1;
}

static void day2ymd(long n, int *y, int *m, int *d)
{
    int yy = DAY0, mm = 1, len;
    if (n < 0) n = 0;
    for (;;) { len = leap(yy) ? 366 : 365; if (n < len || yy >= DAY1) break; n -= len; yy++; }
    for (;;) { len = mdays(yy, mm); if (n < len || mm >= 12) break; n -= len; mm++; }
    *y = yy; *m = mm; *d = (int)n + 1;
}

static int weekday(long n) { return (int)((n + 2) % 7); }

static long last_day(void) { return ymd2day(DAY1, 12, 31); }

static long dkey(long day) { int y, m, d; day2ymd(day, &y, &m, &d); return (long)y * 10000L + m * 100 + d; }

static long key2day(long k)
{
    int y = (int)(k / 10000L), m = (int)(k / 100 % 100), d = (int)(k % 100);
    if (y < DAY0 || y > DAY1 || m < 1 || m > 12 || d < 1 || d > mdays(y, m)) return -1;
    return ymd2day(y, m, d);
}

static long today_day(void)
{
    struct date d;
    getdate(&d);
    if (d.da_year < DAY0 || d.da_year > DAY1) return 0;
    return ymd2day(d.da_year, d.da_mon, d.da_day);
}

static void long_date(long day, char *b)
{
    int y, m, d;
    day2ymd(day, &y, &m, &d);
    sprintf(b, "%s, %s %d, %d", wnames[weekday(day)], mnames[m - 1], d, y);
}

static void time_text(CAL *c, int min, char *b)
{
    int h = min / 60, m = min % 60;
    if (c->h24) sprintf(b, "%d:%02d", h, m);
    else sprintf(b, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "AM" : "PM");
}

static int parse_time(const char *s, int *out)
{
    int h = 0, m = 0, n = 0;
    while (*s == ' ') s++;
    if (!isdigit((unsigned char)*s)) return 0;
    while (isdigit((unsigned char)*s)) { h = h * 10 + (*s++ - '0'); n++; }
    if (n > 2) return 0;
    if (*s == ':' || *s == '.') {
        s++; n = 0;
        while (isdigit((unsigned char)*s)) { m = m * 10 + (*s++ - '0'); n++; }
        if (n != 2) return 0;
    }
    while (*s == ' ') s++;
    if (toupper((unsigned char)*s) == 'A' || toupper((unsigned char)*s) == 'P') {
        int pm = toupper((unsigned char)*s) == 'P';
        if (h < 1 || h > 12) return 0;
        h %= 12;
        if (pm) h += 12;
        s++;
        if (toupper((unsigned char)*s) == 'M') s++;
        while (*s == ' ') s++;
    }
    if (*s || h > 23 || m > 59) return 0;
    *out = h * 60 + m;
    return 1;
}

static int parse_date(const char *s, long *out)
{
    int v[3], i, n;
    for (i = 0; i < 3; i++) {
        while (*s == ' ') s++;
        if (!isdigit((unsigned char)*s)) return 0;
        v[i] = 0; n = 0;
        while (isdigit((unsigned char)*s) && n < 5) { v[i] = v[i] * 10 + (*s++ - '0'); n++; }
        while (*s == ' ') s++;
        if (i < 2) { if (*s != '/' && *s != '-' && *s != '.') return 0; s++; }
    }
    if (*s) return 0;
    if (v[2] < 100) v[2] += v[2] < 80 ? 2000 : 1900;
    if (v[2] < DAY0 || v[2] > DAY1 || v[0] < 1 || v[0] > 12 || v[1] < 1 || v[1] > mdays(v[2], v[0])) return 0;
    *out = ymd2day(v[2], v[0], v[1]);
    return 1;
}

/* ------------------------------------------------------------ entry store */
static ENT *ent_find(CAL *c, long day, int min)
{
    int i;
    for (i = 0; i < c->nent; i++) if (c->ent[i].day == day && c->ent[i].min == min) return &c->ent[i];
    return NULL;
}

static ENT *ent_add(CAL *c, long day, int min, int flags, const char *text)
{
    ENT *e;
    if (c->nent >= c->cap) {
        int nc = c->cap ? c->cap * 2 : 64;
        ENT *ne = (ENT *)realloc(c->ent, nc * sizeof(ENT));
        if (!ne) return NULL;
        c->ent = ne; c->cap = nc;
    }
    e = &c->ent[c->nent];
    e->day = day; e->min = min; e->flags = flags; e->text = NULL;
    if (text && *text) {
        e->text = (char *)malloc(strlen(text) + 1);
        if (!e->text) return NULL;
        strcpy(e->text, text);
    }
    c->nent++;
    return e;
}

static void ent_del(CAL *c, ENT *e)
{
    int i = (int)(e - c->ent);
    if (e->text) free(e->text);
    c->ent[i] = c->ent[--c->nent];
}

static void ent_settext(ENT *e, const char *t)
{
    char *n;
    if (e->text && !strcmp(e->text, t)) return;
    n = (char *)malloc(strlen(t) + 1);
    if (!n) return;
    strcpy(n, t);
    if (e->text) free(e->text);
    e->text = n;
}

static void ent_clear(CAL *c)
{
    int i;
    for (i = 0; i < c->nent; i++) if (c->ent[i].text) free(c->ent[i].text);
    c->nent = 0;
}

static void store(CAL *c, long day, int min, int flags, const char *text)
{
    ENT *e = ent_find(c, day, min);
    if ((text && *text) || flags) {
        if (!e) ent_add(c, day, min, flags, text);
        else { e->flags = flags; ent_settext(e, text ? text : ""); }
    } else if (e) ent_del(c, e);
}

/* ------------------------------------------------------------ the loaded day */
static void day_commit(CAL *c)
{
    int i;
    for (i = 0; i < c->nslot; i++) store(c, c->sel, c->slot[i].min, c->slot[i].alarm, c->slot[i].text);
    for (i = 0; i < 3; i++) store(c, c->sel, -1 - i, 0, c->notes[i]);
}

static void add_slot(CAL *c, int min, int alarm, const char *text)
{
    int i, j;
    for (i = 0; i < c->nslot && c->slot[i].min < min; i++) ;
    if (i < c->nslot && c->slot[i].min == min) {
        if (text) { str_ncpy(c->slot[i].text, text, TXTMAX + 1); c->slot[i].alarm = alarm; }
        return;
    }
    if (c->nslot >= MAXSLOT) return;
    for (j = c->nslot; j > i; j--) c->slot[j] = c->slot[j - 1];
    c->slot[i].min = min;
    c->slot[i].alarm = alarm;
    str_ncpy(c->slot[i].text, text ? text : "", TXTMAX + 1);
    c->nslot++;
}

static int slot_index(CAL *c, int min)
{
    int i;
    for (i = 0; i < c->nslot; i++) if (c->slot[i].min >= min) return i;
    return c->nslot - 1;
}

static void day_load(CAL *c)
{
    int i, m;
    c->nslot = 0;
    for (m = 0; m < 1440; m += c->interval) add_slot(c, m, 0, NULL);
    for (i = 0; i < c->nent; i++) {
        ENT *e = &c->ent[i];
        if (e->day != c->sel) continue;
        if (e->min >= 0) add_slot(c, e->min, e->flags & 1, e->text ? e->text : "");
    }
    for (i = 0; i < 3; i++) {
        ENT *e = ent_find(c, c->sel, -1 - i);
        str_ncpy(c->notes[i], (e && e->text) ? e->text : "", NOTEMAX + 1);
    }
}

/* ------------------------------------------------------------ geometry */
static int area_h(WINDOW *w) { int h = wm_ch(w) - STAT_H - 1 - NOTES_H - 3; return h < ROW_H ? ROW_H : h; }
static int area_t(void) { return STAT_H + 1; }
static int notes_t(WINDOW *w) { return area_t() + area_h(w) + 3; }
static int vis_rows(WINDOW *w) { int n = area_h(w) / ROW_H; return n < 1 ? 1 : n; }

static void fix_top(WINDOW *w, CAL *c)
{
    int vis = vis_rows(w), mx = c->nslot - vis;
    if (mx < 0) mx = 0;
    if (c->cur < c->top) c->top = c->cur;
    if (c->cur >= c->top + vis) c->top = c->cur - vis + 1;
    if (c->top > mx) c->top = mx;
    if (c->top < 0) c->top = 0;
    c->vs.min = 0; c->vs.max = mx; c->vs.pos = c->top; c->vs.page = vis;
}

/* current field: text buffer, max length, rect */
static char *field(CAL *c, int *max)
{
    if (c->focus == 1) { *max = NOTEMAX; return c->notes[c->nline]; }
    if (c->view == 0 && c->nslot) { *max = TXTMAX; return c->slot[c->cur].text; }
    *max = 0;
    return NULL;
}

static void field_rect(WINDOW *w, CAL *c, RECT *r)
{
    int cw = wm_cw(w);
    if (c->focus == 1) r_set(r, 6, notes_t(w) + 4 + c->nline * 16, cw - 12, 16);
    else r_set(r, TXTX, area_t() + (c->cur - c->top) * ROW_H, cw - 17 - TXTX - 2, ROW_H);
}

static void inval_field(WINDOW *w, CAL *c)
{
    RECT r;
    field_rect(w, c, &r);
    wm_invalrect(w, r.l - 2, r.t, r.r - r.l + 4, r.b - r.t);
}

static void update_caret(WINDOW *w, CAL *c)
{
    RECT r;
    int max, x;
    char *f = field(c, &max);
    if (!f || (c->focus == 0 && (c->cur < c->top || c->cur >= c->top + vis_rows(w)))) { wm_hidecaret(w); return; }
    field_rect(w, c, &r);
    if (c->caret > (int)strlen(f)) c->caret = strlen(f);
    if (c->anchor > (int)strlen(f)) c->anchor = strlen(f);
    if (c->caret < c->hscroll) c->hscroll = c->caret;
    while (c->hscroll < c->caret && t_widthn(FNT_SYSTEM, f + c->hscroll, c->caret - c->hscroll) > r.r - r.l - 4) c->hscroll++;
    x = r.l + t_widthn(FNT_SYSTEM, f + c->hscroll, c->caret - c->hscroll);
    wm_setcaret(w, x, r.t + (r.b - r.t - 16) / 2, 16);
}

static void set_field(WINDOW *w, CAL *c, int focus, int idx)
{
    int max;
    char *f;
    inval_field(w, c);
    c->focus = focus;
    if (focus == 1) c->nline = idx;
    else if (c->view == 0) { c->cur = idx; fix_top(w, c); }
    f = field(c, &max);
    c->caret = c->anchor = f ? strlen(f) : 0;
    c->hscroll = 0;
    inval_field(w, c);
    update_caret(w, c);
}

/* ------------------------------------------------------------ navigation */
static void set_title(WINDOW *w, CAL *c)
{
    char t[100];
    sprintf(t, "Calendar - %s", c->path[0] ? path_file(c->path) : "(untitled)");
    wm_settitle(w, t);
}

static void goto_day(WINDOW *w, CAL *c, long day)
{
    if (day < 0) day = 0;
    if (day > last_day()) day = last_day();
    day_commit(c);
    c->sel = day;
    day_load(c);
    c->cur = slot_index(c, c->start);
    c->top = c->cur;
    fix_top(w, c);
    c->caret = c->anchor = c->hscroll = 0;
    {
        int max;
        char *f = field(c, &max);
        if (f) c->caret = c->anchor = strlen(f);
    }
    wm_invalidate(w);
    update_caret(w, c);
}

static long add_months(long day, int k)
{
    int y, m, d;
    day2ymd(day, &y, &m, &d);
    m += k;
    while (m > 12) { m -= 12; y++; }
    while (m < 1) { m += 12; y--; }
    if (y < DAY0) return 0;
    if (y > DAY1) return last_day();
    if (d > mdays(y, m)) d = mdays(y, m);
    return ymd2day(y, m, d);
}

static void step(WINDOW *w, CAL *c, int dir)
{
    if (c->view == 0) goto_day(w, c, c->sel + dir);
    else goto_day(w, c, add_months(c->sel, dir));
}

static void set_view(WINDOW *w, CAL *c, int v)
{
    day_commit(c);
    c->view = v;
    if (v == 1 && c->focus == 0) wm_hidecaret(w);
    if (v == 0) { day_load(c); fix_top(w, c); }
    c->caret = c->anchor = 0;
    set_field(w, c, c->focus, c->focus ? c->nline : c->cur);
    wm_invalidate(w);
}

/* ------------------------------------------------------------ painting */
static void paint_status(WINDOW *w, CAL *c)
{
    int cw = wm_cw(w);
    char b[60];
    struct time t;
    int bx = 92;
    if (!g_visible(0, 0, cw, STAT_H + 1)) return;
    g_fill(0, 0, cw, STAT_H, SYSC(SC_BTNFACE));
    g_hline(0, STAT_H, cw, SYSC(SC_WINDOWFRAME));
    gettime(&t);
    time_text(c, t.ti_hour * 60 + t.ti_min, b);
    g_text(8, 5, b, FNT_SYSTEM, SYSC(SC_BTNTEXT));
    g_rect(bx, 3, 21, 20, SYSC(SC_WINDOWFRAME));
    g_button(bx + 1, 4, 19, 18, c->mdrag == 1);
    draw_arrow(bx + 10 + (c->mdrag == 1), 13 + (c->mdrag == 1), 2, SYSC(SC_BTNTEXT));
    g_rect(bx + 20, 3, 21, 20, SYSC(SC_WINDOWFRAME));
    g_button(bx + 21, 4, 19, 18, c->mdrag == 2);
    draw_arrow(bx + 30 + (c->mdrag == 2), 13 + (c->mdrag == 2), 3, SYSC(SC_BTNTEXT));
    long_date(c->sel, b);
    g_text(bx + 52, 5, b, FNT_SYSTEM, SYSC(SC_BTNTEXT));
}

static void paint_field_text(CAL *c, const char *s, int x, int y, int ww, int h, int iscur)
{
    GSTATE gs;
    int s0, s1, i, tx, cw, tc;
    g_save(&gs);
    g_cliprel(x, y, ww, h);
    if (!iscur) { g_text(x, y + (h - 16) / 2, s, FNT_SYSTEM, SYSC(SC_WINDOWTEXT)); g_restore(&gs); return; }
    s0 = c->caret < c->anchor ? c->caret : c->anchor;
    s1 = c->caret < c->anchor ? c->anchor : c->caret;
    tx = x;
    for (i = c->hscroll; s[i] && tx < x + ww; i++) {
        cw = t_charw(FNT_SYSTEM, (unsigned char)s[i]);
        tc = SYSC(SC_WINDOWTEXT);
        if (i >= s0 && i < s1) { g_fill(tx, y + (h - 16) / 2, cw, 16, SYSC(SC_HIGHLIGHT)); tc = SYSC(SC_HIGHLIGHTTEXT); }
        g_char(tx, y + (h - 16) / 2, (unsigned char)s[i], FNT_SYSTEM, tc);
        tx += cw;
    }
    g_restore(&gs);
}

static void paint_day(WINDOW *w, CAL *c)
{
    int cw = wm_cw(w), at = area_t(), ah = area_h(w), vis = vis_rows(w), i, y, k;
    char b[16];
    g_fill(0, at, cw - 17, ah, SYSC(SC_WINDOW));
    for (k = 0; k <= vis && c->top + k < c->nslot; k++) {
        SLOT *s = &c->slot[c->top + k];
        y = at + k * ROW_H;
        if (y >= at + ah) break;
        if (!g_visible(0, y, cw, ROW_H)) continue;
        if (s->alarm) for (i = 0; i < 11; i++) g_bits(4, y + 3 + i, bell[i], 10, SYSC(SC_WINDOWTEXT));
        time_text(c, s->min, b);
        g_text(TXTX - 10 - t_width(FNT_SYSTEM, b), y + 1, b, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        paint_field_text(c, s->text, TXTX, y, cw - 17 - TXTX - 2, ROW_H, c->focus == 0 && c->top + k == c->cur);
    }
    fix_top(w, c);
    sb_paint(cw - 17, at - 1, ah + 2, 1, &c->vs, c->sbtrack ? sb_cur_part : 0);
}

static void paint_month(WINDOW *w, CAL *c)
{
    int cw = wm_cw(w), at = area_t(), ah = area_h(w), y, m, d, first, n, i, row, col, gx, gy, cx, cy, cwid, chgt, tc, bg;
    long mon0;
    BYTE has[32], mk[32];
    char b[40];
    day2ymd(c->sel, &y, &m, &d);
    mon0 = ymd2day(y, m, 1);
    n = mdays(y, m);
    first = weekday(mon0);
    memset(has, 0, sizeof(has));
    memset(mk, 0, sizeof(mk));
    for (i = 0; i < c->nent; i++) {
        long k = c->ent[i].day - mon0;
        if (k < 0 || k >= n) continue;
        if (c->ent[i].min >= 0) has[(int)k] = 1;
        else if (c->ent[i].min == -10) mk[(int)k] = (BYTE)c->ent[i].flags;
    }
    g_fill(0, at, cw, ah, SYSC(SC_WINDOW));
    sprintf(b, "%s %d", mnames[m - 1], y);
    g_textc(0, at + 4, cw, b, FNT_SYSTEM | FS_BOLD, SYSC(SC_WINDOWTEXT));
    gx = 6; gy = at + 26;
    cwid = (cw - 12) / 7;
    chgt = (ah - 26 - 20 - 4) / 6;
    if (chgt < 12) chgt = 12;
    for (i = 0; i < 7; i++) {
        b[0] = "SMTWTFS"[i]; b[1] = 0;
        g_textc(gx + i * cwid, gy, cwid, b, FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
    }
    gy += 20;
    g_rect(gx, gy, cwid * 7 + 1, chgt * 6 + 1, SYSC(SC_WINDOWFRAME));
    for (i = 1; i < 7; i++) g_vline(gx + i * cwid, gy, chgt * 6 + 1, SYSC(SC_WINDOWFRAME));
    for (i = 1; i < 6; i++) g_hline(gx, gy + i * chgt, cwid * 7 + 1, SYSC(SC_WINDOWFRAME));
    for (d = 1; d <= n; d++) {
        long day = mon0 + d - 1;
        int k = d - 1 + first, sel = (day == c->sel), today = (day == c->today), tw;
        row = k / 7; col = k % 7;
        cx = gx + col * cwid + 1; cy = gy + row * chgt + 1;
        if (!g_visible(cx, cy, cwid - 1, chgt - 1)) continue;
        tc = SYSC(SC_WINDOWTEXT); bg = SYSC(SC_WINDOW);
        if (sel) { bg = SYSC(SC_HIGHLIGHT); tc = SYSC(SC_HIGHLIGHTTEXT); g_fill(cx, cy, cwid - 1, chgt - 1, bg); }
        if (today) sprintf(b, ">%d<", d); else sprintf(b, "%d", d);
        tw = t_width(FNT_SYSTEM, b);
        {
            int tx = cx + (cwid - 1 - tw) / 2, ty = cy + (chgt - 1 - 16) / 2;
            g_text(tx, ty, b, FNT_SYSTEM | (today ? FS_BOLD : 0), tc);
            if (mk[d - 1] & 1) g_rect(tx - 3, ty - 1, tw + 6, 18, tc);
            if (mk[d - 1] & 2) g_ellipse(tx - 5, ty - 2, tw + 10, 20, tc, 0);
            if (mk[d - 1] & 4) g_ellipse(cx + 3, cy + chgt - 9, 5, 5, tc, 0);
            if (mk[d - 1] & 8) { g_line(cx + cwid - 9, cy + chgt - 9, cx + cwid - 5, cy + chgt - 5, tc); g_line(cx + cwid - 5, cy + chgt - 9, cx + cwid - 9, cy + chgt - 5, tc); }
            if (mk[d - 1] & 16) g_hline(tx - 1, ty + 16, tw + 2, tc);
        }
        if (has[d - 1]) {
            int j;
            for (j = 0; j < 5; j++) g_hline(cx + 2, cy + 2 + j, 5 - j, tc);
        }
        if (sel && c->focus == 0 && w == active) g_focusrect(cx + 1, cy + 1, cwid - 3, chgt - 3);
    }
}

static void paint_notes(WINDOW *w, CAL *c)
{
    int cw = wm_cw(w), nt = notes_t(w), i;
    if (!g_visible(0, nt - 3, cw, wm_ch(w) - nt + 3)) return;
    g_fill(0, nt - 3, cw, 3, SYSC(SC_WINDOW));
    g_hline(0, nt - 3, cw, SYSC(SC_WINDOWFRAME));
    g_hline(0, nt - 1, cw, SYSC(SC_WINDOWFRAME));
    g_fill(0, nt, cw, wm_ch(w) - nt, SYSC(SC_WINDOW));
    for (i = 0; i < 3; i++)
        paint_field_text(c, c->notes[i], 6, nt + 4 + i * 16, cw - 12, 16, c->focus == 1 && c->nline == i);
}

/* ------------------------------------------------------------ editing */
static void ed_insert(CAL *c, char *f, int max, const char far *s, unsigned n)
{
    int s0 = c->caret < c->anchor ? c->caret : c->anchor, s1 = c->caret < c->anchor ? c->anchor : c->caret, len, i, k = 0;
    memmove(f + s0, f + s1, strlen(f + s1) + 1);
    c->caret = c->anchor = s0;
    len = strlen(f);
    for (i = 0; i < (int)n && len < max; i++) {
        char ch = s[i];
        if (ch == '\r' || ch == '\n') break;
        if ((unsigned char)ch < 32) ch = ' ';
        memmove(f + c->caret + 1, f + c->caret, len - c->caret + 1);
        f[c->caret++] = ch;
        len++; k++;
    }
    if (n && !k && s0 == s1) wm_beep();
    c->anchor = c->caret;
}

static void ed_copy(CAL *c, char *f, int cut)
{
    int s0 = c->caret < c->anchor ? c->caret : c->anchor, s1 = c->caret < c->anchor ? c->anchor : c->caret;
    if (s1 <= s0) return;
    clip_settext((char far *)(f + s0), s1 - s0);
    if (cut) { memmove(f + s0, f + s1, strlen(f + s1) + 1); c->caret = c->anchor = s0; c->dirty = 1; }
}

static void ed_paste(CAL *c, char *f, int max)
{
    unsigned n;
    char far *t = clip_gettext(&n);
    if (!t || !n) return;
    ed_insert(c, f, max, t, n);
    c->dirty = 1;
}

/* returns 1 if the key was an editing key */
static int ed_key(WINDOW *w, CAL *c, int key, int shift)
{
    int max, len, move = 0;
    char *f = field(c, &max);
    char ch;
    if (!f) return 0;
    len = strlen(f);
    switch (key) {
    case K_LEFT: if (c->caret > 0) c->caret--; move = 1; break;
    case K_RIGHT: if (c->caret < len) c->caret++; move = 1; break;
    case K_HOME: c->caret = 0; move = 1; break;
    case K_END: c->caret = len; move = 1; break;
    case K_BS:
        if (c->caret != c->anchor) ed_insert(c, f, max, "", 0);
        else if (c->caret > 0) { memmove(f + c->caret - 1, f + c->caret, len - c->caret + 1); c->caret--; c->anchor = c->caret; }
        c->dirty = 1;
        break;
    case K_DEL:
        if (c->caret != c->anchor) ed_insert(c, f, max, "", 0);
        else if (c->caret < len) memmove(f + c->caret, f + c->caret + 1, len - c->caret);
        c->dirty = 1;
        break;
    case 3: ed_copy(c, f, 0); break;
    case 24: ed_copy(c, f, 1); break;
    case 22: ed_paste(c, f, max); break;
    default:
        if (key >= 32 && key < 256 && key != 127) {
            ch = (char)key;
            ed_insert(c, f, max, (char far *)&ch, 1);
            c->dirty = 1;
            break;
        }
        return 0;
    }
    if (move && !(shift & KS_SHIFT)) c->anchor = c->caret;
    inval_field(w, c);
    update_caret(w, c);
    return 1;
}

static int hit_char(const char *s, int from, int x)
{
    int i, px = 0, cw;
    for (i = from; s[i]; i++) {
        cw = t_charw(FNT_SYSTEM, (unsigned char)s[i]);
        if (x < px + cw / 2) return i;
        px += cw;
    }
    return i;
}

/* ------------------------------------------------------------ files */
static int cal_save(WINDOW *w, CAL *c, const char *path)
{
    FILE *f;
    int i, ok;
    char m[140];
    day_commit(c);
    f = fopen(path, "w");
    if (!f) {
        sprintf(m, "Cannot write the file %s.", path);
        msgbox(w, m, "Calendar", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    fprintf(f, "WRLDCAL 1\nSET %d %d %d\n", c->interval, c->h24, c->start);
    for (i = 0; i < c->nent; i++) {
        ENT *e = &c->ent[i];
        if (e->min >= 0) fprintf(f, "A %ld %d %d %s\n", dkey(e->day), e->min, e->flags, e->text ? e->text : "");
        else if (e->min >= -3) { if (e->text) fprintf(f, "N %ld %d %s\n", dkey(e->day), -1 - e->min, e->text); }
        else if (e->min == -10 && e->flags) fprintf(f, "M %ld %d\n", dkey(e->day), e->flags);
    }
    ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (!ok) {
        sprintf(m, "Error writing %s. The disk may be full.", path);
        msgbox(w, m, "Calendar", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    str_ncpy(c->path, path, 80);
    c->dirty = 0;
    set_title(w, c);
    return 1;
}

static int cal_load(WINDOW *w, CAL *c, const char *path)
{
    FILE *f;
    char line[200], m[140], *p, *q;
    long k, day;
    int a, b, n;
    f = fopen(path, "r");
    if (!f) {
        sprintf(m, "Cannot open the file %s.", path);
        msgbox(w, m, "Calendar", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (!fgets(line, sizeof(line), f) || strncmp(line, "WRLDCAL", 7)) {
        fclose(f);
        sprintf(m, "%s is not a valid calendar file.", path);
        msgbox(w, m, "Calendar", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    ent_clear(c);
    c->interval = 60; c->h24 = 0; c->start = 7 * 60;
    while (fgets(line, sizeof(line), f)) {
        n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (line[0] == 'S' && !strncmp(line, "SET ", 4)) {
            int iv = 60, h = 0, st = 420;
            sscanf(line + 4, "%d %d %d", &iv, &h, &st);
            if (iv == 15 || iv == 30 || iv == 60) c->interval = iv;
            c->h24 = h ? 1 : 0;
            if (st >= 0 && st < 1440) c->start = st;
            continue;
        }
        if (line[1] != ' ' || (line[0] != 'A' && line[0] != 'N' && line[0] != 'M')) continue;
        p = line + 2;
        k = strtol(p, &q, 10); if (q == p) continue; p = q;
        day = key2day(k);
        if (day < 0) continue;
        a = (int)strtol(p, &q, 10); if (q == p) continue; p = q;
        if (line[0] == 'M') { if (a & 31) store(c, day, -10, a & 31, NULL); continue; }
        if (line[0] == 'N') {
            if (*p == ' ') p++;
            if (a >= 0 && a < 3 && *p) { p[NOTEMAX] = 0; store(c, day, -1 - a, 0, p); }
            continue;
        }
        b = (int)strtol(p, &q, 10); if (q == p) continue; p = q;
        if (*p == ' ') p++;
        if (strlen(p) > TXTMAX) p[TXTMAX] = 0;
        if (a >= 0 && a < 1440 && (*p || (b & 1))) store(c, day, a, b & 1, p);
    }
    fclose(f);
    str_ncpy(c->path, path, 80);
    str_upper(c->path);
    c->dirty = 0;
    day_load(c);
    set_title(w, c);
    return 1;
}

static int save_as(WINDOW *w, CAL *c)
{
    char p[96];
    if (c->path[0]) str_ncpy(p, c->path, 96);
    else path_join(p, g_home, "DATA\\WRLD.CAL");
    if (filedlg(w, "Save As", p, "Calendar Files (*.CAL)|*.CAL|All Files (*.*)|*.*", 1) != IDOK || !wm_isvalid(w)) return 0;
    return cal_save(w, c, p);
}

static int do_save(WINDOW *w, CAL *c)
{
    if (!c->path[0]) return save_as(w, c);
    return cal_save(w, c, c->path);
}

static int ask_save(WINDOW *w, CAL *c)
{
    char m[140];
    int r;
    day_commit(c);
    if (!c->dirty) return 1;
    sprintf(m, "Do you want to save the changes to %s?", c->path[0] ? c->path : "(untitled)");
    r = msgbox(w, m, "Calendar", MB_YESNOCANCEL | MB_ICONEXCLAM);
    if (!wm_isvalid(w)) return 0;
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return do_save(w, c);
    return 1;
}

/* ------------------------------------------------------------ dialogs */
static long mark_proc(WINDOW *w, int msg, int a, long b)
{
    int *bits = (int *)w->data, i;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        *bits = 0;
        for (i = 0; i < 5; i++) if (ctl_getvalue(w, 10 + i)) *bits |= 1 << i;
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void do_mark(WINDOW *w, CAL *c)
{
    const char *lbl[5] = {"[ ]  Symbol &1", "( )  Symbol &2", "o    Symbol &3", "x    Symbol &4", "_    Symbol &5"};
    WINDOW *d;
    ENT *e = ent_find(c, c->sel, -10);
    int bits = e ? e->flags : 0, i;
    d = dlg_create(w, "Day Markings", 260, 150, mark_proc, &bits);
    if (!d) return;
    ctl_add(d, CT_GROUP, 0, 10, 6, 150, 134, "Mark Symbol", 0);
    for (i = 0; i < 5; i++) {
        ctl_add(d, CT_CHECK, 10 + i, 20, 26 + i * 22, 136, 20, lbl[i], 0);
        ctl_setvalue(d, 10 + i, (bits >> i) & 1);
    }
    ctl_add(d, CT_BUTTON, IDOK, 172, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 172, 46, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 10));
    if (dlg_run(d) != IDOK || !wm_isvalid(w)) return;
    if (bits != (e ? e->flags : 0)) { store(c, c->sel, -10, bits, NULL); c->dirty = 1; wm_invalidate(w); }
}

typedef struct { CAL *c; int iv, h24, start; } DSD;

/* the core radio grouping treats all radios after the first group start as one group,
   so the two groups are kept consistent here */
static void ds_radios(WINDOW *w, DSD *s)
{
    int i, v;
    CONTROL *c;
    for (i = 10; i <= 14; i++) {
        c = ctl_find(w, i);
        if (!c) continue;
        v = i == 10 ? s->iv == 15 : i == 11 ? s->iv == 30 : i == 12 ? s->iv == 60 : i == 13 ? !s->h24 : s->h24;
        if (c->value != v) { c->value = v; ctl_invalidate(c); }
    }
}

static long ds_proc(WINDOW *w, int msg, int a, long b)
{
    DSD *s = (DSD *)w->data;
    if (msg == WM_COMMAND && a >= 10 && a <= 14 && (b == CN_CLICKED || b == CN_DBLCLK)) {
        if (a <= 12) s->iv = a == 10 ? 15 : a == 11 ? 30 : 60;
        else s->h24 = (a == 14);
        ds_radios(w, s);
        return 1;
    }
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        int st;
        if (!parse_time(ctl_gettext(w, 20), &st)) {
            msgbox(w, "Please enter a valid starting time, for example 7:00 AM.", "Day Settings", MB_OK | MB_ICONEXCLAM);
            ctl_focus(w, ctl_find(w, 20));
            return 1;
        }
        s->start = st;
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void do_settings(WINDOW *w, CAL *c)
{
    WINDOW *d;
    DSD s;
    char b[16];
    s.c = c; s.iv = c->interval; s.h24 = c->h24; s.start = c->start;
    d = dlg_create(w, "Day Settings", 320, 158, ds_proc, &s);
    if (!d) return;
    ctl_add(d, CT_GROUP, 0, 10, 6, 210, 44, "Interval", 0);
    ctl_add(d, CT_RADIO, 10, 20, 24, 50, 20, "&15", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 11, 80, 24, 50, 20, "&30", 0);
    ctl_add(d, CT_RADIO, 12, 140, 24, 50, 20, "&60", 0);
    ctl_add(d, CT_GROUP, 0, 10, 56, 210, 44, "Hour Format", 0);
    ctl_add(d, CT_RADIO, 13, 20, 74, 60, 20, "1&2", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 14, 100, 74, 60, 20, "2&4", 0);
    ctl_add(d, CT_LABEL, 0, 12, 118, 100, 18, "&Starting Time:", 0);
    time_text(c, c->start, b);
    ctl_add(d, CT_EDIT, 20, 116, 114, 104, 24, b, 0);
    ctl_add(d, CT_BUTTON, IDOK, 234, 12, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 234, 46, 76, 26, "Cancel", 0);
    ds_radios(d, &s);
    ctl_focus(d, ctl_find(d, c->interval == 15 ? 10 : c->interval == 30 ? 11 : 12));
    if (dlg_run(d) != IDOK || !wm_isvalid(w)) return;
    day_commit(c);
    if (s.iv != c->interval || s.h24 != c->h24 || s.start != c->start) c->dirty = 1;
    c->interval = s.iv; c->h24 = s.h24; c->start = s.start;
    goto_day(w, c, c->sel);
}

static void do_special(WINDOW *w, CAL *c)
{
    char b[20];
    int m;
    if (c->view != 0) set_view(w, c, 0);
    b[0] = 0;
    for (;;) {
        if (inputbox(w, "Special Time", "Special &Time (e.g. 9:45 AM):", b, sizeof(b)) != IDOK || !wm_isvalid(w)) return;
        if (parse_time(b, &m)) break;
        msgbox(w, "Please enter a valid time, for example 9:45 AM.", "Calendar", MB_OK | MB_ICONEXCLAM);
        if (!wm_isvalid(w)) return;
    }
    add_slot(c, m, 0, NULL);
    set_field(w, c, 0, slot_index(c, m));
    wm_invalidate(w);
}

static void do_date(WINDOW *w, CAL *c)
{
    char b[20];
    int y, m, d;
    long day;
    day2ymd(c->sel, &y, &m, &d);
    sprintf(b, "%d/%d/%d", m, d, y);
    for (;;) {
        if (inputbox(w, "Show Date", "Show &Date (month/day/year):", b, sizeof(b)) != IDOK || !wm_isvalid(w)) return;
        if (parse_date(b, &day)) break;
        msgbox(w, "Please enter a valid date between 1/1/1980 and 12/31/2099.", "Calendar", MB_OK | MB_ICONEXCLAM);
        if (!wm_isvalid(w)) return;
    }
    goto_day(w, c, day);
}

/* ------------------------------------------------------------ alarms */
static void check_alarms(WINDOW *w, CAL *c, int now)
{
    int i;
    char m[160], t[16];
    if (c->alarmbusy) return;
    day_commit(c);
    for (i = 0; i < c->nent; i++) {
        ENT *e = &c->ent[i];
        if (e->day != c->today || e->min != now || !(e->flags & 1)) continue;
        c->alarmbusy = 1;
        time_text(c, now, t);
        sprintf(m, "%s\n%s", t, e->text ? e->text : "");
        if (cfg_sound) { int k; for (k = 0; k < 3; k++) { sound(1200); delay(50); nosound(); delay(40); } }
        if (w->state == WST_MIN) wm_restore(w);
        msgbox(w, m, "Calendar Alarm", MB_OK | MB_ICONINFO);
        if (!wm_isvalid(w)) return;
        c->alarmbusy = 0;
        break;
    }
}

/* ------------------------------------------------------------ mouse */
static void click(WINDOW *w, CAL *c, int x, int y, int dbl)
{
    int cw = wm_cw(w), at = area_t(), ah = area_h(w), nt = notes_t(w), k;
    if (y < STAT_H) {
        if (x >= 92 && x < 113) c->mdrag = 1;
        else if (x >= 112 && x < 133) c->mdrag = 2;
        else return;
        wm_invalrect(w, 0, 0, cw, STAT_H);
        return;
    }
    if (y >= nt) {
        k = (y - nt - 4) / 16;
        if (k < 0) k = 0;
        if (k > 2) k = 2;
        set_field(w, c, 1, k);
        c->caret = c->anchor = hit_char(c->notes[k], c->hscroll, x - 6);
        update_caret(w, c);
        inval_field(w, c);
        c->mdrag = 3;
        return;
    }
    if (y < at || y >= at + ah) return;
    if (c->view == 0) {
        if (x >= cw - 17) {
            int part;
            RECT cl;
            fix_top(w, c);
            wm_client(w, &cl);
            part = sb_hit(ah + 2, 1, &c->vs, y - (at - 1));
            c->sbtrack = 1;
            sb_track(w, cl.l + cw - 17, cl.t + at - 1, ah + 2, 1, &c->vs, part, NULL);
            if (wm_isvalid(w)) { c->sbtrack = 0; wm_invalrect(w, cw - 17, at - 1, 17, ah + 2); }
            return;
        }
        k = c->top + (y - at) / ROW_H;
        if (k >= c->nslot) return;
        if (k != c->cur || c->focus != 0) set_field(w, c, 0, k);
        if (x >= TXTX) {
            c->caret = c->anchor = hit_char(c->slot[k].text, c->hscroll, x - TXTX);
            if (dbl) { c->anchor = 0; c->caret = strlen(c->slot[k].text); }
            inval_field(w, c);
            update_caret(w, c);
            if (!dbl) c->mdrag = 3;
        }
        return;
    }
    /* month grid */
    {
        int y0, m0, d0, first, cwid = (cw - 12) / 7, chgt = (ah - 26 - 20 - 4) / 6, gy = at + 46, col, row, n;
        long mon0;
        if (chgt < 12) chgt = 12;
        if (x < 6 || y < gy) return;
        col = (x - 6) / cwid; row = (y - gy) / chgt;
        if (col > 6 || row > 5) return;
        day2ymd(c->sel, &y0, &m0, &d0);
        mon0 = ymd2day(y0, m0, 1);
        first = weekday(mon0);
        n = row * 7 + col - first + 1;
        if (n < 1 || n > mdays(y0, m0)) return;
        if (c->focus != 0) { inval_field(w, c); c->focus = 0; wm_hidecaret(w); }
        if (mon0 + n - 1 != c->sel) goto_day(w, c, mon0 + n - 1);
        wm_invalidate(w);
        if (dbl) set_view(w, c, 0);
    }
}

/* ------------------------------------------------------------ window procedure */
static long proc(WINDOW *w, int msg, int a, long b)
{
    CAL *c = (CAL *)w->data;
    int vis, max;
    char *f;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("CALENDAR");
        w->bg = BG_NONE;
        w->cursor = CUR_ARROW;
        return 0;
    case WM_PAINT:
        paint_status(w, c);
        if (c->view == 0) paint_day(w, c); else paint_month(w, c);
        paint_notes(w, c);
        return 1;
    case WM_SIZE:
        if (w->state != WST_MIN) { fix_top(w, c); update_caret(w, c); }
        wm_invalidate(w);
        return 0;
    case WM_SETTINGS:
    case WM_ACTIVATE:
        wm_invalidate(w);
        return 0;
    case WM_TIMER: {
        struct time t;
        int now;
        long td;
        gettime(&t);
        now = t.ti_hour * 60 + t.ti_min;
        if (now != c->lastmin) {
            c->lastmin = now;
            td = today_day();
            if (td != c->today) { c->today = td; wm_invalidate(w); }
            wm_invalrect(w, 0, 0, 90, STAT_H);
            check_alarms(w, c, now);
        }
        return 1;
    }
    case WM_VSCROLL:
        if (c->view != 0) return 1;
        fix_top(w, c);
        c->vs.pos = sb_newpos(&c->vs, a, b);
        if (c->vs.pos != c->top) {
            c->top = c->vs.pos;
            wm_invalrect(w, 0, area_t() - 1, wm_cw(w), area_h(w) + 2);
            update_caret(w, c);
        }
        return 1;
    case WM_LBUTTONDOWN:
        click(w, c, a, (int)b, 0);
        return 1;
    case WM_LBUTTONDBLCLK:
        click(w, c, a, (int)b, 1);
        return 1;
    case WM_MOUSEMOVE:
        if (c->mdrag == 3 && (ms_b & 1)) {
            RECT r;
            f = field(c, &max);
            if (!f) return 1;
            field_rect(w, c, &r);
            a = hit_char(f, c->hscroll, a - r.l);
            if (a != c->caret) { c->caret = a; inval_field(w, c); update_caret(w, c); }
        }
        return 1;
    case WM_LBUTTONUP:
        if (c->mdrag == 1 || c->mdrag == 2) {
            int dir = c->mdrag == 1 ? -1 : 1, in;
            in = (int)b >= 3 && (int)b < 23 && a >= (dir < 0 ? 92 : 112) && a < (dir < 0 ? 113 : 133);
            c->mdrag = 0;
            wm_invalrect(w, 0, 0, wm_cw(w), STAT_H);
            if (in) step(w, c, dir);
        }
        c->mdrag = 0;
        return 1;
    case WM_KEY:
        vis = vis_rows(w);
        switch (a) {
        case K_F4: wm_send(w, WM_COMMAND, CM_DATE, 0); return 1;
        case K_F5: wm_send(w, WM_COMMAND, CM_ALARM, 0); return 1;
        case K_F6: wm_send(w, WM_COMMAND, CM_MARK, 0); return 1;
        case K_F7: wm_send(w, WM_COMMAND, CM_SPECIAL, 0); return 1;
        case K_F8: set_view(w, c, 0); return 1;
        case K_F9: set_view(w, c, 1); return 1;
        case K_CPGUP: step(w, c, -1); return 1;
        case K_CPGDN: step(w, c, 1); return 1;
        case K_TAB: case K_STAB:
            set_field(w, c, !c->focus, !c->focus ? c->nline : c->cur);
            wm_invalidate(w);
            return 1;
        }
        if (c->focus == 1) {
            if (a == K_UP && c->nline > 0) { set_field(w, c, 1, c->nline - 1); return 1; }
            if ((a == K_DOWN || a == K_ENTER) && c->nline < 2) { set_field(w, c, 1, c->nline + 1); return 1; }
            if (a == K_UP || a == K_DOWN || a == K_ENTER) return 1;
            return ed_key(w, c, a, (int)b);
        }
        if (c->view == 1) {
            long nd = c->sel;
            if (a == K_LEFT) nd--;
            else if (a == K_RIGHT) nd++;
            else if (a == K_UP) nd -= 7;
            else if (a == K_DOWN) nd += 7;
            else if (a == K_PGUP) nd = add_months(nd, -1);
            else if (a == K_PGDN) nd = add_months(nd, 1);
            else if (a == K_HOME) { int y, m, d; day2ymd(nd, &y, &m, &d); nd = ymd2day(y, m, 1); }
            else if (a == K_END) { int y, m, d; day2ymd(nd, &y, &m, &d); nd = ymd2day(y, m, mdays(y, m)); }
            else if (a == K_ENTER) { set_view(w, c, 0); return 1; }
            else return 0;
            if (nd >= 0 && nd <= last_day()) goto_day(w, c, nd);
            return 1;
        }
        switch (a) {
        case K_UP: if (c->cur > 0) set_field(w, c, 0, c->cur - 1); return 1;
        case K_DOWN: case K_ENTER: if (c->cur < c->nslot - 1) set_field(w, c, 0, c->cur + 1); return 1;
        case K_PGUP:
            c->top -= vis; if (c->top < 0) c->top = 0;
            set_field(w, c, 0, c->cur - vis < 0 ? 0 : c->cur - vis);
            wm_invalidate(w);
            return 1;
        case K_PGDN:
            c->top += vis;
            set_field(w, c, 0, c->cur + vis >= c->nslot ? c->nslot - 1 : c->cur + vis);
            wm_invalidate(w);
            return 1;
        case K_CHOME: set_field(w, c, 0, 0); wm_invalidate(w); return 1;
        case K_CEND: set_field(w, c, 0, c->nslot - 1); wm_invalidate(w); return 1;
        }
        return ed_key(w, c, a, (int)b);
    case WM_INITMENU:
        menu_check(m_bar, CM_DAY, c->view == 0);
        menu_check(m_bar, CM_MONTH, c->view == 1);
        menu_check(m_bar, CM_ALARM, c->view == 0 && c->nslot && c->slot[c->cur].alarm);
        menu_gray(m_bar, CM_ALARM, c->view != 0);
        f = field(c, &max);
        menu_gray(m_bar, CM_CUT, !f || c->caret == c->anchor);
        menu_gray(m_bar, CM_COPY, !f || c->caret == c->anchor);
        {
            unsigned n;
            char far *t = clip_gettext(&n);
            menu_gray(m_bar, CM_PASTE, !f || !t || !n);
        }
        return 0;
    case WM_COMMAND:
        switch (a) {
        case CM_NEW:
            if (!ask_save(w, c)) return 1;
            ent_clear(c);
            c->path[0] = 0;
            c->dirty = 0;
            c->interval = 60; c->h24 = 0; c->start = 7 * 60;
            day_load(c);
            set_title(w, c);
            goto_day(w, c, c->today);
            return 1;
        case CM_OPEN: {
            char p[96];
            if (!ask_save(w, c)) return 1;
            if (c->path[0]) str_ncpy(p, c->path, 96); else path_join(p, g_home, "DATA\\*.CAL");
            if (filedlg(w, "Open", p, "Calendar Files (*.CAL)|*.CAL|All Files (*.*)|*.*", 0) != IDOK || !wm_isvalid(w)) return 1;
            cal_load(w, c, p);
            goto_day(w, c, c->sel);
            return 1;
        }
        case CM_SAVE: do_save(w, c); return 1;
        case CM_SAVEAS: day_commit(c); save_as(w, c); return 1;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); return 1;
        case CM_CUT: case CM_COPY: case CM_PASTE:
            f = field(c, &max);
            if (!f) return 1;
            if (a == CM_PASTE) ed_paste(c, f, max); else ed_copy(c, f, a == CM_CUT);
            inval_field(w, c);
            update_caret(w, c);
            return 1;
        case CM_DAY: set_view(w, c, 0); return 1;
        case CM_MONTH: set_view(w, c, 1); return 1;
        case CM_TODAY: c->today = today_day(); goto_day(w, c, c->today); return 1;
        case CM_PREV: step(w, c, -1); return 1;
        case CM_NEXT: step(w, c, 1); return 1;
        case CM_DATE: do_date(w, c); return 1;
        case CM_ALARM:
            if (c->view != 0 || !c->nslot) return 1;
            c->slot[c->cur].alarm = !c->slot[c->cur].alarm;
            c->dirty = 1;
            wm_invalrect(w, 0, area_t() + (c->cur - c->top) * ROW_H, TXTX, ROW_H);
            return 1;
        case CM_MARK: do_mark(w, c); return 1;
        case CM_SPECIAL: do_special(w, c); return 1;
        case CM_SETTINGS: do_settings(w, c); return 1;
        case CM_ABOUT:
            aboutbox(w, "Calendar", "Appointment calendar with day and month views, alarms and notes.", w->icon);
            return 1;
        }
        return 0;
    case WM_QUERYEND:
        return ask_save(w, c);
    case WM_SAVESTATE:
        day_commit(c);
        if (b && c->path[0]) str_ncpy((char *)(void far *)b, c->path, 128);
        return 1;
    case WM_CLOSE:
        if (!ask_save(w, c)) return 1;
        wm_destroy(w);
        return 1;
    case WM_DESTROY:
        if (c) {
            ent_clear(c);
            if (c->ent) free(c->ent);
            if (c->slot) free(c->slot);
            free(c);
        }
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *calendar_main(const char *args)
{
    CAL *c;
    WINDOW *w;
    struct time t;
    c = (CAL *)calloc(1, sizeof(CAL));
    if (c) c->slot = (SLOT *)malloc(MAXSLOT * sizeof(SLOT));
    if (!c || !c->slot) {
        if (c) free(c);
        msgbox(active, "Not enough memory to run Calendar.", "Calendar", MB_OK | MB_ICONSTOP);
        return NULL;
    }
    c->interval = 60; c->start = 7 * 60;
    c->today = c->sel = today_day();
    gettime(&t);
    c->lastmin = t.ti_hour * 60 + t.ti_min;
    day_load(c);
    w = wm_create("Calendar - (untitled)", CW_DEFAULT, CW_DEFAULT, 440, 400, WS_OVERLAPPED, proc, c, NULL);
    if (!w) { free(c->slot); free(c); return NULL; }
    w->minw = 300;
    w->minh = 220;
    while (args && *args == ' ') args++;
    if (args && *args) cal_load(w, c, args);
    goto_day(w, c, c->today);
    wm_settimer(w, 1000);
    return w;
}

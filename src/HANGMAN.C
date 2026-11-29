/* HANGMAN.C - Hangman word guessing game */
#include "wrld.h"
#include <ctype.h>

#define MAXCAT  12
#define MAXWORD 15

#define CW 488
#define CH 318
#define PX 10                       /* gallows panel */
#define PY 10
#define PW 202
#define PH 228
#define WX 222                      /* word panel */
#define WY 10
#define WW 256
#define WH 228
#define KX 11                       /* keyboard */
#define KY 248
#define KW 34
#define KH 28
#define KP 36

#define CM_NEW    101
#define CM_EASY   102
#define CM_NORMAL 103
#define CM_STATS  104
#define CM_EXIT   105
#define CM_ABOUT  106
#define CM_CAT    300               /* 300 = any, 301.. = categories */
#define ID_KEY    200

#define GS_PLAY 0
#define GS_WON  1
#define GS_LOST 2

typedef struct {
    char word[MAXWORD + 1];
    char cat[16];
    char used[26];
    int misses, maxmiss, state;
    int category;                   /* -1 = any */
    char missed[27];
} HANG;

static char catname[MAXCAT][16];
static int ncat = -1;
static char lastword[MAXWORD + 1];

static MENUITEM m_cat[MAXCAT + 3] = {
    {"&Any Category", CM_CAT, 0, NULL},
    {"-", 0, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_game[] = {
    {"&New Game\tF2", CM_NEW, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Category", 0, 0, m_cat},
    {"-", 0, 0, NULL},
    {"&Easy (8 misses)", CM_EASY, 0, NULL},
    {"N&ormal (6 misses)", CM_NORMAL, 0, NULL},
    {"-", 0, 0, NULL},
    {"&Statistics...", CM_STATS, 0, NULL},
    {"-", 0, 0, NULL},
    {"E&xit", CM_EXIT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = {
    {"&About Hangman...", CM_ABOUT, 0, NULL},
    {NULL, 0, 0, NULL}
};
static MENUITEM m_bar[] = {
    {"&Game", 0, 0, m_game},
    {"&Help", 0, 0, m_help},
    {NULL, 0, 0, NULL}
};

static const char sec[] = "Hangman";
/* misses needed before each part appears: base, post, beam, rope, head, body, arms, legs, face */
static const int need_easy[11] = {1, 1, 2, 3, 4, 5, 6, 6, 7, 7, 8};
static const int need_norm[11] = {0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 6};

/* ------------------------------------------------------------ word list */
static FILE *open_list(void)
{
    char path[96];
    path_join(path, g_home, "DATA\\HANGMAN.TXT");
    return fopen(path, "r");
}

/* trims the line; returns 1 = word, 2 = [category] header, 0 = nothing */
static int parse_line(char *s)
{
    int n, i, j;
    n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
    i = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    if (i) memmove(s, s + i, strlen(s + i) + 1);
    if (!s[0] || s[0] == ';' || s[0] == '#') return 0;
    if (s[0] == '[') {
        for (i = 1, j = 0; s[i] && s[i] != ']'; i++) s[j++] = s[i];
        s[j] = 0;
        return s[0] ? 2 : 0;
    }
    if ((int)strlen(s) > MAXWORD) return 0;
    for (i = 0; s[i]; i++) {
        s[i] = toupper(s[i]);
        if (!(s[i] == ' ' || (s[i] >= 'A' && s[i] <= 'Z'))) return 0;
    }
    return 1;
}

static void load_categories(void)
{
    FILE *f;
    char line[80];
    int i;
    if (ncat >= 0) return;
    ncat = 0;
    f = open_list();
    if (f) {
        while (fgets(line, sizeof(line), f) && ncat < MAXCAT)
            if (parse_line(line) == 2) {
                catname[ncat][0] = '&';
                str_ncpy(catname[ncat] + 1, line, 15);
                ncat++;
            }
        fclose(f);
    }
    for (i = 0; i < ncat; i++) {
        m_cat[2 + i].text = catname[i];
        m_cat[2 + i].id = CM_CAT + 1 + i;
        m_cat[2 + i].flags = 0;
        m_cat[2 + i].sub = NULL;
    }
    if (!ncat) m_cat[1].text = NULL;
    else m_cat[2 + ncat].text = NULL;
}

/* category -1 = any; picks a random word into d->word / d->cat */
static int pick_word(HANG *d)
{
    FILE *f;
    char line[80], cur[16];
    int pass, n = 0, k = 0, target = 0, ci, t, tries;
    for (tries = 0; tries < 3; tries++) {
        f = open_list();
        if (!f) break;
        for (pass = 0; pass < 2; pass++) {
            rewind(f);
            ci = -1; k = 0; cur[0] = 0;
            while (fgets(line, sizeof(line), f)) {
                t = parse_line(line);
                if (t == 2) { ci++; str_ncpy(cur, line, 16); continue; }
                if (t != 1 || ci < 0) continue;
                if (d->category >= 0 && ci != d->category) continue;
                if (pass == 1 && k == target) {
                    str_ncpy(d->word, line, MAXWORD + 1);
                    str_ncpy(d->cat, cur, 16);
                    break;
                }
                k++;
            }
            if (pass == 0) {
                n = k;
                if (!n) break;
                target = (int)(((long)rand() * n) / 32768L);
            }
        }
        fclose(f);
        if (!n) break;
        if (strcmp(d->word, lastword)) break;
    }
    if (!n) {
        if (d->category >= 0) { d->category = -1; return pick_word(d); }
        strcpy(d->word, "WINDOWS");
        strcpy(d->cat, "Computers");
    }
    strcpy(lastword, d->word);
    return 1;
}

/* ------------------------------------------------------------ drawing */
static void sunken(int x, int y, int w, int h)
{
    g_hline(x, y, w - 1, C_GRAY);
    g_vline(x, y, h - 1, C_GRAY);
    g_hline(x, y + h - 1, w, C_WHITE);
    g_vline(x + w - 1, y, h, C_WHITE);
    g_rect(x + 1, y + 1, w - 2, h - 2, C_BLACK);
}

static void wood(int x, int y, int w, int h)
{
    g_dither(x + 1, y + 1, w - 2, h - 2, C_MAROON, C_OLIVE);
    g_hline(x + 1, y + 1, w - 2, C_OLIVE);
    g_rect(x, y, w, h, C_BLACK);
}

static int has_part(HANG *d, int p)
{
    int m = d->misses;
    return m >= (d->maxmiss >= 8 ? need_easy[p] : need_norm[p]);
}

static void paint_gallows(HANG *d)
{
    int x = PX + 2, y = PY + 2, w = PW - 4, h = PH - 4, i, cx, hx, hy;
    int pts[8];
    sunken(PX, PY, PW, PH);
    g_fill(x, y, w, 190, C_WHITE);
    g_hline(x, y + 190, w, C_GREEN);
    g_dither(x, y + 191, w, h - 191, C_GREEN, C_LIME);
    for (i = 0; i < w; i += 7) g_vline(x + i + 3, y + 189 - (i % 3), 2 + (i % 3), C_GREEN);
    if (has_part(d, 0)) {
        wood(x + 16, y + 180, 160, 12);
        g_fill(x + 30, y + 192, 10, 4, C_BLACK);
        g_fill(x + 154, y + 192, 10, 4, C_BLACK);
    }
    if (has_part(d, 1)) wood(x + 36, y + 14, 14, 167);
    if (has_part(d, 2)) {
        wood(x + 36, y + 14, 118, 13);
        pts[0] = x + 49; pts[1] = y + 52;
        pts[2] = x + 75; pts[3] = y + 26;
        pts[4] = x + 89; pts[5] = y + 26;
        pts[6] = x + 49; pts[7] = y + 66;
        for (i = 27; i < 66; i++) {
            int l = i <= 52 ? 75 - (i - 26) : 49, r = 89 - (i - 26);
            if (r > l) g_dither(x + l, y + i, r - l, 1, C_MAROON, C_OLIVE);
        }
        g_polygon(4, pts, C_BLACK, 0);
        g_fill(x + 137, y + 18, 3, 3, C_BLACK);
    }
    cx = x + 132;
    if (has_part(d, 3)) {
        g_fill(cx - 1, y + 27, 3, 30, C_OLIVE);
        g_vline(cx - 2, y + 27, 30, C_BLACK);
        g_vline(cx + 2, y + 27, 30, C_BLACK);
        for (i = 0; i < 30; i += 4) g_pixel(cx, y + 28 + i, C_MAROON);
    }
    hx = cx; hy = y + 72;
    if (has_part(d, 5)) g_thickline(cx, hy + 14, cx, hy + 66, C_BLACK, 3);
    if (has_part(d, 6)) g_thickline(cx, hy + 26, cx - 24, hy + 50, C_BLACK, 3);
    if (has_part(d, 7)) g_thickline(cx, hy + 26, cx + 24, hy + 50, C_BLACK, 3);
    if (has_part(d, 8)) g_thickline(cx, hy + 66, cx - 20, hy + 102, C_BLACK, 3);
    if (has_part(d, 9)) g_thickline(cx, hy + 66, cx + 20, hy + 102, C_BLACK, 3);
    if (has_part(d, 4)) {
        g_ellipse(hx - 14, hy - 14, 29, 29, C_YELLOW, 1);
        g_ellipse(hx - 14, hy - 14, 29, 29, C_BLACK, 0);
        g_ellipse(hx - 13, hy - 13, 27, 27, C_BLACK, 0);
        if (has_part(d, 3)) {
            g_fill(cx - 1, hy - 16, 3, 3, C_OLIVE);
            g_hline(cx - 6, hy + 15, 13, C_OLIVE);
            g_hline(cx - 5, hy + 16, 11, C_MAROON);
        }
        if (d->state == GS_LOST) {
            for (i = -2; i <= 2; i++) {
                g_pixel(hx - 6 + i, hy - 4 + i, C_BLACK); g_pixel(hx - 6 + i, hy - 4 - i, C_BLACK);
                g_pixel(hx + 6 + i, hy - 4 + i, C_BLACK); g_pixel(hx + 6 + i, hy - 4 - i, C_BLACK);
            }
            g_hline(hx - 5, hy + 6, 11, C_BLACK);
            g_fill(hx + 1, hy + 7, 4, 3, C_RED);
        } else if (d->state == GS_WON) {
            g_fill(hx - 7, hy - 5, 3, 3, C_BLACK);
            g_fill(hx + 5, hy - 5, 3, 3, C_BLACK);
            g_pixel(hx - 7, hy + 3, C_BLACK); g_pixel(hx + 7, hy + 3, C_BLACK);
            g_hline(hx - 6, hy + 4, 2, C_BLACK); g_hline(hx + 5, hy + 4, 2, C_BLACK);
            g_hline(hx - 4, hy + 5, 9, C_BLACK);
        } else {
            g_fill(hx - 7, hy - 5, 3, 3, C_BLACK);
            g_fill(hx + 5, hy - 5, 3, 3, C_BLACK);
            if (d->misses >= d->maxmiss - 1) {
                g_hline(hx - 4, hy + 5, 9, C_BLACK);
                g_pixel(hx - 5, hy + 6, C_BLACK); g_pixel(hx + 5, hy + 6, C_BLACK);
            } else g_hline(hx - 4, hy + 5, 9, C_BLACK);
        }
    }
}

static void paint_word(HANG *d)
{
    int n = strlen(d->word), pitch, x0, i, x, y, font = FNT_SYSTEM | FS_BOLD, c;
    char buf[64];
    int st;
    sunken(WX, WY, WW, WH);
    g_fill(WX + 2, WY + 2, WW - 4, WH - 4, C_WHITE);
    sprintf(buf, "Category: %s", d->cat);
    g_textc(WX + 2, WY + 12, WW - 4, buf, FNT_SYSTEM, C_BLACK);
    pitch = (WW - 24) / (n ? n : 1);
    if (pitch > 24) pitch = 24;
    x0 = WX + (WW - pitch * n) / 2;
    y = WY + 54;
    for (i = 0; i < n; i++) {
        x = x0 + i * pitch;
        if (d->word[i] == ' ') continue;
        g_fill(x + 2, y + 22, pitch - 4, 2, C_BLACK);
        if (d->used[d->word[i] - 'A']) c = d->state == GS_WON ? C_GREEN : C_BLACK;
        else if (d->state == GS_LOST) c = C_RED;
        else continue;
        g_char(x + (pitch - t_charw(font, d->word[i])) / 2, y + 3, d->word[i], font, c);
    }
    sprintf(buf, "Misses: %d of %d", d->misses, d->maxmiss);
    g_textc(WX + 2, WY + 104, WW - 4, buf, FNT_SYSTEM, C_BLACK);
    g_hline(WX + 20, WY + 128, WW - 40, C_GRAY);
    g_textc(WX + 2, WY + 134, WW - 4, "Wrong guesses:", FNT_SANS, C_GRAY);
    n = strlen(d->missed);
    x = WX + (WW - n * 18) / 2;
    for (i = 0; i < n; i++)
        g_char(x + i * 18 + (18 - t_charw(font, d->missed[i])) / 2, WY + 152, d->missed[i], font, C_RED);
    if (!n) g_textc(WX + 2, WY + 152, WW - 4, "(none)", FNT_SANS, C_GRAY);
    if (d->state == GS_WON) g_textc(WX + 2, WY + 180, WW - 4, "You win! Well done.", FNT_SYSTEM | FS_BOLD, C_GREEN);
    else if (d->state == GS_LOST) g_textc(WX + 2, WY + 180, WW - 4, "Sorry, you are hanged!", FNT_SYSTEM | FS_BOLD, C_RED);
    else g_textc(WX + 2, WY + 180, WW - 4, "Guess a letter.", FNT_SYSTEM, C_NAVY);
    st = ini_getint(cfg, sec, "Streak", 0);
    sprintf(buf, "Won: %d   Lost: %d   Streak: %d", ini_getint(cfg, sec, "Won", 0), ini_getint(cfg, sec, "Lost", 0), st);
    g_textc(WX + 2, WY + 204, WW - 4, buf, FNT_SANS, C_BLACK);
}

/* ------------------------------------------------------------ game */
static void new_game(WINDOW *w, HANG *d)
{
    int i;
    memset(d->used, 0, sizeof(d->used));
    d->missed[0] = 0;
    d->misses = 0;
    d->state = GS_PLAY;
    pick_word(d);
    for (i = 0; i < 26; i++) ctl_enable(w, ID_KEY + i, 1);
    wm_invalidate(w);
}

static void end_game(WINDOW *w, HANG *d, int won)
{
    int i, s;
    char msg[96];
    d->state = won ? GS_WON : GS_LOST;
    for (i = 0; i < 26; i++) ctl_enable(w, ID_KEY + i, 0);
    if (won) {
        ini_setint(cfg, sec, "Won", ini_getint(cfg, sec, "Won", 0) + 1);
        s = ini_getint(cfg, sec, "Streak", 0) + 1;
        ini_setint(cfg, sec, "Streak", s);
        if (s > ini_getint(cfg, sec, "Best", 0)) ini_setint(cfg, sec, "Best", s);
        sprintf(msg, "Congratulations! You guessed the word\n%s\nwith %d miss%s.\n\nPlay again?", d->word, d->misses, d->misses == 1 ? "" : "es");
    } else {
        ini_setint(cfg, sec, "Lost", ini_getint(cfg, sec, "Lost", 0) + 1);
        ini_setint(cfg, sec, "Streak", 0);
        sprintf(msg, "Sorry, you lost.\nThe word was\n%s\n\nPlay again?", d->word);
    }
    wm_invalidate(w);
    if (msgbox(w, msg, "Hangman", MB_YESNO | (won ? MB_ICONINFO : MB_ICONEXCLAM)) == IDYES && wm_isvalid(w))
        new_game(w, d);
}

static void guess(WINDOW *w, HANG *d, int ch)
{
    int i, hit = 0, left = 0, n;
    if (d->state != GS_PLAY) return;
    ch = toupper(ch);
    if (ch < 'A' || ch > 'Z') return;
    if (d->used[ch - 'A']) { wm_beep(); return; }
    d->used[ch - 'A'] = 1;
    ctl_enable(w, ID_KEY + ch - 'A', 0);
    for (i = 0; d->word[i]; i++) {
        if (d->word[i] == ch) hit = 1;
        if (d->word[i] != ' ' && !d->used[d->word[i] - 'A']) left++;
    }
    if (!hit) {
        n = strlen(d->missed);
        d->missed[n] = (char)ch; d->missed[n + 1] = 0;
        d->misses++;
    }
    wm_invalrect(w, 0, 0, CW, KY - 2);
    if (!left) end_game(w, d, 1);
    else if (d->misses >= d->maxmiss) end_game(w, d, 0);
}

/* ------------------------------------------------------------ statistics */
static void stats_fill(WINDOW *g)
{
    char b[48];
    int won = ini_getint(cfg, sec, "Won", 0), lost = ini_getint(cfg, sec, "Lost", 0), tot = won + lost;
    sprintf(b, "%d", tot); ctl_settext(g, 20, b);
    sprintf(b, "%d", won); ctl_settext(g, 21, b);
    sprintf(b, "%d", lost); ctl_settext(g, 22, b);
    sprintf(b, "%d%%", tot ? (int)((long)won * 100 / tot) : 0); ctl_settext(g, 23, b);
    sprintf(b, "%d", ini_getint(cfg, sec, "Streak", 0)); ctl_settext(g, 24, b);
    sprintf(b, "%d", ini_getint(cfg, sec, "Best", 0)); ctl_settext(g, 25, b);
}

static long stats_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && a == 30 && b == CN_CLICKED) {
        if (msgbox(w, "Reset all Hangman statistics?", "Statistics", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            ini_setint(cfg, sec, "Won", 0);
            ini_setint(cfg, sec, "Lost", 0);
            ini_setint(cfg, sec, "Streak", 0);
            ini_setint(cfg, sec, "Best", 0);
            stats_fill(w);
        }
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void stats_dialog(WINDOW *w)
{
    static const char *lbl[6] = {"Games played:", "Games won:", "Games lost:", "Winning rate:", "Current streak:", "Longest streak:"};
    WINDOW *g;
    int i;
    g = dlg_create(w, "Hangman Statistics", 300, 176, stats_proc, NULL);
    if (!g) return;
    ctl_add(g, CT_GROUP, 0, 12, 6, 186, 158, "Results", 0);
    for (i = 0; i < 6; i++) {
        ctl_add(g, CT_LABEL, 0, 22, 28 + i * 22, 120, 18, lbl[i], 0);
        ctl_add(g, CT_LABEL, 20 + i, 142, 28 + i * 22, 44, 18, "", CF_RIGHT);
    }
    stats_fill(g);
    ctl_add(g, CT_BUTTON, IDOK, 212, 14, 76, 26, "OK", CF_DEFAULT);
    ctl_add(g, CT_BUTTON, 30, 212, 48, 76, 26, "&Reset", 0);
    ctl_focus(g, ctl_find(g, IDOK));
    dlg_run(g);
}

/* ------------------------------------------------------------ window */
static long hang_proc(WINDOW *w, int msg, int a, long b)
{
    HANG *d = (HANG *)w->data;
    int i;
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("HANGMAN");
        w->bg = BG_FACE;
        return 0;
    case WM_PAINT:
        if (g_visible(PX, PY, PW, PH)) paint_gallows(d);
        if (g_visible(WX, WY, WW, WH)) paint_word(d);
        return 1;
    case WM_INITMENU:
        menu_check(m_bar, CM_EASY, d->maxmiss >= 8);
        menu_check(m_bar, CM_NORMAL, d->maxmiss < 8);
        for (i = -1; i < ncat; i++) menu_check(m_bar, CM_CAT + 1 + i, d->category == i);
        return 0;
    case WM_KEY:
        if (a == K_F2) { new_game(w, d); return 1; }
        if (a < 128 && isalpha(a) && !(b & (KS_CTRL | KS_ALT))) { guess(w, d, a); return 1; }
        return 0;
    case WM_COMMAND:
        if (a >= ID_KEY && a < ID_KEY + 26) { guess(w, d, 'A' + a - ID_KEY); return 1; }
        if (a >= CM_CAT && a <= CM_CAT + ncat) {
            d->category = a - CM_CAT - 1;
            ini_setint(cfg, sec, "Category", d->category);
            new_game(w, d);
            return 1;
        }
        switch (a) {
        case CM_NEW: new_game(w, d); break;
        case CM_EASY: case CM_NORMAL:
            d->maxmiss = a == CM_EASY ? 8 : 6;
            ini_setint(cfg, sec, "Misses", d->maxmiss);
            new_game(w, d);
            break;
        case CM_STATS: stats_dialog(w); if (wm_isvalid(w)) wm_invalidate(w); break;
        case CM_EXIT: wm_send(w, WM_CLOSE, 0, 0); break;
        case CM_ABOUT:
            aboutbox(w, "Hangman", "Guess the hidden word one letter at a time before the gallows is complete. Click the letter buttons or type on the keyboard.", w->icon);
            break;
        }
        return 1;
    case WM_DESTROY:
        if (d) free(d);
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *hangman_main(const char *args)
{
    HANG *d;
    WINDOW *w;
    int i;
    char t[2];
    (void)args;
    d = (HANG *)calloc(1, sizeof(HANG));
    if (!d) { msgbox(active, "Not enough memory to run Hangman.", "Hangman", MB_OK | MB_ICONSTOP); return NULL; }
    if (args && *args >= '0' && *args <= '9') srand((unsigned)atoi(args));
    else srand((unsigned)tick_ms());
    load_categories();
    d->maxmiss = ini_getint(cfg, sec, "Misses", 6) >= 8 ? 8 : 6;
    d->category = ini_getint(cfg, sec, "Category", -1);
    if (d->category < -1 || d->category >= ncat) d->category = -1;
    w = wm_create("Hangman", CW_DEFAULT, CW_DEFAULT, 300, 200, WS_FIXEDWIN, hang_proc, d, NULL);
    if (!w) { free(d); return NULL; }
    wm_sizeclient(w, CW, CH);
    t[1] = 0;
    for (i = 0; i < 26; i++) {
        CONTROL *c;
        t[0] = (char)('A' + i);
        c = ctl_add(w, CT_BUTTON, ID_KEY + i, KX + (i % 13) * KP, KY + (i / 13) * (KH + 4), KW, KH, t, CF_NOFOCUS);
        if (c) c->font = FNT_SYSTEM | FS_BOLD;
    }
    new_game(w, d);
    {
        int x = w->r.l, y = w->r.t, ww = w->r.r - w->r.l, hh = w->r.b - w->r.t;
        if (x + ww > SCR_W) x = SCR_W - ww;
        if (y + hh > SCR_H) y = SCR_H - hh;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        wm_setrect(w, x, y, ww, hh);
    }
    return w;
}

/* CONTROL.C - Control Panel and its applets */
#include "wrld.h"
#include <dir.h>

extern const char *sc_names[SC_COUNT];
int scheme_count(void);
const char *scheme_name(int i);
void scheme_get(int i, BYTE *c);
int pattern_count(void);
const char *pattern_name(int i);
const BYTE *pattern_bits(int i);

typedef struct { const char *name, *icon, *desc; } APPLET;
static const APPLET applets[] = {
    {"Color", "CPCOLOR", "Changes the screen colors"},
    {"Fonts", "CPFONTS", "Shows the installed fonts"},
    {"Ports", "CPPORTS", "Shows the serial and parallel ports"},
    {"Mouse", "CPMOUSE", "Changes the mouse settings"},
    {"Desktop", "CPDESK", "Changes the desktop appearance"},
    {"Keyboard", "CPKEYB", "Changes the keyboard repeat rate"},
    {"Date/Time", "CPDATE", "Changes the system date and time"},
    {"Sound", "CPSOUND", "Enables or disables system sounds"},
    {"System", "SYSINFO", "Shows information about this computer"},
};
#define NAPPLET 9

typedef struct { int sel; } CP;
static WINDOW *cpw;

static MENUITEM m_set[] = {
    {"&Color...", 100, 0, NULL}, {"&Fonts...", 101, 0, NULL}, {"&Ports...", 102, 0, NULL},
    {"&Mouse...", 103, 0, NULL}, {"&Desktop...", 104, 0, NULL}, {"&Keyboard...", 105, 0, NULL},
    {"Date/&Time...", 106, 0, NULL}, {"&Sound...", 107, 0, NULL}, {"S&ystem...", 108, 0, NULL},
    {"-", 0, 0, NULL}, {"E&xit", 199, 0, NULL}, {NULL, 0, 0, NULL}
};
static MENUITEM m_help[] = { {"&About Control Panel...", 200, 0, NULL}, {NULL, 0, 0, NULL} };
static MENUITEM m_bar[] = { {"&Settings", 0, 0, m_set}, {"&Help", 0, 0, m_help}, {NULL, 0, 0, NULL} };

/* ------------------------------------------------------------ Color */
typedef struct { BYTE c[SC_COUNT]; int elem, expanded; } COLD;

static void preview(COLD *cd, int x, int y)
{
    BYTE save[SC_COUNT];
    memcpy(save, syscol, SC_COUNT);
    memcpy(syscol, cd->c, SC_COUNT);
    g_fill(x, y, 260, 170, SYSC(SC_DESKTOP));
    /* inactive window */
    g_rect(x + 8, y + 8, 200, 70, SYSC(SC_WINDOWFRAME));
    g_rect(x + 9, y + 9, 198, 68, SYSC(SC_INACTIVEBORDER));
    g_rect(x + 10, y + 10, 196, 66, SYSC(SC_INACTIVEBORDER));
    g_rect(x + 11, y + 11, 194, 64, SYSC(SC_WINDOWFRAME));
    g_fill(x + 12, y + 12, 192, 18, SYSC(SC_INACTIVECAPTION));
    g_textc(x + 12, y + 13, 192, "Inactive", FNT_SYSTEM, SYSC(SC_INACTIVECAPTIONTEXT));
    g_hline(x + 12, y + 30, 192, SYSC(SC_WINDOWFRAME));
    g_fill(x + 12, y + 31, 192, 43, SYSC(SC_APPWORKSPACE));
    /* active window */
    g_rect(x + 30, y + 40, 222, 122, SYSC(SC_WINDOWFRAME));
    g_rect(x + 31, y + 41, 220, 120, SYSC(SC_ACTIVEBORDER));
    g_rect(x + 32, y + 42, 218, 118, SYSC(SC_ACTIVEBORDER));
    g_rect(x + 33, y + 43, 216, 116, SYSC(SC_WINDOWFRAME));
    g_fill(x + 34, y + 44, 214, 18, SYSC(SC_ACTIVECAPTION));
    g_textc(x + 34, y + 45, 214, "Active", FNT_SYSTEM, SYSC(SC_CAPTIONTEXT));
    g_hline(x + 34, y + 62, 214, SYSC(SC_WINDOWFRAME));
    g_fill(x + 34, y + 63, 214, 18, SYSC(SC_MENU));
    g_text(x + 40, y + 64, "File", FNT_SYSTEM, SYSC(SC_MENUTEXT));
    g_text(x + 76, y + 64, "Edit", FNT_SYSTEM, SYSC(SC_GRAYTEXT));
    g_fill(x + 114, y + 63, 48, 18, SYSC(SC_HIGHLIGHT));
    g_text(x + 118, y + 64, "Help", FNT_SYSTEM, SYSC(SC_HIGHLIGHTTEXT));
    g_hline(x + 34, y + 81, 214, SYSC(SC_WINDOWFRAME));
    g_fill(x + 34, y + 82, 198, 76, SYSC(SC_WINDOW));
    g_text(x + 40, y + 88, "Window Text", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
    g_button(x + 120, y + 120, 70, 26, 0);
    g_rect(x + 119, y + 119, 72, 28, SYSC(SC_WINDOWFRAME));
    g_textc(x + 120, y + 124, 70, "OK", FNT_SYSTEM, SYSC(SC_BTNTEXT));
    {
        SCROLL s;
        s.min = 0; s.max = 10; s.pos = 3; s.page = 1;
        sb_paint(x + 232, y + 81, 78, 1, &s, 0);
    }
    memcpy(syscol, save, SC_COUNT);
}

static long col_proc(WINDOW *w, int msg, int a, long b)
{
    COLD *cd = (COLD *)w->data;
    int i, x, y;
    char key[8];
    switch (msg) {
    case WM_PAINT:
        preview(cd, 12, 60);
        if (cd->expanded) {
            g_text(300, 60, "&Basic Colors:", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
            for (i = 0; i < 16; i++) {
                x = 300 + (i % 4) * 34; y = 84 + (i / 4) * 30;
                if (i == cd->c[cd->elem]) g_rect(x - 3, y - 3, 30, 26, SYSC(SC_WINDOWTEXT));
                g_rect(x, y, 24, 20, C_BLACK);
                g_fill(x + 1, y + 1, 22, 18, i);
            }
        }
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        if (cd->expanded)
            for (i = 0; i < 16; i++) {
                x = 300 + (i % 4) * 34; y = 84 + (i / 4) * 30;
                if (a >= x && a < x + 24 && b >= y && b < y + 20) {
                    cd->c[cd->elem] = i;
                    wm_invalidate(w);
                    return 1;
                }
            }
        return 1;
    case WM_COMMAND:
        if (a == 10 && b == CN_SELCHANGE) {
            i = ctl_getvalue(w, 10);
            if (i >= 0) { scheme_get(i, cd->c); wm_invalidate(w); }
            return 1;
        }
        if (a == 11 && b == CN_SELCHANGE) { cd->elem = ctl_getvalue(w, 11); if (cd->elem < 0) cd->elem = 0; wm_invalidate(w); return 1; }
        if (a == 20 && b == CN_CLICKED) {
            cd->expanded = 1;
            ctl_show(w, 11, 1);
            ctl_show(w, 12, 1);
            ctl_enable(w, 20, 0);
            wm_sizeclient(w, 460, 280);
            return 1;
        }
        if (a == IDOK && b == CN_CLICKED) {
            i = ctl_getvalue(w, 10);
            if (i >= 0) ini_set(cfg, "Colors", "Scheme", scheme_name(i));
            for (i = 0; i < SC_COUNT; i++) { sprintf(key, "C%d", i); ini_setint(cfg, "Colors", key, cd->c[i]); }
            dlg_end(w, IDOK);
            apply_settings();
            return 1;
        }
        break;
    }
    return dlg_defproc(w, msg, a, b);
}

static void applet_color(void)
{
    COLD cd;
    WINDOW *d;
    int i, cur = 0;
    const char *sn = ini_get(cfg, "Colors", "Scheme", "WRLD");
    memcpy(cd.c, syscol, SC_COUNT);
    cd.elem = 0; cd.expanded = 0;
    d = dlg_create(cpw, "Color", 296, 280, col_proc, &cd);
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 12, 8, 160, 18, "Color &Schemes", 0);
    ctl_add(d, CT_COMBO, 10, 12, 28, 260, 24, "", 0);
    ctl_add(d, CT_BUTTON, IDOK, 12, 242, 70, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 90, 242, 70, 26, "Cancel", 0);
    ctl_add(d, CT_BUTTON, 20, 168, 242, 120, 26, "Color &Palette >>", 0);
    ctl_add(d, CT_LABEL, 12, 300, 8, 150, 18, "Screen &Element:", CF_HIDDEN);
    ctl_add(d, CT_COMBO, 11, 300, 28, 150, 24, "", CF_HIDDEN);
    for (i = 0; i < scheme_count(); i++) {
        list_add(d, 10, scheme_name(i), NULL, i);
        if (!str_icmp(scheme_name(i), sn)) cur = i;
    }
    ctl_setvalue(d, 10, cur);
    for (i = 0; i < SC_COUNT; i++) list_add(d, 11, sc_names[i], NULL, i);
    ctl_setvalue(d, 11, 0);
    dlg_run(d);
}

/* ------------------------------------------------------------ Fonts */
static long fonts_proc(WINDOW *w, int msg, int a, long b)
{
    int f;
    GSTATE gs;
    if (msg == WM_PAINT) {
        f = ctl_getvalue(w, 10);
        if (f < 0) f = 0;
        g_text(12, 160, "Sample", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_rect(12, 178, 336, 64, SYSC(SC_WINDOWFRAME));
        g_save(&gs);
        g_cliprel(13, 179, 334, 62);
        if (f >= FNT_TRIPLEX) g_text(20, 184, "AaBbCcXxYyZz 123", FONT(f, 28, 0), SYSC(SC_WINDOWTEXT));
        else {
            g_text(20, 186, "AaBbCcXxYyZz 0123456789", f, SYSC(SC_WINDOWTEXT));
            g_text(20, 206, "The quick brown fox jumps.", f | FS_BOLD, SYSC(SC_WINDOWTEXT));
        }
        g_restore(&gs);
        return 1;
    }
    if (msg == WM_COMMAND && a == 10) { wm_invalrect(w, 12, 178, 336, 64); return 1; }
    if (msg == WM_COMMAND && (a == 20 || a == 21) && b == CN_CLICKED) {
        msgbox(w, a == 20 ? "To add a font, copy a .WFN or Borland .CHR font file into C:\\WRLD\\FONTS." :
               "The system fonts cannot be removed.", "Fonts", MB_OK | MB_ICONINFO);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void applet_fonts(void)
{
    static const char *kind[FNT_COUNT] = {"(Bitmap, 16 pt)", "(Bitmap, fixed)", "(Bitmap, OEM)", "(Bitmap, 8 pt)", "(Bitmap, 6 pt)",
                                          "(Stroked)", "(Stroked)", "(Stroked)", "(Stroked)"};
    WINDOW *d = dlg_create(cpw, "Fonts", 360, 254, fonts_proc, NULL);
    int i;
    char b[48];
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 12, 8, 160, 18, "Installed &Fonts:", 0);
    ctl_add(d, CT_LIST, 10, 12, 28, 248, 124, "", 0);
    ctl_add(d, CT_BUTTON, IDCANCEL, 272, 28, 76, 26, "Close", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, 20, 272, 62, 76, 26, "&Add...", 0);
    ctl_add(d, CT_BUTTON, 21, 272, 96, 76, 26, "&Remove", 0);
    for (i = 0; i < FNT_COUNT; i++) {
        sprintf(b, "%s %s", font_names[i], kind[i]);
        list_add(d, 10, b, NULL, i);
    }
    ctl_setvalue(d, 10, 0);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
}

/* ------------------------------------------------------------ Mouse */
typedef struct { int inv; } MOUSED;

static long mouse_proc(WINDOW *w, int msg, int a, long b)
{
    MOUSED *m = (MOUSED *)w->data;
    switch (msg) {
    case WM_PAINT:
        g_text(12, 8, "Mouse &Tracking Speed", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_text(12, 50, "Slow", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(178, 50, "Fast", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(12, 76, "&Double Click Speed", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_text(12, 118, "Slow", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(178, 118, "Fast", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_fill(222, 96, 60, 30, m->inv ? SYSC(SC_HIGHLIGHT) : SYSC(SC_WINDOW));
        g_rect(222, 96, 60, 30, SYSC(SC_WINDOWFRAME));
        g_textc(222, 103, 60, "TEST", FNT_SYSTEM, m->inv ? SYSC(SC_HIGHLIGHTTEXT) : SYSC(SC_WINDOWTEXT));
        return 1;
    case WM_LBUTTONDBLCLK:
        if (a >= 222 && a < 282 && b >= 96 && b < 126) { m->inv = !m->inv; wm_invalrect(w, 222, 96, 60, 30); }
        return 1;
    case WM_COMMAND:
        if (a == 11 && b == CN_CHANGE) { in_dblms = 900 - ctl_getvalue(w, 11) * 80; return 1; }
        if (a == 10 && b == CN_CHANGE) { in_setspeed(ctl_getvalue(w, 10)); return 1; }
        if (a == IDOK && b == CN_CLICKED) {
            ini_setint(cfg, "Mouse", "MouseSpeed", ctl_getvalue(w, 10));
            ini_setint(cfg, "Mouse", "DoubleClickSpeed", 900 - ctl_getvalue(w, 11) * 80);
            ini_setint(cfg, "Mouse", "SwapMouseButtons", ctl_getvalue(w, 12));
            dlg_end(w, IDOK);
            apply_settings();
            return 1;
        }
        if (a == IDCANCEL && b == CN_CLICKED) { dlg_end(w, IDCANCEL); apply_settings(); return 1; }
        break;
    case WM_CLOSE:
        dlg_end(w, IDCANCEL); apply_settings();
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void applet_mouse(void)
{
    MOUSED m;
    WINDOW *d;
    CONTROL *c;
    m.inv = 0;
    d = dlg_create(cpw, "Mouse", 386, 172, mouse_proc, &m);
    if (!d) return;
    c = ctl_add(d, CT_HSCROLL, 10, 12, 30, 200, 17, "", 0);
    if (c) { c->sb.min = 1; c->sb.max = 7; c->sb.page = 1; c->sb.pos = ini_getint(cfg, "Mouse", "MouseSpeed", 4); }
    c = ctl_add(d, CT_HSCROLL, 11, 12, 98, 200, 17, "", 0);
    if (c) { c->sb.min = 0; c->sb.max = 10; c->sb.page = 1; c->sb.pos = (900 - ini_getint(cfg, "Mouse", "DoubleClickSpeed", 500)) / 80; }
    ctl_add(d, CT_CHECK, 12, 12, 138, 220, 22, "&Swap Left/Right Buttons", 0);
    ctl_setvalue(d, 12, ini_getint(cfg, "Mouse", "SwapMouseButtons", 0));
    ctl_add(d, CT_BUTTON, IDOK, 298, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 298, 42, 76, 26, "Cancel", 0);
    dlg_run(d);
}

/* ------------------------------------------------------------ Desktop */
static const char *savers[4] = {"(None)", "Blank Screen", "Starfield Simulation", "Mystify"};

static long desk_proc(WINDOW *w, int msg, int a, long b)
{
    int i;
    char buf[40];
    if (msg == WM_PAINT) {
        i = ctl_getvalue(w, 10);
        if (i > 0) {
            g_rect(232, 30, 50, 34, SYSC(SC_WINDOWFRAME));
            g_pattern(233, 31, 48, 32, pattern_bits(i), C_BLACK, SYSC(SC_DESKTOP));
        }
        return 1;
    }
    if (msg == WM_COMMAND) {
        if (a == 10) { wm_invalrect(w, 232, 30, 50, 34); return 1; }
        if (a == 20 && b == CN_CLICKED) {
            int old = cfg_saver;
            cfg_saver = ctl_getvalue(w, 13);
            if (cfg_saver > 0) saver_run();
            cfg_saver = old;
            return 1;
        }
        if (a == IDOK && b == CN_CLICKED) {
            i = ctl_getvalue(w, 10);
            ini_set(cfg, "Desktop", "Pattern", i >= 0 ? pattern_name(i) : "(None)");
            i = ctl_getvalue(w, 11);
            ini_set(cfg, "Desktop", "Wallpaper", i >= 0 ? list_text(w, 11, i) : "(None)");
            ini_setint(cfg, "Desktop", "TileWallpaper", ctl_getvalue(w, 15));
            ini_setint(cfg, "Desktop", "ScreenSaver", ctl_getvalue(w, 13));
            i = atoi(ctl_gettext(w, 14));
            if (i < 1) i = 1;
            if (i > 99) i = 99;
            ini_setint(cfg, "Desktop", "ScreenSaveTimeOut", i);
            i = atoi(ctl_gettext(w, 16));
            if (i < 50 || i > 200) i = 76;
            ini_setint(cfg, "Desktop", "IconSpacing", i);
            ini_setint(cfg, "Desktop", "CursorBlinkRate", 1100 - ctl_getvalue(w, 17) * 100);
            dlg_end(w, IDOK);
            apply_settings();
            desk_load();
            wm_arrange_icons(desk);
            return 1;
        }
    }
    (void)buf;
    return dlg_defproc(w, msg, a, b);
}

static void applet_desktop(void)
{
    WINDOW *d;
    CONTROL *c;
    struct ffblk ff;
    char spec[96], b[16];
    const char *cur;
    int i, n, done;
    d = dlg_create(cpw, "Desktop", 384, 300, desk_proc, NULL);
    if (!d) return;
    ctl_add(d, CT_GROUP, 0, 8, 6, 280, 66, "Pattern", 0);
    ctl_add(d, CT_LABEL, 0, 16, 34, 50, 18, "&Name:", 0);
    ctl_add(d, CT_COMBO, 10, 70, 30, 150, 24, "", 0);
    ctl_add(d, CT_GROUP, 0, 8, 78, 280, 80, "Wallpaper", 0);
    ctl_add(d, CT_LABEL, 0, 16, 104, 50, 18, "&File:", 0);
    ctl_add(d, CT_COMBO, 11, 70, 100, 150, 24, "", 0);
    ctl_add(d, CT_RADIO, 12, 70, 130, 80, 20, "&Center", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 15, 156, 130, 70, 20, "&Tile", 0);
    ctl_add(d, CT_GROUP, 0, 8, 164, 368, 64, "Screen Saver", 0);
    ctl_add(d, CT_COMBO, 13, 16, 188, 170, 24, "", 0);
    ctl_add(d, CT_LABEL, 0, 196, 192, 50, 18, "&Delay:", 0);
    ctl_add(d, CT_EDIT, 14, 246, 188, 36, 24, "", 0);
    ctl_add(d, CT_LABEL, 0, 286, 192, 40, 18, "Min.", 0);
    ctl_add(d, CT_BUTTON, 20, 318, 186, 50, 26, "T&est", 0);
    ctl_add(d, CT_LABEL, 0, 12, 240, 110, 18, "&Icon Spacing:", 0);
    ctl_add(d, CT_EDIT, 16, 122, 236, 44, 24, "", 0);
    ctl_add(d, CT_LABEL, 0, 12, 270, 120, 18, "Cursor &Blink Rate:", 0);
    c = ctl_add(d, CT_HSCROLL, 17, 146, 270, 140, 17, "", 0);
    if (c) { c->sb.min = 0; c->sb.max = 10; c->sb.page = 1; c->sb.pos = (1100 - cfg_blink) / 100; if (c->sb.pos < 0) c->sb.pos = 0; if (c->sb.pos > 10) c->sb.pos = 10; }
    ctl_add(d, CT_BUTTON, IDOK, 300, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 300, 42, 76, 26, "Cancel", 0);
    cur = ini_get(cfg, "Desktop", "Pattern", "(None)");
    n = 0;
    for (i = 0; i < pattern_count(); i++) { list_add(d, 10, pattern_name(i), NULL, i); if (!str_icmp(pattern_name(i), cur)) n = i; }
    ctl_setvalue(d, 10, n);
    cur = ini_get(cfg, "Desktop", "Wallpaper", "WRLDLOGO.BMP");
    list_add(d, 11, "(None)", NULL, 0);
    path_join(spec, g_home, "WALLPAPR\\*.BMP");
    done = findfirst(spec, &ff, 0);
    while (!done) { list_add(d, 11, ff.ff_name, NULL, 0); done = findnext(&ff); }
    n = list_find(d, 11, cur);
    ctl_setvalue(d, 11, n < 0 ? 0 : n);
    ctl_setvalue(d, ini_getint(cfg, "Desktop", "TileWallpaper", 0) ? 15 : 12, 1);
    for (i = 0; i < 4; i++) list_add(d, 13, savers[i], NULL, i);
    ctl_setvalue(d, 13, cfg_saver);
    sprintf(b, "%d", cfg_saver_min);
    ctl_settext(d, 14, b);
    sprintf(b, "%d", cfg_icon_spacing);
    ctl_settext(d, 16, b);
    dlg_run(d);
}

/* ------------------------------------------------------------ Keyboard */
static long kb_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_PAINT) {
        g_text(12, 8, "&Delay Before First Repeat", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_text(12, 50, "Long", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(180, 50, "Short", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(12, 76, "&Repeat Rate", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        g_text(12, 118, "Slow", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(180, 118, "Fast", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(12, 144, "&Test Typematic:", FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        return 1;
    }
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        ini_setint(cfg, "Keyboard", "Delay", 3 - ctl_getvalue(w, 10));
        ini_setint(cfg, "Keyboard", "Speed", 31 - ctl_getvalue(w, 11));
        dlg_end(w, IDOK);
        apply_settings();
        return 1;
    }
    if (msg == WM_COMMAND && (a == 10 || a == 11) && b == CN_CHANGE) {
        union REGS r;
        r.x.ax = 0x0305; r.h.bh = 3 - ctl_getvalue(w, 10); r.h.bl = 31 - ctl_getvalue(w, 11);
        int86(0x16, &r, &r);
        return 1;
    }
    if ((msg == WM_COMMAND && a == IDCANCEL && b == CN_CLICKED) || msg == WM_CLOSE) { dlg_end(w, IDCANCEL); apply_settings(); return 1; }
    return dlg_defproc(w, msg, a, b);
}

static void applet_keyboard(void)
{
    WINDOW *d = dlg_create(cpw, "Keyboard", 386, 180, kb_proc, NULL);
    CONTROL *c;
    if (!d) return;
    c = ctl_add(d, CT_HSCROLL, 10, 12, 30, 200, 17, "", 0);
    if (c) { c->sb.min = 0; c->sb.max = 3; c->sb.page = 1; c->sb.pos = 3 - ini_getint(cfg, "Keyboard", "Delay", 1); }
    c = ctl_add(d, CT_HSCROLL, 11, 12, 98, 200, 17, "", 0);
    if (c) { c->sb.min = 0; c->sb.max = 31; c->sb.page = 4; c->sb.pos = 31 - ini_getint(cfg, "Keyboard", "Speed", 4); }
    ctl_add(d, CT_EDIT, 12, 150, 140, 120, 24, "", 0);
    ctl_add(d, CT_BUTTON, IDOK, 298, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 298, 42, 76, 26, "Cancel", 0);
    dlg_run(d);
}

/* ------------------------------------------------------------ Date/Time */
static long dt_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        struct date d;
        struct time t;
        int mo = atoi(ctl_gettext(w, 10)), dy = atoi(ctl_gettext(w, 11)), yr = atoi(ctl_gettext(w, 12));
        int hh = atoi(ctl_gettext(w, 13)), mi = atoi(ctl_gettext(w, 14)), ss = atoi(ctl_gettext(w, 15));
        if (yr < 100) yr += 1900;
        if (mo < 1 || mo > 12 || dy < 1 || dy > 31 || yr < 1980 || yr > 2099 || hh < 0 || hh > 23 || mi < 0 || mi > 59 || ss < 0 || ss > 59) {
            msgbox(w, "Please enter a valid date and time.", "Date/Time", MB_OK | MB_ICONEXCLAM);
            return 1;
        }
        d.da_year = yr; d.da_mon = mo; d.da_day = dy;
        t.ti_hour = hh; t.ti_min = mi; t.ti_sec = ss; t.ti_hund = 0;
        setdate(&d);
        settime(&t);
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void applet_datetime(void)
{
    WINDOW *d = dlg_create(cpw, "Date & Time", 300, 104, dt_proc, NULL);
    struct date dd;
    struct time tt;
    char b[8];
    if (!d) return;
    getdate(&dd); gettime(&tt);
    ctl_add(d, CT_LABEL, 0, 12, 16, 50, 18, "&Date:", 0);
    sprintf(b, "%d", dd.da_mon); ctl_add(d, CT_EDIT, 10, 64, 12, 32, 24, b, 0);
    sprintf(b, "%d", dd.da_day); ctl_add(d, CT_EDIT, 11, 100, 12, 32, 24, b, 0);
    sprintf(b, "%d", dd.da_year); ctl_add(d, CT_EDIT, 12, 136, 12, 48, 24, b, 0);
    ctl_add(d, CT_LABEL, 0, 12, 52, 50, 18, "&Time:", 0);
    sprintf(b, "%d", tt.ti_hour); ctl_add(d, CT_EDIT, 13, 64, 48, 32, 24, b, 0);
    sprintf(b, "%02d", tt.ti_min); ctl_add(d, CT_EDIT, 14, 100, 48, 32, 24, b, 0);
    sprintf(b, "%02d", tt.ti_sec); ctl_add(d, CT_EDIT, 15, 136, 48, 32, 24, b, 0);
    ctl_add(d, CT_LABEL, 0, 64, 78, 140, 18, "month / day / year", 0);
    ctl_add(d, CT_BUTTON, IDOK, 212, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 212, 42, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
}

/* ------------------------------------------------------------ Sound / Ports */
static long snd_proc(WINDOW *w, int msg, int a, long b)
{
    if (msg == WM_COMMAND && a == 20 && b == CN_CLICKED) {
        int i;
        static int notes[5] = {523, 659, 784, 1046, 784};
        for (i = 0; i < 5; i++) { sound(notes[i]); delay(90); }
        nosound();
        return 1;
    }
    if (msg == WM_COMMAND && a == 21 && b == CN_CLICKED) { startup_sound(); return 1; }
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        ini_setint(cfg, "Sound", "Beep", ctl_getvalue(w, 10));
        ini_setint(cfg, "Sound", "StartupSound", ctl_getvalue(w, 11));
        dlg_end(w, IDOK);
        apply_settings();
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

static void applet_sound(void)
{
    WINDOW *d = dlg_create(cpw, "Sound", 372, 140, snd_proc, NULL);
    CONTROL *c;
    if (!d) return;
    c = ctl_add(d, CT_ICON, 0, 12, 12, 32, 32, "", 0);
    if (c) c->img = icon_get("CPSOUND");
    ctl_add(d, CT_CHECK, 10, 56, 12, 210, 22, "&Enable System Sounds", 0);
    ctl_add(d, CT_CHECK, 11, 56, 38, 210, 22, "Play &startup sound", 0);
    c = ctl_add(d, CT_LABEL, 0, 56, 70, 210, 60, "The startup sound is\nC:\\WRLD\\SOUNDS\\STARTUP.WAV.\nIt plays on a Sound Blaster,\nor on the PC speaker.", 0);
    if (c) c->font = FNT_SANS;
    ctl_setvalue(d, 10, cfg_sound);
    ctl_setvalue(d, 11, ini_getint(cfg, "Sound", "StartupSound", 1));
    ctl_add(d, CT_BUTTON, IDOK, 278, 10, 84, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 278, 42, 84, 26, "Cancel", 0);
    ctl_add(d, CT_BUTTON, 20, 278, 74, 84, 26, "&Test Beep", 0);
    ctl_add(d, CT_BUTTON, 21, 278, 106, 84, 26, "&Play Sound", 0);
    dlg_run(d);
}
static void applet_ports(void)
{
    char m[300], l[50];
    int i;
    unsigned far *bda = (unsigned far *)MK_FP(0x40, 0);
    strcpy(m, "Ports found by the BIOS:\n\n");
    for (i = 0; i < 4; i++) {
        if (bda[i]) sprintf(l, "COM%d:   I/O address %Xh\n", i + 1, bda[i]);
        else sprintf(l, "COM%d:   not installed\n", i + 1);
        strcat(m, l);
    }
    for (i = 0; i < 3; i++) {
        if (bda[4 + i]) sprintf(l, "LPT%d:   I/O address %Xh\n", i + 1, bda[4 + i]);
        else sprintf(l, "LPT%d:   not installed\n", i + 1);
        strcat(m, l);
    }
    msgbox(cpw, m, "Ports", MB_OK | MB_ICONINFO);
}

/* ------------------------------------------------------------ main window */
static void run_applet(int i)
{
    switch (i) {
    case 0: applet_color(); break;
    case 1: applet_fonts(); break;
    case 2: applet_ports(); break;
    case 3: applet_mouse(); break;
    case 4: applet_desktop(); break;
    case 5: applet_keyboard(); break;
    case 6: applet_datetime(); break;
    case 7: applet_sound(); break;
    case 8: app_run("WRLDINFO", NULL); break;
    }
}

static int applet_at(WINDOW *w, int x, int y)
{
    int cols = wm_cw(w) / 80, i, ix, iy;
    if (cols < 1) cols = 1;
    for (i = 0; i < NAPPLET; i++) {
        ix = (i % cols) * 80; iy = (i / cols) * 66;
        if (x >= ix + 4 && x < ix + 76 && y >= iy + 2 && y < iy + 60) return i;
    }
    return -1;
}

static long cp_proc(WINDOW *w, int msg, int a, long b)
{
    CP *cp = (CP *)w->data;
    int i, cols, x, y, tw, ch = wm_ch(w);
    switch (msg) {
    case WM_CREATE:
        w->menu = m_bar;
        w->icon = icon_get("CONTROL");
        return 0;
    case WM_PAINT:
        cols = wm_cw(w) / 80;
        if (cols < 1) cols = 1;
        for (i = 0; i < NAPPLET; i++) {
            x = (i % cols) * 80; y = (i / cols) * 66;
            if (!g_visible(x, y, 80, 66)) continue;
            g_image(icon_get(applets[i].icon), x + 24, y + 6);
            tw = t_width(FNT_SANS, applets[i].name);
            if (i == cp->sel) {
                g_fill(x + 40 - tw / 2 - 2, y + 41, tw + 4, 15, SYSC(SC_HIGHLIGHT));
                g_text(x + 40 - tw / 2, y + 41, applets[i].name, FNT_SANS, SYSC(SC_HIGHLIGHTTEXT));
            } else g_text(x + 40 - tw / 2, y + 41, applets[i].name, FNT_SANS, SYSC(SC_WINDOWTEXT));
        }
        g_hline(0, ch - 20, wm_cw(w), SYSC(SC_WINDOWFRAME));
        g_fill(0, ch - 19, wm_cw(w), 19, SYSC(SC_BTNFACE));
        if (cp->sel >= 0) g_text(6, ch - 17, applets[cp->sel].desc, FNT_SANS, SYSC(SC_BTNTEXT));
        return 1;
    case WM_SIZE:
        wm_invalidate(w);
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        i = applet_at(w, a, (int)b);
        if (i != cp->sel) { cp->sel = i; wm_invalidate(w); }
        if (i >= 0 && msg == WM_LBUTTONDBLCLK) run_applet(i);
        return 1;
    case WM_KEY:
        cols = wm_cw(w) / 80;
        if (cols < 1) cols = 1;
        i = cp->sel < 0 ? 0 : cp->sel;
        if (a == K_LEFT) i--;
        else if (a == K_RIGHT) i++;
        else if (a == K_UP) i -= cols;
        else if (a == K_DOWN) i += cols;
        else if (a == K_ENTER) { if (cp->sel >= 0) run_applet(cp->sel); return 1; }
        else return 0;
        if (i < 0) i = 0;
        if (i >= NAPPLET) i = NAPPLET - 1;
        cp->sel = i;
        wm_invalidate(w);
        return 1;
    case WM_COMMAND:
        if (a >= 100 && a < 100 + NAPPLET) { run_applet(a - 100); return 1; }
        if (a == 199) { wm_send(w, WM_CLOSE, 0, 0); return 1; }
        if (a == 200) { aboutbox(w, "Control Panel", "Customise colors, desktop, mouse, keyboard, sound and the system date and time.", w->icon); return 1; }
        return 0;
    case WM_DESTROY:
        free(cp);
        w->data = NULL;
        cpw = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *control_main(const char *args)
{
    CP *cp;
    WINDOW *w;
    (void)args;
    if (cpw) { wm_activate(cpw); return cpw; }
    cp = (CP *)calloc(1, sizeof(CP));
    if (!cp) return NULL;
    cp->sel = 0;
    w = wm_create("Control Panel", 110, 90, 420, 230, WS_OVERLAPPED, cp_proc, cp, NULL);
    if (!w) { free(cp); return NULL; }
    cpw = w;
    if (args && *args) {
        int i;
        for (i = 0; i < NAPPLET; i++) if (!str_icmp(args, applets[i].name)) run_applet(i);
    }
    return w;
}

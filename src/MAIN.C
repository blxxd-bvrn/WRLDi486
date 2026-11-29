/*
 * MAIN.C - WRLDi486 shell: boot, settings, desktop, application registry,
 * DOS program launching (with session save/restore), Task List,
 * screen savers.
 */
#include "wrld.h"
#include <dir.h>
#include <process.h>
#include <ctype.h>
#include <bios.h>

unsigned _stklen = 16384U;

BYTE syscol[SC_COUNT];
int shell_restarting;
static int exit_code;

/* ------------------------------------------------------------ colour schemes */
typedef struct { const char *name; BYTE c[SC_COUNT]; } SCHEME;
static SCHEME schemes[] = {
    {"WRLD",                 {0, 15, 15, 0, 15, 0, 1, 15, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 1, 15, 15}},
    {"Windows Default",      {7, 15, 15, 0, 15, 0, 1, 15, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 1, 15, 15}},
    {"Arizona",              {3, 15, 15, 0, 15, 0, 4, 7, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 4, 15, 15}},
    {"Black Leather Jacket", {0, 8, 15, 0, 7, 0, 0, 8, 15, 7, 8, 8, 0, 7, 7, 8, 0, 8, 0, 15, 15}},
    {"Bordeaux",             {5, 15, 15, 0, 15, 0, 4, 15, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 5, 15, 15}},
    {"Emerald City",         {2, 7, 15, 0, 15, 0, 2, 7, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 2, 15, 15}},
    {"Fluorescent",          {0, 15, 15, 0, 15, 0, 13, 11, 0, 0, 10, 14, 0, 7, 7, 8, 0, 8, 13, 15, 15}},
    {"Hotdog Stand",         {14, 14, 14, 0, 12, 15, 12, 15, 15, 0, 12, 12, 0, 14, 7, 8, 0, 8, 0, 15, 15}},
    {"Ocean",                {3, 15, 15, 0, 15, 0, 3, 15, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 3, 15, 15}},
    {"Plasma Power Saver",   {1, 0, 15, 0, 15, 0, 12, 15, 14, 0, 9, 7, 0, 7, 7, 8, 0, 8, 12, 15, 15}},
    {"The Blues",            {1, 15, 15, 0, 15, 0, 9, 7, 15, 0, 1, 7, 0, 7, 7, 8, 0, 8, 9, 15, 15}},
    {"Valentine",            {13, 15, 15, 0, 15, 0, 5, 13, 15, 0, 13, 7, 0, 7, 7, 8, 0, 8, 5, 15, 15}},
    {"Wingtips",             {6, 15, 15, 0, 15, 0, 6, 7, 15, 0, 7, 7, 0, 7, 7, 8, 0, 8, 6, 15, 15}},
    {NULL, {0}}
};
const char *sc_names[SC_COUNT] = {
    "Desktop", "Application Workspace", "Window Background", "Window Text", "Menu Bar",
    "Menu Text", "Active Title Bar", "Inactive Title Bar", "Active Title Bar Text",
    "Inactive Title Bar Text", "Active Border", "Inactive Border", "Window Frame",
    "Scroll Bars", "Button Face", "Button Shadow", "Button Text", "Disabled Text",
    "Highlight", "Highlighted Text", "Button Highlight"
};
int scheme_count(void) { int n = 0; while (schemes[n].name) n++; return n; }
const char *scheme_name(int i) { return schemes[i].name; }
void scheme_get(int i, BYTE *c) { memcpy(c, schemes[i].c, SC_COUNT); }

/* ------------------------------------------------------------ desktop patterns */
typedef struct { const char *name; BYTE p[8]; } PATTERN;
static PATTERN patterns[] = {
    {"(None)", {0, 0, 0, 0, 0, 0, 0, 0}},
    {"50% Gray", {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}},
    {"Boxes", {0x7F, 0x41, 0x41, 0x41, 0x41, 0x41, 0x7F, 0x00}},
    {"Bricks", {0xFF, 0x80, 0x80, 0x80, 0xFF, 0x08, 0x08, 0x08}},
    {"Diamonds", {0x20, 0x50, 0x88, 0x50, 0x20, 0x00, 0x00, 0x00}},
    {"Globes", {0x3C, 0x5A, 0xFF, 0x5A, 0x3C, 0x00, 0x00, 0x00}},
    {"Hatch", {0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11}},
    {"Quilt", {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81}},
    {"Scales", {0x40, 0xA0, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0xA0}},
    {"Stars", {0x10, 0x10, 0x7C, 0x38, 0x6C, 0x00, 0x00, 0x00}},
    {"Thatches", {0xF8, 0x74, 0x22, 0x47, 0x8F, 0x17, 0x22, 0x71}},
    {"Waffle", {0xFF, 0x88, 0x88, 0x88, 0xFF, 0x88, 0x88, 0x88}},
    {"Weave", {0x88, 0x54, 0x22, 0x45, 0x88, 0x15, 0x22, 0x51}},
    {NULL, {0}}
};
int pattern_count(void) { int n = 0; while (patterns[n].name) n++; return n; }
const char *pattern_name(int i) { return patterns[i].name; }
const BYTE *pattern_bits(int i) { return patterns[i].p; }

static IMAGE *wallpaper;
static int wp_tile, pat_idx;

void desk_load(void)
{
    const char *wp, *pn;
    char path[96];
    int i;
    if (wallpaper) { img_free(wallpaper); wallpaper = NULL; }
    pn = ini_get(cfg, "Desktop", "Pattern", "(None)");
    pat_idx = 0;
    for (i = 0; patterns[i].name; i++) if (!str_icmp(patterns[i].name, pn)) pat_idx = i;
    wp = ini_get(cfg, "Desktop", "Wallpaper", "WRLDLOGO.BMP");
    wp_tile = ini_getint(cfg, "Desktop", "TileWallpaper", 0);
    if (wp && *wp && str_icmp(wp, "(None)")) {
        if (strchr(wp, '\\')) str_ncpy(path, wp, 96);
        else { path_join(path, g_home, "WALLPAPR"); path_join(path, path, wp); }
        img_alloc_ems = 2;
        wallpaper = img_load(path);
        img_alloc_ems = 0;
    }
    wm_repaint_all();
}

void desk_paint(RECT *b)
{
    int dc = SYSC(SC_DESKTOP), x, y, x0, y0;
    if (pat_idx > 0) g_pattern(b->l, b->t, b->r - b->l, b->b - b->t, patterns[pat_idx].p, C_BLACK, dc);
    else g_fill(b->l, b->t, b->r - b->l, b->b - b->t, dc);
    if (!wallpaper) return;
    if (wp_tile) {
        x0 = (b->l / wallpaper->w) * wallpaper->w;
        y0 = (b->t / wallpaper->h) * wallpaper->h;
        for (y = y0; y < b->b; y += wallpaper->h)
            for (x = x0; x < b->r; x += wallpaper->w) g_image(wallpaper, x, y);
    } else g_image(wallpaper, (SCR_W - wallpaper->w) / 2, (SCR_H - wallpaper->h) / 2);
}

void apply_settings(void)
{
    char key[40];
    int i, si;
    const char *sn = ini_get(cfg, "Colors", "Scheme", "WRLD");
    si = 0;
    for (i = 0; schemes[i].name; i++) if (!str_icmp(schemes[i].name, sn)) si = i;
    memcpy(syscol, schemes[si].c, SC_COUNT);
    for (i = 0; i < SC_COUNT; i++) {
        sprintf(key, "C%d", i);
        syscol[i] = ini_getint(cfg, "Colors", key, syscol[i]) & 15;
    }
    cfg_blink = ini_getint(cfg, "Desktop", "CursorBlinkRate", 530);
    cfg_icon_spacing = ini_getint(cfg, "Desktop", "IconSpacing", 76);
    if (cfg_icon_spacing < 50) cfg_icon_spacing = 50;
    cfg_saver = ini_getint(cfg, "Desktop", "ScreenSaver", 0);
    cfg_saver_min = ini_getint(cfg, "Desktop", "ScreenSaveTimeOut", 5);
    if (cfg_saver_min < 1) cfg_saver_min = 1;
    cfg_sound = ini_getint(cfg, "Sound", "Beep", 1);
    in_dblms = ini_getint(cfg, "Mouse", "DoubleClickSpeed", 500);
    in_swap = ini_getint(cfg, "Mouse", "SwapMouseButtons", 0);
    in_setspeed(ini_getint(cfg, "Mouse", "MouseSpeed", 4));
    {
        union REGS r;
        r.x.ax = 0x0305;
        r.h.bh = ini_getint(cfg, "Keyboard", "Delay", 1) & 3;
        r.h.bl = ini_getint(cfg, "Keyboard", "Speed", 4) & 31;
        int86(0x16, &r, &r);
    }
    if (desk) {
        WINDOW *list[64];
        int n, k;
        wm_toplevel_list(list, &n, 64);
        for (k = 0; k < n; k++) wm_send(list[k], WM_SETTINGS, 0, 0);
        wm_repaint_all();
    }
}

/* ------------------------------------------------------------ CPU detection (machine code, no assembler needed) */
static BYTE cpucode[] = {
    0x9C, 0x59, 0x89, 0xCA, 0x81, 0xE2, 0xFF, 0x0F, 0x52, 0x9D, 0x9C, 0x5A, 0x81, 0xE2, 0x00, 0xF0,
    0x81, 0xFA, 0x00, 0xF0, 0x75, 0x05, 0x51, 0x9D, 0x31, 0xC0, 0xCB,
    0x89, 0xCA, 0x81, 0xCA, 0x00, 0xF0, 0x52, 0x9D, 0x9C, 0x5A, 0x51, 0x9D, 0x81, 0xE2, 0x00, 0xF0,
    0x75, 0x04, 0xB8, 0x02, 0x00, 0xCB,
    0x66, 0x9C, 0x66, 0x58, 0x66, 0x89, 0xC1, 0x66, 0x35, 0x00, 0x00, 0x04, 0x00, 0x66, 0x50, 0x66, 0x9D,
    0x66, 0x9C, 0x66, 0x58, 0x66, 0x31, 0xC8, 0x66, 0xA9, 0x00, 0x00, 0x04, 0x00, 0x75, 0x08,
    0x66, 0x51, 0x66, 0x9D, 0xB8, 0x03, 0x00, 0xCB,
    0x66, 0x89, 0xC8, 0x66, 0x35, 0x00, 0x00, 0x20, 0x00, 0x66, 0x50, 0x66, 0x9D, 0x66, 0x9C, 0x66, 0x58,
    0x66, 0x51, 0x66, 0x9D, 0x66, 0x31, 0xC8, 0x66, 0xA9, 0x00, 0x00, 0x20, 0x00, 0xB8, 0x04, 0x00,
    0x74, 0x0F,
    0x66, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0xA2, 0x66, 0xC1, 0xE8, 0x08, 0x25, 0x0F, 0x00,
    0xCB
};

int cpu_type(void)
{
    static int cached = -1;
    int (far *fn)(void);
    if (cached >= 0) return cached;
    fn = (int (far *)(void))(void far *)cpucode;
    cached = fn();
    return cached;
}

/* ------------------------------------------------------------ applications */
static WINDOW *taskman_main(const char *a) { (void)a; taskman(); return NULL; }

APPDEF apps[] = {
    {"PROGMAN",  "App Manager",     "PROGMAN",  progman_main,  1},
    {"WINFILE",  "File Manager",    "WINFILE",  winfile_main,  1},
    {"CONTROL",  "Control Panel",   "CONTROL",  control_main,  1},
    {"NOTEPAD",  "Notepad",         "NOTEPAD",  notepad_main,  0},
    {"PBRUSH",   "Paint",           "PAINT",    paint_main,    0},
    {"PAINT",    "Paint",           "PAINT",    paint_main,    0},
    {"CHARMAP",  "Character Map",   "CHARMAP",  charmap_main,  1},
    {"CLOCK",    "Clock",           "CLOCK",    clock_main,    0},
    {"CALENDAR", "Calendar",        "CALENDAR", calendar_main, 1},
    {"SOL",      "Solitaire",       "SOL",      sol_main,      1},
    {"WINMINE",  "Minesweeper",     "WINMINE",  mine_main,     1},
    {"REVERSI",  "Reversi",         "REVERSI",  reversi_main,  1},
    {"HANGMAN",  "Hangman",         "HANGMAN",  hangman_main,  1},
    {"WRLDINFO", "System Info",     "SYSINFO",  sysinfo_main,  1},
    {"MUSIC",    "Classic WRLD Music Maker", "MUSIC", music_main, 1},
    {"SOUNDREC", "Sound Recorder",  "SOUNDREC", sndrec_main,   0},
    {"MPLAYER",  "Media Player",    "MPLAYER",  mplayer_main,  1},
    {"TASKMAN",  "Task List",       "TASKMAN",  taskman_main,  1},
    {NULL, NULL, NULL, NULL, 0}
};

APPDEF *app_find(const char *exe)
{
    char n[16], *d;
    int i;
    str_ncpy(n, path_file(exe), 16);
    d = strchr(n, '.');
    if (d) {
        if (str_icmp(d, ".EXE") && str_icmp(d, ".WAP")) return NULL;
        *d = 0;
    }
    str_upper(n);
    for (i = 0; apps[i].exe; i++) if (!strcmp(apps[i].exe, n)) return &apps[i];
    return NULL;
}

int file_isapp(const char *path, char *appname)
{
    FILE *f = fopen(path, "rb");
    char buf[32];
    int n, i;
    if (!f) return 0;
    fseek(f, -24L, SEEK_END);
    n = fread(buf, 1, 24, f);
    fclose(f);
    for (i = 0; i + 8 < n; i++)
        if (!memcmp(buf + i, "WRLDAPP:", 8)) {
            str_ncpy(appname, buf + i + 8, 9);
            {
                int k;
                for (k = 0; appname[k]; k++) if (appname[k] == ' ' || appname[k] == '\r' || appname[k] == '\n') appname[k] = 0;
            }
            return 1;
        }
    return 0;
}

int open_document(const char *path)
{
    char ext[8], cmd[100];
    path_ext(ext, path);
    if (!strcmp(ext, "TXT") || !strcmp(ext, "INI") || !strcmp(ext, "LOG") || !strcmp(ext, "BAT") ||
        !strcmp(ext, "C") || !strcmp(ext, "H") || !strcmp(ext, "DOC") || !strcmp(ext, "ME") ||
        !strcmp(ext, "CFG") || !strcmp(ext, "SYS") || !strcmp(ext, "SCR") || !strcmp(ext, "MAP") ||
        !strcmp(ext, "ASM") || !strcmp(ext, "PAS") || !strcmp(ext, "MAK"))
        sprintf(cmd, "NOTEPAD %s", path);
    else if (!strcmp(ext, "BMP")) sprintf(cmd, "PBRUSH %s", path);
    else if (!strcmp(ext, "CAL")) sprintf(cmd, "CALENDAR %s", path);
    else if (!strcmp(ext, "WMM")) sprintf(cmd, "MUSIC %s", path);
    else if (!strcmp(ext, "WAV")) sprintf(cmd, "SOUNDREC %s", path);
    else if (!strcmp(ext, "MID") || !strcmp(ext, "RMI")) sprintf(cmd, "MPLAYER %s", path);
    else {
        msgbox(active, "No application is associated with this file.\n\nChoose Associate from File Manager's File menu to create an association.",
               "Error", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    return app_run(cmd, NULL) != NULL;
}

WINDOW *app_run(const char *cmd, const char *dir)
{
    char exe[96], args[100], ext[8], an[12];
    const char *p = cmd;
    APPDEF *a;
    WINDOW *w;
    int i = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && i < 95) exe[i++] = *p++;
    exe[i] = 0;
    while (*p == ' ') p++;
    str_ncpy(args, p, sizeof(args));
    if (!exe[0]) return NULL;
    a = app_find(exe);
    if (!a && file_isapp(exe, an)) a = app_find(an);
    if (a) {
        if (a->single) {
            w = wm_find_app(a->exe);
            if (!w && !strcmp(a->exe, "PBRUSH")) w = wm_find_app("PAINT");
            if (w) {
                if (w->state == WST_MIN) wm_restore(w);
                wm_activate(w);
                if (args[0] && !strcmp(a->exe, "MPLAYER")) a->run(args);
                return w;
            }
        }
        wm_busy(1);
        w = a->run(args);
        wm_busy(0);
        if (w && !w->dead) {
            strcpy(w->app, a->exe);
            if (!w->icon || w->icon == icon_get("APP")) w->icon = icon_get(a->icon);
        }
        return w;
    }
    path_ext(ext, exe);
    if (!strcmp(ext, "EXE") || !strcmp(ext, "COM") || !strcmp(ext, "BAT") || !ext[0]) {
        run_dos(cmd, dir);
        return NULL;
    }
    open_document(exe);
    return NULL;
}

/* ------------------------------------------------------------ session save / DOS programs */
static void session_save(void)
{
    char path[96], buf[130];
    WINDOW *w;
    FILE *f;
    path_join(path, g_home, "SESSION.DAT");
    f = fopen(path, "w");
    if (!f) return;
    for (w = desk->first; w; w = w->next) {
        RECT r;
        if (w->dead || !w->app[0] || w->modal || w->owner) continue;
        r = (w->state == WST_NORMAL) ? w->r : w->rnorm;
        buf[0] = 0;
        wm_send(w, WM_SAVESTATE, 0, (long)(void far *)buf);
        fprintf(f, "%s|%d|%d|%d|%d|%d|%d|%d|%s\n", w->app, r.l, r.t, r.r - r.l, r.b - r.t, w->state,
                w->iconx, w->icony, buf);
    }
    fclose(f);
}

static void session_restore(void)
{
    char path[96], line[200], *f[9], cmd[140];
    FILE *fp;
    WINDOW *w;
    int n, i;
    path_join(path, g_home, "SESSION.DAT");
    fp = fopen(path, "r");
    if (!fp) { app_run("PROGMAN", NULL); return; }
    while (fgets(line, sizeof(line), fp)) {
        n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        f[0] = line; n = 1;
        for (i = 0; line[i] && n < 9; i++) if (line[i] == '|') { line[i] = 0; f[n++] = line + i + 1; }
        if (n < 9) continue;
        sprintf(cmd, "%s %s", f[0], f[8]);
        w = app_run(cmd, NULL);
        if (!w || w->dead) continue;
        if (w->style & WS_THICK) wm_setrect(w, atoi(f[1]), atoi(f[2]), atoi(f[3]), atoi(f[4]));
        else wm_setrect(w, atoi(f[1]), atoi(f[2]), w->r.r - w->r.l, w->r.b - w->r.t);
        w->iconx = atoi(f[6]); w->icony = atoi(f[7]); w->iconset = 1;
        if (atoi(f[5]) == WST_MIN) wm_minimize(w);
        else if (atoi(f[5]) == WST_MAX) wm_maximize(w);
    }
    fclose(fp);
    unlink(path);
    if (!wm_find_app("PROGMAN")) app_run("PROGMAN", NULL);
}

static int query_all(void)
{
    WINDOW *list[64];
    int n, i;
    wm_toplevel_list(list, &n, 64);
    for (i = n - 1; i >= 0; i--)
        if (wm_isvalid(list[i]) && !wm_send(list[i], WM_QUERYEND, 0, 0)) return 0;
    return 1;
}

int run_dos(const char *cmd, const char *dir)
{
    char path[96], exe[96], d[80];
    const char *p;
    FILE *f;
    int i = 0;
    struct ffblk ff;
    p = cmd;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && i < 95) exe[i++] = *p++;
    exe[i] = 0;
    if (dir && *dir) str_ncpy(d, dir, 80);
    else if (strchr(exe, '\\')) { str_ncpy(d, exe, 80); *(char *)path_file(d) = 0; i = strlen(d); if (i > 3 && d[i - 1] == '\\') d[i - 1] = 0; }
    else d[0] = 0;
    if (strchr(exe, '\\') && findfirst(exe, &ff, 0)) {
        char m[140];
        sprintf(m, "Cannot find file '%s' (or one of its components).\nCheck to ensure the path and filename are correct.", exe);
        msgbox(active, m, "Error", MB_OK | MB_ICONEXCLAM);
        return 0;
    }
    if (!getenv("WRLDBAT")) {
        char m[200];
        sprintf(m, "WRLDi486 was not started with WRLD.BAT, so %s will run in the remaining conventional memory.\n\nContinue?", path_file(exe));
        if (msgbox(active, m, "MS-DOS Application", MB_OKCANCEL | MB_ICONINFO) != IDOK) return 0;
        snd_shutdown();
        wav_stop();
        in_done();
        g_done();
        if (d[0]) { setdisk(toupper(d[0]) - 'A'); chdir(d); }
        system(cmd);
        printf("\nPress any key to return to WRLDi486...");
        bioskey(0);
        setdisk(toupper(g_home[0]) - 'A');
        chdir(g_home);
        g_init();
        g_setpal16(winpal);
        ems_init();
        in_init();
        apply_settings();
        wm_repaint_all();
        return 1;
    }
    if (!query_all()) return 0;
    path_join(path, g_home, "RUNAPP.BAT");
    f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "@echo off\n");
    if (d[0]) {
        fprintf(f, "%c:\n", toupper(d[0]));
        if (d[2]) fprintf(f, "cd %s\n", d + 2);
        else fprintf(f, "cd \\\n");
    }
    if (!str_icmp(path_file(exe), "COMMAND.COM") || !str_icmp(exe, "COMMAND")) {
        fprintf(f, "echo.\necho  Type EXIT and press ENTER to return to WRLDi486.\necho.\n");
        fprintf(f, "%s\n", cmd);
    } else fprintf(f, "%s\n", cmd);
    fclose(f);
    session_save();
    wav_stop();
    snd_shutdown();
    ems_done();
    exit_code = 2;
    wm_quit = 3;
    return 1;
}

/* ------------------------------------------------------------ exit / task list */
void shell_exit(int ask)
{
    if (ask && msgbox(active, "This will end your WRLDi486 session.", "Exit WRLDi486", MB_OKCANCEL | MB_ICONINFO) != IDOK) return;
    if (!query_all()) return;
    exit_code = 0;
    wm_quit = 1;
}

static long tm_proc(WINDOW *w, int msg, int a, long b)
{
    WINDOW *t;
    CONTROL *c;
    if (msg == WM_COMMAND && b == CN_CLICKED || (msg == WM_COMMAND && a == 10 && b == CN_DBLCLK)) {
        c = ctl_find(w, 10);
        t = (c && c->value >= 0) ? (WINDOW *)(void far *)c->items[c->value].data : NULL;
        switch (a) {
        case 10: case 11:
            dlg_end(w, IDOK);
            if (t && wm_isvalid(t)) { if (t->state == WST_MIN) wm_restore(t); wm_activate(t); }
            return 1;
        case 12:
            dlg_end(w, IDOK);
            if (t && wm_isvalid(t)) {
                if (t->disabled) msgbox(NULL, "This application cannot be closed while a dialog box is open.", "Task List", MB_OK | MB_ICONEXCLAM);
                else wm_send(t, WM_CLOSE, 0, 0);
            }
            return 1;
        case 13: dlg_end(w, IDOK); wm_cascade(desk); return 1;
        case 14: dlg_end(w, IDOK); wm_tile(desk, 1); return 1;
        case 15: dlg_end(w, IDOK); wm_arrange_icons(desk); return 1;
        }
    }
    return dlg_defproc(w, msg, a, b);
}

void taskman(void)
{
    static int open;
    WINDOW *d, *list[64];
    int n, i;
    if (open) return;
    wm_toplevel_list(list, &n, 64);
    d = dlg_create(NULL, "Task List", 316, 196, tm_proc, NULL);
    if (!d) return;
    open = 1;
    ctl_add(d, CT_LIST, 10, 10, 10, 296, 110, "", 0);
    ctl_add(d, CT_BUTTON, 11, 10, 128, 92, 26, "&Switch To", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, 12, 112, 128, 92, 26, "&End Task", 0);
    ctl_add(d, CT_BUTTON, IDCANCEL, 214, 128, 92, 26, "Cancel", 0);
    ctl_add(d, CT_BUTTON, 13, 10, 160, 92, 26, "&Cascade", 0);
    ctl_add(d, CT_BUTTON, 14, 112, 160, 92, 26, "&Tile", 0);
    ctl_add(d, CT_BUTTON, 15, 214, 160, 92, 26, "&Arrange Icons", 0);
    for (i = 0; i < n; i++) if (list[i] != d) list_add(d, 10, list[i]->title, NULL, (long)(void far *)list[i]);
    ctl_setvalue(d, 10, 0);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
    open = 0;
}

/* ------------------------------------------------------------ screen savers (draw straight to VGA) */
static void vpix(int x, int y, int c)
{
    volatile BYTE far *p;
    BYTE dummy;
    if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H) return;
    p = (volatile BYTE far *)MK_FP(0xA000, (unsigned)y * 80u + (x >> 3));
    outportb(0x3CE, 8); outportb(0x3CF, 0x80 >> (x & 7));
    dummy = *p;
    *p = (BYTE)c;
    (void)dummy;
}

static int vl_c;
static void vl_plot(int x, int y) { vpix(x, y, vl_c); }

void saver_run(void)
{
    int kind = cfg_saver, i, mx = ms_x, my = ms_y, done = 0;
    long sx[90], sy[90], sz[90], t;
    int px[90], py[90];
    int qx[2][4], qy[2][4], dx[4], dy[4], hist[12][4][2], hp = 0, col = 9;
    EVENT e;
    wm_hide_cursor(1);
    g_vga_clear(0);
    outportb(0x3C4, 2); outportb(0x3C5, 0x0F);
    outportb(0x3CE, 5); outportb(0x3CF, 2);
    for (i = 0; i < 90; i++) { sx[i] = (rand() % 2000) - 1000; sy[i] = (rand() % 1500) - 750; sz[i] = rand() % 1000 + 1; px[i] = py[i] = -1; }
    for (i = 0; i < 4; i++) { qx[0][i] = rand() % 600 + 20; qy[0][i] = rand() % 440 + 20; dx[i] = (rand() % 7) + 2; dy[i] = (rand() % 7) + 2; }
    memset(hist, 0xFF, sizeof(hist));
    while (!done) {
        t = tick_ms();
        if (kind == 2) {
            for (i = 0; i < 90; i++) {
                int x, y;
                sz[i] -= 18;
                if (sz[i] <= 1) { sx[i] = (rand() % 2000) - 1000; sy[i] = (rand() % 1500) - 750; sz[i] = 1000; }
                x = 320 + (int)(sx[i] * 256 / sz[i]);
                y = 240 + (int)(sy[i] * 256 / sz[i]);
                if (px[i] >= 0) { vpix(px[i], py[i], 0); vpix(px[i] + 1, py[i], 0); }
                if (x >= 0 && x < 639 && y >= 0 && y < 480) {
                    int c = sz[i] < 300 ? 15 : sz[i] < 650 ? 7 : 8;
                    vpix(x, y, c);
                    if (sz[i] < 250) vpix(x + 1, y, c);
                    px[i] = x; py[i] = y;
                } else px[i] = -1;
            }
        } else if (kind == 3) {
            if (hist[hp][0][0] != -1) {
                vl_c = 0;
                for (i = 0; i < 4; i++) shape_line(hist[hp][i][0], hist[hp][i][1], hist[hp][(i + 1) % 4][0], hist[hp][(i + 1) % 4][1], vl_plot);
            }
            for (i = 0; i < 4; i++) {
                qx[0][i] += dx[i]; qy[0][i] += dy[i];
                if (qx[0][i] < 0 || qx[0][i] > 639) { dx[i] = -dx[i]; qx[0][i] += dx[i]; }
                if (qy[0][i] < 0 || qy[0][i] > 479) { dy[i] = -dy[i]; qy[0][i] += dy[i]; }
                hist[hp][i][0] = qx[0][i]; hist[hp][i][1] = qy[0][i];
            }
            vl_c = col;
            for (i = 0; i < 4; i++) shape_line(qx[0][i], qy[0][i], qx[0][(i + 1) % 4], qy[0][(i + 1) % 4], vl_plot);
            hp = (hp + 1) % 12;
            if (rand() % 200 == 0) col = 9 + rand() % 7;
        }
        while (tick_ms() - t < 30 && !done) {
            if (in_poll(&e)) {
                if (e.type == EV_KEY || e.type == EV_LDOWN || e.type == EV_RDOWN || e.type == EV_LDBL) done = 1;
                if (e.type == EV_MOVE && (abs(e.x - mx) > 6 || abs(e.y - my) > 6)) done = 1;
            }
        }
        if (in_scripting) done = 1;
    }
    outportb(0x3CE, 5); outportb(0x3CF, 0);
    outportb(0x3CE, 8); outportb(0x3CF, 0xFF);
    wm_hide_cursor(0);
    wm_repaint_all();
}

/* ------------------------------------------------------------ boot */
void startup_sound(void)
{
    char path[96];
    path_join(path, g_home, "SOUNDS\\STARTUP.WAV");
    wav_play(path);
}

static void boot_screen(void)
{
    BMPREAD b;
    BYTE *row;
    BYTE pal[16][3], black[16][3];
    char path[96];
    int y, x, i, n;
    memset(black, 0, sizeof(black));
    g_setpal16(black);
    g_vga_clear(0);
    path_join(path, g_home, "BOOT.BMP");
    if (bmp_open(&b, path) && b.bpp == 4 && b.w == 640) {
        row = (BYTE *)malloc(648);
        if (row) {
            for (i = 0; i < 16; i++) { pal[i][0] = b.pal[i][0]; pal[i][1] = b.pal[i][1]; pal[i][2] = b.pal[i][2]; }
            n = b.h > SCR_H ? SCR_H : b.h;
            for (y = 0; y < n; y++) { bmp_row(&b, y, row); g_vga_row(y, row, 0, 640); }
            free(row);
            bmp_close(&b);
            if (ini_getint(cfg, "Sound", "StartupSound", 1)) startup_sound();
            g_fadepal(black, pal, 24, 500);
            return;
        }
        bmp_close(&b);
    }
    path_join(path, g_home, "WRLD.BMP");
    if (bmp_open(&b, path) && b.bpp == 24 && b.w == 640) {
        BYTE *rgb = (BYTE *)malloc(640 * 3 + 8);
        row = (BYTE *)malloc(648);
        if (rgb && row) {
            for (y = 0; y < b.h && y < SCR_H; y++) {
                bmp_row(&b, y, rgb);
                for (x = 0; x < 640; x++) row[x] = pal_nearest(rgb[x * 3], rgb[x * 3 + 1], rgb[x * 3 + 2]);
                g_vga_row(y, row, 0, 640);
            }
        }
        if (rgb) free(rgb);
        if (row) free(row);
        bmp_close(&b);
        if (ini_getint(cfg, "Sound", "StartupSound", 1)) startup_sound();
        g_fadepal(black, winpal, 24, 500);
        return;
    }
    g_setpal16(winpal);
}

static int crit_handler(int errval, int ax, int bp, int si)
{
    (void)errval; (void)ax; (void)bp; (void)si;
    hardretn(-1);
    return 2;
}

static int cbrk_handler(void) { return 1; }

int main(int argc, char **argv)
{
    char path[96];
    const char *script = NULL;
    int resume = 0, noboot = 0, i;
    long t0;
    BYTE black[16][3];
    for (i = 1; i < argc; i++) {
        if (!strnicmp(argv[i], "/SCRIPT=", 8)) script = argv[i] + 8;
        else if (!stricmp(argv[i], "/RESUME")) resume = 1;
        else if (!stricmp(argv[i], "/NOBOOT")) noboot = 1;
    }
    if (argv[0] && strchr(argv[0], '\\')) {
        str_ncpy(g_home, argv[0], sizeof(g_home));
        *(char *)path_file(g_home) = 0;
        i = strlen(g_home);
        if (i > 3 && g_home[i - 1] == '\\') g_home[i - 1] = 0;
    }
    path_join(path, g_home, "WRLD.LOG");
    unlink(path);
    ctrlbrk(cbrk_handler);
    setcbrk(0);
    harderr(crit_handler);
    path_join(path, g_home, "WRLD.INI");
    cfg = ini_open(path);
    if (!g_init()) { printf("WRLDi486: not enough memory for the display.\n"); return 1; }
    t0 = tick_ms();
    if (!resume && !noboot) boot_screen();
    else g_setpal16(winpal);
    ems_init();
    if (!font_init()) { g_done(); printf("WRLDi486: cannot read the VGA fonts.\n"); return 1; }
    in_init();
    apply_settings();
    if (!wm_init()) { g_done(); printf("WRLDi486: out of memory.\n"); return 1; }
    desk_load();
    icon_get("APP");
    if (!resume && !noboot) {
        BYTE cur[16][3];
        for (i = 0; i < 16; i++) {
            outportb(0x3C7, i);
            cur[i][0] = inportb(0x3C9) * 255 / 63;
            cur[i][1] = inportb(0x3C9) * 255 / 63;
            cur[i][2] = inportb(0x3C9) * 255 / 63;
        }
        while (tick_ms() - t0 < 2600 && !script) ;
        memset(black, 0, sizeof(black));
        g_fadepal(cur, black, 16, 300);
        g_vga_clear(0);
    }
    wm_repaint_all();
    wm_pump();
    if (!resume && !noboot) { memset(black, 0, sizeof(black)); g_fadepal(black, winpal, 12, 200); }
    else g_setpal16(winpal);
    if (resume) session_restore();
    else app_run("PROGMAN", NULL);
    if (script) script_load(script);
    while (!wm_quit) { wm_pump(); wav_poll(); }
    if (wm_quit != 3) {
        WINDOW *list[64];
        int n;
        wm_toplevel_list(list, &n, 64);
        for (i = 0; i < n; i++) if (wm_isvalid(list[i])) wm_destroy(list[i]);
    } else {
        WINDOW *list[64];
        int n;
        wm_toplevel_list(list, &n, 64);
        for (i = 0; i < n; i++) if (wm_isvalid(list[i])) wm_destroy(list[i]);
    }
    wav_stop();
    snd_shutdown();
    ems_done();
    ini_close(cfg);
    {
        BYTE cur[16][3];
        memset(black, 0, sizeof(black));
        for (i = 0; i < 16; i++) { cur[i][0] = winpal[i][0]; cur[i][1] = winpal[i][1]; cur[i][2] = winpal[i][2]; }
        if (wm_quit != 2) g_fadepal(cur, black, 10, 160);
    }
    in_done();
    g_done();
    if (exit_code == 0) printf("Thank you for using WRLDi486.\n");
    return exit_code;
}

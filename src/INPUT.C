/*
 * INPUT.C - mouse (INT 33h) and keyboard (INT 16h) input, double-click
 * detection, Alt-key tracking, and a small automation script engine
 * (WRLD.EXE /SCRIPT=file) used for unattended testing and screenshots.
 */
#include "wrld.h"

int ms_x = 320, ms_y = 240, ms_b, kb_shift;
int in_swap, in_dblms = 500, in_scripting;
static int mouse_ok;
static long last_click;
static int last_cx, last_cy;
static int alt_down, alt_only;

#define QN 64
static EVENT q[QN];
static int qh, qt;

static void push(int type, int x, int y, int key, int shift)
{
    int n = (qt + 1) % QN;
    if (n == qh) return;
    q[qt].type = type; q[qt].x = x; q[qt].y = y; q[qt].key = key; q[qt].shift = shift;
    qt = n;
}

int in_init(void)
{
    union REGS r;
    r.x.ax = 0;
    int86(0x33, &r, &r);
    mouse_ok = (r.x.ax == 0xFFFF);
    if (mouse_ok) {
        r.x.ax = 7; r.x.cx = 0; r.x.dx = SCR_W - 1; int86(0x33, &r, &r);
        r.x.ax = 8; r.x.cx = 0; r.x.dx = SCR_H - 1; int86(0x33, &r, &r);
        r.x.ax = 4; r.x.cx = ms_x; r.x.dx = ms_y; int86(0x33, &r, &r);
    }
    return mouse_ok;
}

void in_done(void)
{
    union REGS r;
    if (mouse_ok) { r.x.ax = 0; int86(0x33, &r, &r); }
}

void in_warp(int x, int y)
{
    union REGS r;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= SCR_W) x = SCR_W - 1;
    if (y >= SCR_H) y = SCR_H - 1;
    ms_x = x; ms_y = y;
    if (mouse_ok && !in_scripting) { r.x.ax = 4; r.x.cx = x; r.x.dx = y; int86(0x33, &r, &r); }
}

void in_setspeed(int s)
{
    union REGS r;
    int m;
    if (!mouse_ok) return;
    if (s < 1) s = 1;
    if (s > 7) s = 7;
    m = 24 - s * 3;
    r.x.ax = 0x0F; r.x.cx = m / 2; r.x.dx = m;
    int86(0x33, &r, &r);
}

static void button_event(int down, int right, int x, int y)
{
    long now = tick_ms();
    if (right) { push(down ? EV_RDOWN : EV_RUP, x, y, 0, kb_shift); return; }
    if (!down) { push(EV_LUP, x, y, 0, kb_shift); return; }
    alt_only = 0;
    if (now - last_click <= in_dblms && abs(x - last_cx) <= 4 && abs(y - last_cy) <= 4) {
        push(EV_LDBL, x, y, 0, kb_shift);
        last_click = -10000L;
    } else {
        push(EV_LDOWN, x, y, 0, kb_shift);
        last_click = now;
        last_cx = x; last_cy = y;
    }
}

static int read_shift(void)
{
    union REGS r;
    r.h.ah = 0x02;
    int86(0x16, &r, &r);
    return r.h.al;
}

static int translate(int ascii, int scan, int shift)
{
    if (ascii == 0xE0 && scan) ascii = 0;
    if (scan == 0xA5 || (scan == 0x0F && (shift & KS_ALT))) return K_ALTTAB;
    if (ascii == ' ' && (shift & KS_ALT)) return K_ALTSPC;
    if (ascii == 27 && (shift & KS_CTRL)) return K_CTRLESC;
    if (scan == 0x01 && (shift & KS_ALT)) return K_ALTESC;
    if (ascii) return ascii;
    return K_EXT + scan;
}

static void poll_hw(void)
{
    union REGS r;
    int b, x, y, key, sh;
    if (mouse_ok) {
        r.x.ax = 3;
        int86(0x33, &r, &r);
        b = r.x.bx & 3;
        if (in_swap) b = ((b & 1) << 1) | ((b & 2) >> 1);
        x = r.x.cx; y = r.x.dx;
        if (x != ms_x || y != ms_y) { ms_x = x; ms_y = y; push(EV_MOVE, x, y, 0, kb_shift); }
        if ((b & 1) != (ms_b & 1)) button_event(b & 1, 0, x, y);
        if ((b & 2) != (ms_b & 2)) button_event((b & 2) != 0, 1, x, y);
        ms_b = b;
    }
    sh = read_shift();
    kb_shift = sh & 0x0F;
    if (sh & KS_ALT) {
        if (!alt_down) { alt_down = 1; alt_only = 1; }
    } else if (alt_down) {
        alt_down = 0;
        if (alt_only) push(EV_ALTUP, ms_x, ms_y, 0, 0);
        alt_only = 0;
    }
    r.h.ah = 0x11;
    int86(0x16, &r, &r);
    if (!(r.x.flags & 0x40)) {
        r.h.ah = 0x10;
        int86(0x16, &r, &r);
        key = translate(r.h.al, r.h.ah, kb_shift);
        alt_only = 0;
        push(EV_KEY, ms_x, ms_y, key, kb_shift);
    }
}

/* ------------------------------------------------------------ automation scripts */
typedef struct { int op, a, b, c, d; char s[40]; } SOP;
enum { O_MOVE = 1, O_DOWN, O_UP, O_RDOWN, O_RUP, O_KEY, O_WAIT, O_SHOT, O_QUIT, O_RUN, O_LOG };

static FILE *sf;
static SOP sq[64];
static int sqh, sqt;
static long swait;

static void sq_push(int op, int a, int b, int c, const char *s)
{
    int n = (sqt + 1) % 64;
    if (n == sqh) return;
    sq[sqt].op = op; sq[sqt].a = a; sq[sqt].b = b; sq[sqt].c = c;
    str_ncpy(sq[sqt].s, s ? s : "", 40);
    sqt = n;
}

static const struct { const char *name; int key; } knames[] = {
    {"enter", K_ENTER}, {"esc", K_ESC}, {"tab", K_TAB}, {"bs", K_BS}, {"space", ' '},
    {"up", K_UP}, {"down", K_DOWN}, {"left", K_LEFT}, {"right", K_RIGHT},
    {"home", K_HOME}, {"end", K_END}, {"pgup", K_PGUP}, {"pgdn", K_PGDN},
    {"del", K_DEL}, {"ins", K_INS}, {"f1", K_F1}, {"f2", K_F2}, {"f3", K_F3},
    {"f4", K_F4}, {"f5", K_F5}, {"f6", K_F6}, {"f7", K_F7}, {"f8", K_F8},
    {"f9", K_F9}, {"f10", K_F10}, {"f12", K_F12}, {"stab", K_STAB},
    {"altf4", K_ALTF4}, {"altspace", K_ALTSPC}, {"alttab", K_ALTTAB},
    {"ctrlesc", K_CTRLESC}, {"ctrlend", K_CEND}, {"ctrlhome", K_CHOME}, {"ctrlleft", K_CLEFT}, {"ctrlright", K_CRIGHT}, {"ctrlf4", K_CF4}, {"ctrlf6", K_CF6}, {NULL, 0}
};

static int alt_code(int ch)
{
    static const char *rows[3] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    static int base[3] = {0x10, 0x1E, 0x2C};
    int r;
    const char *p;
    ch &= 0xDF;
    for (r = 0; r < 3; r++) {
        p = strchr(rows[r], ch);
        if (p) return K_EXT + base[r] + (int)(p - rows[r]);
    }
    return 0;
}

static int parse_key(const char *s, int *shift)
{
    int i;
    *shift = 0;
    if (!strncmp(s, "alt+", 4) && s[4]) { *shift = KS_ALT; return alt_code(s[4]); }
    if (!strncmp(s, "ctrl+", 5) && s[5]) { *shift = KS_CTRL; return (s[5] & 0x1F); }
    if (!strncmp(s, "shift+", 6)) {
        *shift = KS_SHIFT | 0;
        s += 6;
        for (i = 0; knames[i].name; i++) if (!strcmp(s, knames[i].name)) return knames[i].key;
        return (unsigned char)s[0];
    }
    for (i = 0; knames[i].name; i++) if (!strcmp(s, knames[i].name)) return knames[i].key;
    return (unsigned char)s[0];
}

static int script_line(void)
{
    char line[160], cmd[16], arg[140];
    int a = 0, b = 0, c = 0, d = 0, n, i, k, sh;
    for (;;) {
        if (!sf || !fgets(line, sizeof(line), sf)) return 0;
        n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n || line[0] == '#') continue;
        break;
    }
    cmd[0] = arg[0] = 0;
    sscanf(line, "%15s", cmd);
    {
        char *p = line + strlen(cmd);
        while (*p == ' ') p++;
        str_ncpy(arg, p, sizeof(arg));
    }
    sscanf(arg, "%d %d %d %d", &a, &b, &c, &d);
    if (!strcmp(cmd, "move")) sq_push(O_MOVE, a, b, 0, NULL);
    else if (!strcmp(cmd, "down")) sq_push(O_DOWN, 0, 0, 0, NULL);
    else if (!strcmp(cmd, "up")) sq_push(O_UP, 0, 0, 0, NULL);
    else if (!strcmp(cmd, "click")) {
        sq_push(O_MOVE, a, b, 0, NULL); sq_push(O_DOWN, 0, 0, 0, NULL); sq_push(O_UP, 0, 0, 0, NULL);
        sq_push(O_WAIT, 600, 0, 0, NULL);
    } else if (!strcmp(cmd, "rclick")) {
        sq_push(O_MOVE, a, b, 0, NULL); sq_push(O_RDOWN, 0, 0, 0, NULL); sq_push(O_RUP, 0, 0, 0, NULL);
    } else if (!strcmp(cmd, "dclick")) {
        sq_push(O_MOVE, a, b, 0, NULL); sq_push(O_DOWN, 0, 0, 0, NULL); sq_push(O_UP, 0, 0, 0, NULL);
        sq_push(O_DOWN, 0, 0, 0, NULL); sq_push(O_UP, 0, 0, 0, NULL);
        sq_push(O_WAIT, 600, 0, 0, NULL);
    } else if (!strcmp(cmd, "drag")) {
        sq_push(O_MOVE, a, b, 0, NULL); sq_push(O_DOWN, 0, 0, 0, NULL);
        for (k = 1; k <= 8; k++) sq_push(O_MOVE, a + (c - a) * k / 8, b + (d - b) * k / 8, 0, NULL);
        sq_push(O_UP, 0, 0, 0, NULL);
    } else if (!strcmp(cmd, "key")) {
        k = parse_key(arg, &sh);
        sq_push(O_KEY, k, sh, 0, NULL);
    } else if (!strcmp(cmd, "type")) {
        for (i = 0; arg[i]; i++) sq_push(O_KEY, (unsigned char)arg[i], 0, 0, NULL);
    } else if (!strcmp(cmd, "wait")) sq_push(O_WAIT, a, 0, 0, NULL);
    else if (!strcmp(cmd, "shot")) sq_push(O_SHOT, 0, 0, 0, arg);
    else if (!strcmp(cmd, "quit")) sq_push(O_QUIT, 0, 0, 0, NULL);
    else if (!strcmp(cmd, "run")) sq_push(O_RUN, 0, 0, 0, arg);
    else if (!strcmp(cmd, "log")) sq_push(O_LOG, 0, 0, 0, arg);
    return 1;
}

int script_load(const char *path)
{
    sf = fopen(path, "r");
    if (!sf) return 0;
    in_scripting = 1;
    swait = tick_ms() + 300;
    return 1;
}

static void script_step(void)
{
    SOP *o;
    char path[64];
    long now = tick_ms();
    if (now < swait) return;
    if (sqh == sqt && !script_line()) {
        fclose(sf); sf = NULL;
        in_scripting = 0;
        return;
    }
    if (sqh == sqt) return;
    o = &sq[sqh];
    sqh = (sqh + 1) % 64;
    swait = now + 40;
    switch (o->op) {
    case O_MOVE:
        ms_x = o->a; ms_y = o->b;
        push(EV_MOVE, ms_x, ms_y, 0, 0);
        break;
    case O_DOWN: ms_b |= 1; button_event(1, 0, ms_x, ms_y); break;
    case O_UP: ms_b &= ~1; button_event(0, 0, ms_x, ms_y); break;
    case O_RDOWN: ms_b |= 2; button_event(1, 1, ms_x, ms_y); break;
    case O_RUP: ms_b &= ~2; button_event(0, 1, ms_x, ms_y); break;
    case O_KEY:
        kb_shift = o->b;
        push(EV_KEY, ms_x, ms_y, o->a, o->b);
        kb_shift = 0;
        swait = now + 60;
        break;
    case O_WAIT: swait = now + o->a; break;
    case O_SHOT:
        sprintf(path, "C:\\SHOTS\\%s.BMP", o->s);
        g_screenshot(path);
        break;
    case O_QUIT: wm_quit = 2; break;
    case O_RUN: app_run(o->s, NULL); break;
    case O_LOG: wlog("script: %s (coreleft %ld)", o->s, farcoreleft()); break;
    }
}

int in_poll(EVENT *e)
{
    if (qh == qt) {
        if (in_scripting) {
            union REGS r;
            script_step();
            r.h.ah = 0x11;
            int86(0x16, &r, &r);
            if (!(r.x.flags & 0x40)) { r.h.ah = 0x10; int86(0x16, &r, &r); }
        } else poll_hw();
    }
    if (qh == qt) return 0;
    *e = q[qh];
    qh = (qh + 1) % QN;
    return 1;
}

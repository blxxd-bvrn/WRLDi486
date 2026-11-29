/* SYSINFO.C - System Info: processor, memory, DOS, display, drives */
#include "wrld.h"

extern int cpu_type(void);

typedef struct { char lbl[16][24]; char val[16][48]; int n; } SI;

static void add(SI *s, const char *l, const char *v)
{
    if (s->n >= 16) return;
    str_ncpy(s->lbl[s->n], l, 24);
    str_ncpy(s->val[s->n], v, 48);
    s->n++;
}

static void gather(SI *s)
{
    union REGS r;
    struct SREGS sr;
    char b[64];
    int t, i, n;
    unsigned eq;
    s->n = 0;
    t = cpu_type();
    add(s, "Processor:", t >= 5 ? "Pentium class (586)" : t == 4 ? "Intel 80486 compatible" : t == 3 ? "Intel 80386" : t == 2 ? "Intel 80286" : "Intel 8086/8088");
    int86(0x11, &r, &r);
    eq = r.x.ax;
    add(s, "Math coprocessor:", (eq & 2) ? "Present (487 / built-in FPU)" : "Not present (emulated)");
    int86(0x12, &r, &r);
    sprintf(b, "%u KB total, %ld KB free", r.x.ax, farcoreleft() / 1024L);
    add(s, "Conventional memory:", b);
    r.h.ah = 0x88;
    int86(0x15, &r, &r);
    if (!r.x.cflag) { sprintf(b, "%u KB", r.x.ax); add(s, "Extended memory:", b); }
    r.x.ax = 0x4300;
    int86(0x2F, &r, &r);
    add(s, "XMS driver:", r.h.al == 0x80 ? "Installed (HIMEM)" : "Not installed");
    r.x.ax = 0x3567;
    intdosx(&r, &r, &sr);
    {
        char far *dev = (char far *)MK_FP(sr.es, 10);
        static char emm[] = "EMMXXXX0";
        int k, ok = 1;
        for (k = 0; k < 8; k++) if (dev[k] != emm[k]) ok = 0;
        add(s, "Expanded memory:", ok ? "EMS driver installed" : "Not installed");
    }
    r.h.ah = 0x30;
    intdos(&r, &r);
    sprintf(b, "%d.%02d", r.h.al, r.h.ah);
    add(s, "DOS version:", b);
    add(s, "Display:", "VGA 640 x 480, 16 colors");
    {
        void interrupt (*mv)(void) = getvect(0x33);
        add(s, "Mouse:", mv ? "Microsoft compatible mouse driver" : "Not found");
    }
    n = ((eq >> 6) & 3) + ((eq & 1) ? 1 : 0);
    b[0] = 0;
    for (i = 2; i < 26; i++) {
        r.h.ah = 0x36; r.h.dl = i + 1;
        int86(0x21, &r, &r);
        if (r.x.ax != 0xFFFF) { char d[4]; sprintf(d, "%c: ", 'A' + i); strcat(b, d); }
    }
    add(s, "Disk drives:", b);
    sprintf(b, "%d", (eq & 1) ? ((eq >> 6) & 3) + 1 : 0);
    add(s, "Floppy drives:", b);
    {
        char far *bd = (char far *)MK_FP(0xF000, 0xFFF5);
        for (i = 0; i < 8; i++) b[i] = (bd[i] >= 32 && bd[i] < 127) ? bd[i] : ' ';
        b[8] = 0;
        add(s, "BIOS date:", b);
    }
    add(s, "Environment:", "WRLDi486 " WRLD_VERSION " (Real mode)");
    (void)n;
}

static long proc(WINDOW *w, int msg, int a, long b)
{
    SI *s = (SI *)w->data;
    int i, y;
    switch (msg) {
    case WM_PAINT:
        g_image(icon_get("SYSINFO"), 14, 12);
        g_text(60, 12, "WRLDi486 System Information", FNT_SYSTEM | FS_BOLD, SYSC(SC_WINDOWTEXT));
        g_hline(60, 32, wm_cw(w) - 74, SYSC(SC_WINDOWTEXT));
        for (i = 0, y = 42; i < s->n; i++, y += 18) {
            g_text(14, y, s->lbl[i], FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
            g_text(178, y, s->val[i], FNT_SYSTEM, SYSC(SC_WINDOWTEXT));
        }
        return 1;
    case WM_COMMAND:
        if (a == 10) { wm_busy(1); gather(s); wm_busy(0); wm_invalidate(w); return 1; }
        if (a == IDOK) { wm_send(w, WM_CLOSE, 0, 0); return 1; }
        return 0;
    case WM_DESTROY:
        free(s);
        w->data = NULL;
        return 0;
    }
    return wm_defproc(w, msg, a, b);
}

WINDOW *sysinfo_main(const char *args)
{
    SI *s = (SI *)calloc(1, sizeof(SI));
    WINDOW *w;
    (void)args;
    if (!s) return NULL;
    gather(s);
    w = wm_create("System Info", 120, 60, 10, 10, WS_FIXEDWIN, proc, s, NULL);
    if (!w) { free(s); return NULL; }
    wm_sizeclient(w, 470, 42 + s->n * 18 + 46);
    ctl_add(w, CT_BUTTON, IDOK, 470 - 90, 42 + s->n * 18 + 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(w, CT_BUTTON, 10, 470 - 176, 42 + s->n * 18 + 10, 76, 26, "&Refresh", 0);
    w->icon = icon_get("SYSINFO");
    return w;
}

/* SYS.C - hardware layer: keyboard, timer, PC speaker, VGA, palette,
   screenshots and the /AUTO script player */
#include "WOLF.H"

#define TIMERDIV    8523u          /* 1193182 / 140 Hz */

byte far *screen;
volatile byte keydown[128];
volatile word ticks;
int sound_on = 1;
int auto_mode;
int auto_level;
int always_run;
byte basepal[768];
byte curpal[768];
byte shade[256];

static volatile byte kbq[32];
static volatile int kbhead, kbtail;
static volatile byte kbext, kbskip;
static volatile byte subtick;
static volatile word biosacc;
static void interrupt (*oldkb)(void);
static void interrupt (*oldtimer)(void);
static int installed, inmode13;
static word lasttick;

static word far *snddata[NUMSOUNDS];
static byte sndprio[NUMSOUNDS];
static word far *sndptr;
static volatile int sndcur;

static int shotnum;
static word rndseed = 0x1234;

/* ------------------------------------------------------------------ */
static void interrupt kbisr(void)
{
    byte sc, t;
    sc = inportb(0x60);
    t = inportb(0x61);
    outportb(0x61, t | 0x80);
    outportb(0x61, t);
    if (kbskip) kbskip--;
    else if (sc == 0xE1) kbskip = 5;
    else if (sc == 0xE0) kbext = 1;
    else {
        if (!(kbext && ((sc & 0x7F) == 0x2A || (sc & 0x7F) == 0x36))) {
            if (sc & 0x80) keydown[sc & 0x7F] = 0;
            else {
                keydown[sc] = 1;
                if (((kbhead + 1) & 31) != kbtail) {
                    kbq[kbhead] = sc;
                    kbhead = (kbhead + 1) & 31;
                }
            }
        }
        kbext = 0;
    }
    outportb(0x20, 0x20);
}

static void interrupt timerisr(void)
{
    word o, w;
    subtick ^= 1;
    if (!subtick) ticks++;
    if (sndptr) {
        w = *sndptr;
        if (w == 0xFFFF) {
            sndptr = 0;
            sndcur = -1;
            outportb(0x61, inportb(0x61) & 0xFC);
        } else {
            sndptr++;
            if (w) {
                outportb(0x42, w & 0xFF);
                outportb(0x42, w >> 8);
                outportb(0x61, inportb(0x61) | 3);
            } else outportb(0x61, inportb(0x61) & 0xFC);
        }
    }
    o = biosacc;
    biosacc += TIMERDIV;
    if (biosacc < o) (*oldtimer)();
    else outportb(0x20, 0x20);
}

static int cbrk(void) { return 1; }

void SysInit(void)
{
    ctrlbrk(cbrk);
    setcbrk(0);
    sndcur = -1;
    oldkb = getvect(9);
    oldtimer = getvect(8);
    disable();
    setvect(9, kbisr);
    setvect(8, timerisr);
    outportb(0x43, 0x36);
    outportb(0x40, TIMERDIV & 0xFF);
    outportb(0x40, TIMERDIV >> 8);
    outportb(0x43, 0xB6);
    outportb(0x42, 0x00);
    outportb(0x42, 0x10);
    enable();
    installed = 1;
    lasttick = ticks;
}

void SysShutdown(void)
{
    union REGS r;
    if (installed) {
        disable();
        sndptr = 0;
        outportb(0x43, 0x36);
        outportb(0x40, 0);
        outportb(0x40, 0);
        setvect(8, oldtimer);
        setvect(9, oldkb);
        outportb(0x61, inportb(0x61) & 0xFC);
        /* flush BIOS keyboard buffer and clear stuck shift flags */
        *(word far *)MK_FP(0x40, 0x1A) = *(word far *)MK_FP(0x40, 0x1C);
        *(byte far *)MK_FP(0x40, 0x17) &= 0xF0;
        enable();
        installed = 0;
    }
    nosound();
    if (inmode13) {
        r.x.ax = 3;
        int86(0x10, &r, &r);
        inmode13 = 0;
    }
}

void Fatal(char *msg)
{
    SysShutdown();
    printf("WRLDenstein 3D error: %s\n", msg);
    exit(1);
}

void far *FarAlloc(unsigned long n)
{
    void far *p;
    p = farmalloc(n);
    if (!p) {
        char buf[80];
        sprintf(buf, "out of memory (wanted %lu bytes, %lu free)", n, farcoreleft());
        Fatal(buf);
    }
    return p;
}

/* ------------------------------------------------------------------ */
void SetMode13(void)
{
    union REGS r;
    r.x.ax = 0x13;
    int86(0x10, &r, &r);
    inmode13 = 1;
}

void WaitVBL(void)
{
    while (inportb(0x3DA) & 8) ;
    while (!(inportb(0x3DA) & 8)) ;
}

void Present(void)
{
    WaitVBL();
    memcpy(MK_FP(0xA000, 0), screen, 64000u);
}

void PresentRows(int y0, int y1)
{
    WaitVBL();
    memcpy((byte far *)MK_FP(0xA000, 0) + (word)y0 * 320u, screen + (word)y0 * 320u,
           (word)(y1 - y0) * 320u);
}

void SetPal(byte *p)
{
    int i;
    if (p != curpal) memcpy(curpal, p, 768);
    outportb(0x3C8, 0);
    for (i = 0; i < 768; i++) outportb(0x3C9, curpal[i]);
}

void SetPalScaled(int num, int den)
{
    int i;
    for (i = 0; i < 768; i++) curpal[i] = (byte)((basepal[i] * num) / den);
    WaitVBL();
    SetPal(curpal);
}

void FadeOut(int steps)
{
    int i;
    for (i = steps - 1; i >= 0; i--) {
        SetPalScaled(i, steps);
        WaitTics(1);
    }
}

void FadeIn(int steps)
{
    int i;
    for (i = 1; i <= steps; i++) {
        SetPalScaled(i, steps);
        WaitTics(1);
    }
}

/* red: 0..8 (damage), gold: 0..4 (pickup) */
void SetTintPal(int red, int gold)
{
    int i, a;
    byte *p;
    p = basepal;
    for (i = 0; i < 256; i++, p += 3) {
        if (red) {
            a = red * 6;
            curpal[i * 3]     = (byte)(p[0] + ((63 - p[0]) * a) / 64);
            curpal[i * 3 + 1] = (byte)(p[1] - (p[1] * a) / 64);
            curpal[i * 3 + 2] = (byte)(p[2] - (p[2] * a) / 64);
        } else if (gold) {
            a = gold * 6;
            curpal[i * 3]     = (byte)(p[0] + ((63 - p[0]) * a) / 64);
            curpal[i * 3 + 1] = (byte)(p[1] + ((56 - (int)p[1]) * a) / 64);
            curpal[i * 3 + 2] = (byte)(p[2] - (p[2] * a) / 64);
        } else {
            curpal[i * 3] = p[0];
            curpal[i * 3 + 1] = p[1];
            curpal[i * 3 + 2] = p[2];
        }
    }
    SetPal(curpal);
}

/* ------------------------------------------------------------------ */
int Rnd(void)
{
    rndseed = rndseed * 25173u + 13849u;
    return (rndseed >> 7) & 255;
}

void SeedRnd(word s) { rndseed = s; }

/* ------------------------------------------------------------------ */
static void AutoRun(int tics);

int GetTics(void)
{
    word now, t;
    if (auto_mode) {
        AutoRun(2);
        return 2;
    }
    do {
        now = ticks;
        t = now - lasttick;
    } while (t == 0);
    lasttick = now;
    if (t > 8) t = 8;
    return (int)t;
}

void WaitTics(int n)
{
    word start;
    if (auto_mode) {
        WaitVBL();
        AutoRun(n);
        return;
    }
    start = ticks;
    while ((word)(ticks - start) < (word)n) ;
    lasttick = ticks;
}

static void PushKey(int sc)
{
    disable();
    keydown[sc] = 1;
    if (((kbhead + 1) & 31) != kbtail) {
        kbq[kbhead] = (byte)sc;
        kbhead = (kbhead + 1) & 31;
    }
    enable();
}

int GetKey(void)
{
    int k = 0;
    disable();
    if (kbhead != kbtail) {
        k = kbq[kbtail];
        kbtail = (kbtail + 1) & 31;
    }
    enable();
    if (k == SC_F12) {
        SaveShot();
        k = 0;
    }
    return k;
}

void ClearKeys(void)
{
    disable();
    kbhead = kbtail = 0;
    enable();
}

int AnyKeyDown(void)
{
    int i;
    for (i = 1; i < 128; i++) if (keydown[i]) return 1;
    return 0;
}

/* waits up to tics (or forever if tics<0) for a key press; returns scancode or 0 */
int WaitKeyTimeout(int tics)
{
    int k, t = 0;
    ClearKeys();
    for (;;) {
        k = GetKey();
        if (k) return k;
        if (tics >= 0 && t >= tics) return 0;
        WaitTics(1);
        t++;
    }
}

static char asciitab[] =
    "\0\0" "1234567890-=" "\0\0" "QWERTYUIOP[]" "\0\0" "ASDFGHJKL;'`" "\0\\" "ZXCVBNM,./";

int KeyAscii(int sc)
{
    if (sc == SC_SPACE) return ' ';
    if (sc > 0 && sc < (int)sizeof(asciitab)) return asciitab[sc];
    return 0;
}

/* ------------------------------------------------------------------ */
/* PC speaker sound effects, sampled at 140 Hz as PIT divisors */
static word far *sndbuf;
static unsigned sndfill;

static void SndBegin(int n, int prio)
{
    snddata[n] = sndbuf + sndfill;
    sndprio[n] = (byte)prio;
}
static void SndPut(word f)
{
    if (sndfill < 3990) sndbuf[sndfill++] = f ? (word)(1193180L / f) : 0;
}
static void SndEnd(void) { sndbuf[sndfill++] = 0xFFFF; }

static void SndSweep(int f0, int f1, int n)
{
    int i;
    for (i = 0; i < n; i++) SndPut((word)(f0 + (long)(f1 - f0) * i / n));
}
static void SndNoise(int lo, int hi, int n)
{
    int i;
    for (i = 0; i < n; i++) SndPut((word)(lo + ((long)Rnd() * (hi - lo)) / 256));
}

void InitSounds(void)
{
    sndbuf = (word far *)FarAlloc(8000L);
    sndfill = 0;
    SeedRnd(777);
    SndBegin(SND_PISTOL, 40);   SndNoise(300, 1400, 3); SndSweep(600, 120, 6); SndEnd();
    SndBegin(SND_MGUN, 40);     SndNoise(400, 1600, 2); SndSweep(500, 150, 3); SndEnd();
    SndBegin(SND_CHAIN, 40);    SndNoise(500, 1800, 2); SndSweep(400, 200, 2); SndEnd();
    SndBegin(SND_KNIFE, 30);    SndSweep(2000, 900, 4); SndEnd();
    SndBegin(SND_DOOROPEN, 20); SndSweep(90, 160, 6); SndNoise(80, 200, 8); SndSweep(160, 100, 6); SndEnd();
    SndBegin(SND_DOORCLOSE, 20);SndSweep(160, 90, 8); SndNoise(60, 120, 6); SndPut(0); SndPut(70); SndPut(60); SndEnd();
    SndBegin(SND_PICKUP, 25);   SndSweep(700, 1400, 5); SndEnd();
    SndBegin(SND_TREASURE, 30); SndSweep(900, 1500, 4); SndPut(0); SndSweep(1200, 2000, 5); SndEnd();
    SndBegin(SND_HEALTH, 30);   SndSweep(400, 800, 5); SndSweep(600, 1100, 5); SndEnd();
    SndBegin(SND_AMMO, 25);     SndPut(500); SndPut(500); SndPut(0); SndPut(900); SndPut(900); SndEnd();
    SndBegin(SND_KEY, 30);      SndSweep(1000, 1600, 4); SndPut(0); SndSweep(1000, 1600, 4); SndEnd();
    SndBegin(SND_LIFE, 60);     SndSweep(500, 1000, 6); SndSweep(700, 1400, 6); SndSweep(900, 1800, 8); SndEnd();
    SndBegin(SND_GUARDSHOT, 35);SndNoise(200, 1000, 3); SndSweep(450, 100, 6); SndEnd();
    SndBegin(SND_ALERT, 30);    SndPut(700); SndPut(700); SndPut(700); SndPut(0); SndPut(520); SndPut(520); SndPut(520); SndPut(520); SndEnd();
    SndBegin(SND_PAIN, 35);     SndSweep(500, 250, 5); SndEnd();
    SndBegin(SND_DEATH, 38);    SndSweep(600, 400, 4); SndSweep(450, 90, 16); SndEnd();
    SndBegin(SND_PLAYERPAIN, 45); SndSweep(300, 150, 6); SndEnd();
    SndBegin(SND_PLAYERDEATH, 90); SndSweep(400, 300, 10); SndSweep(300, 60, 40); SndEnd();
    SndBegin(SND_PUSHWALL, 25); SndNoise(50, 110, 40); SndEnd();
    SndBegin(SND_NOWAY, 15);    SndPut(130); SndPut(110); SndPut(100); SndEnd();
    SndBegin(SND_MENUMOVE, 10); SndPut(900); SndPut(0); SndEnd();
    SndBegin(SND_MENUSEL, 10);  SndPut(600); SndPut(900); SndPut(1200); SndEnd();
    SndBegin(SND_SWITCH, 50);   SndPut(300); SndPut(0); SndPut(200); SndPut(200); SndPut(0); SndSweep(600, 1200, 10); SndEnd();
    SndBegin(SND_TALLY, 10);    SndPut(1300); SndEnd();
    SndBegin(SND_BONUS, 40);    SndSweep(800, 1600, 8); SndPut(0); SndSweep(1000, 2000, 8); SndEnd();
    SndBegin(SND_WEAPON, 40);   SndSweep(300, 900, 5); SndPut(0); SndSweep(500, 1300, 6); SndEnd();
}

void PlaySound(int n)
{
    if (!sound_on || n < 0 || n >= NUMSOUNDS) return;
    disable();
    if (sndcur < 0 || !sndptr || sndprio[n] >= sndprio[sndcur]) {
        sndptr = snddata[n];
        sndcur = n;
    }
    enable();
}

void StopSound(void)
{
    disable();
    sndptr = 0;
    sndcur = -1;
    outportb(0x61, inportb(0x61) & 0xFC);
    enable();
}

/* ------------------------------------------------------------------ */
static void put16(FILE *f, word v) { fputc(v & 255, f); fputc(v >> 8, f); }
static void put32(FILE *f, long v) { put16(f, (word)v); put16(f, (word)(v >> 16)); }

void SaveShot(void)
{
    char name[40];
    FILE *f;
    int y, i;
    byte far *v;
    shotnum++;
    sprintf(name, "C:\\SHOTS\\W%02d.BMP", shotnum);
    f = fopen(name, "wb");
    if (!f) {
        sprintf(name, "WSHOT%02d.BMP", shotnum);
        f = fopen(name, "wb");
        if (!f) return;
    }
    fputc('B', f); fputc('M', f);
    put32(f, 54L + 1024L + 64000L);
    put32(f, 0L);
    put32(f, 1078L);
    put32(f, 40L);
    put32(f, 320L);
    put32(f, 200L);
    put16(f, 1);
    put16(f, 8);
    put32(f, 0L);
    put32(f, 64000L);
    put32(f, 2835L);
    put32(f, 2835L);
    put32(f, 256L);
    put32(f, 0L);
    for (i = 0; i < 256; i++) {
        fputc((curpal[i * 3 + 2] << 2) | (curpal[i * 3 + 2] >> 4), f);
        fputc((curpal[i * 3 + 1] << 2) | (curpal[i * 3 + 1] >> 4), f);
        fputc((curpal[i * 3] << 2) | (curpal[i * 3] >> 4), f);
        fputc(0, f);
    }
    for (y = 199; y >= 0; y--) {
        v = (byte far *)MK_FP(0xA000, (word)y * 320u);
        fwrite(v, 1, 320, f);
    }
    fclose(f);
}

/* ------------------------------------------------------------------ */
/* automation script:  WAIT n | TAP key | HOLD key n | PRESS key |
   RELEASE key | SHOT | WARP x y deg | GIVE what n | LEVEL n | QUIT     */
static char far *ascr;
static unsigned apos, alen;
static int await_t;
static int aend;
static byte holdsc[8];
static int holdleft[8];
static long vtime;

static struct { char *name; byte sc; } keynames[] = {
    {"ESC", 1}, {"ENTER", 28}, {"CTRL", 29}, {"SHIFT", 42}, {"ALT", 56},
    {"SPACE", 57}, {"UP", 72}, {"DOWN", 80}, {"LEFT", 75}, {"RIGHT", 77},
    {"F12", 88}, {"TAB", 15}, {"BKSP", 14}, {0, 0}
};

static int KeyByName(char *s)
{
    int i;
    for (i = 0; keynames[i].name; i++)
        if (!strcmp(s, keynames[i].name)) return keynames[i].sc;
    if (s[0] && !s[1]) {
        for (i = 1; i < (int)sizeof(asciitab); i++)
            if (asciitab[i] == s[0]) return i;
    }
    if (s[0] == '#') return atoi(s + 1);
    return 0;
}

static void AutoHold(int sc, int n)
{
    int i;
    if (!sc) return;
    PushKey(sc);
    for (i = 0; i < 8; i++) if (holdsc[i] == sc || !holdsc[i]) break;
    if (i == 8) i = 0;
    holdsc[i] = (byte)sc;
    holdleft[i] = n;
}

void AutoInit(char *fname)
{
    FILE *f;
    long n;
    f = fopen(fname, "rb");
    if (!f) Fatal("cannot open automation script");
    fseek(f, 0L, SEEK_END);
    n = ftell(f);
    fseek(f, 0L, SEEK_SET);
    if (n > 30000L) n = 30000L;
    ascr = (char far *)FarAlloc(n + 1);
    alen = (unsigned)fread(ascr, 1, (unsigned)n, f);
    ascr[alen] = 0;
    fclose(f);
    apos = 0;
    auto_mode = 1;
    SeedRnd(4242);
}

static void AutoQuit(void)
{
    SysShutdown();
    printf("AUTO script finished.\n");
    exit(0);
}

static void AutoRun(int tics)
{
    char line[96], cmd[24], arg[24];
    int i, n, a, b;
    vtime += tics;
    for (i = 0; i < 8; i++) {
        if (holdsc[i]) {
            holdleft[i] -= tics;
            if (holdleft[i] <= 0) {
                keydown[holdsc[i]] = 0;
                holdsc[i] = 0;
            }
        }
    }
    if (vtime > 70L * 900L) AutoQuit();
    if (await_t > 0) {
        await_t -= tics;
        if (await_t > 0) return;
    }
    while (await_t <= 0) {
        if (apos >= alen) {
            if (!aend) { aend = 1; await_t = 10; return; }
            AutoQuit();
        }
        n = 0;
        while (apos < alen && ascr[apos] != '\n') {
            if (n < 95 && ascr[apos] != '\r') line[n++] = ascr[apos];
            apos++;
        }
        apos++;
        line[n] = 0;
        cmd[0] = arg[0] = 0;
        n = a = b = 0;
        sscanf(line, "%23s %23s %d %d %d", cmd, arg, &n, &a, &b);
        strupr(cmd);
        if (!cmd[0] || cmd[0] == ';' || cmd[0] == '#') continue;
        if (!strcmp(cmd, "WAIT")) await_t += atoi(arg);
        else if (!strcmp(cmd, "TAP")) { AutoHold(KeyByName(arg), 3); await_t += 6; }
        else if (!strcmp(cmd, "HOLD")) AutoHold(KeyByName(arg), n);
        else if (!strcmp(cmd, "PRESS")) AutoHold(KeyByName(arg), 30000);
        else if (!strcmp(cmd, "RELEASE")) {
            a = KeyByName(arg);
            for (i = 0; i < 8; i++) if (holdsc[i] == a) holdleft[i] = 0;
            keydown[a] = 0;
        }
        else if (!strcmp(cmd, "SHOT")) SaveShot();
        else if (!strcmp(cmd, "WARP")) PlayerWarp(atoi(arg), n, a);
        else if (!strcmp(cmd, "GIVE")) { strupr(arg); AutoGive(arg, n); }
        else if (!strcmp(cmd, "LEVEL")) auto_level = atoi(arg);
        else if (!strcmp(cmd, "QUIT")) AutoQuit();
    }
}

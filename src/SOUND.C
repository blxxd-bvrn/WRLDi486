/*
 * SOUND.C - sound hardware for WRLDi486:
 *   1 kHz system timer (chains the BIOS 18.2 Hz tick), MPU-401 UART MIDI,
 *   OPL2 FM synthesis (AdLib / Sound Blaster) with voice allocation,
 *   and the PC speaker as a monophonic fallback.
 */
#include "wrld.h"
#include "music.h"

int mpu_ok, opl_ok;
static int inited, refs;
int snd_active(void) { return inited; }
static void interrupt (*old8)(void);
static volatile unsigned long msc;
static unsigned acc;

#define PITDIV 1193u
#define MPU_DATA 0x330
#define MPU_STAT 0x331

static void interrupt isr8(void)
{
    msc++;
    acc += PITDIV;
    if (acc < PITDIV) (*old8)();
    else outportb(0x20, 0x20);
}

long snd_ms(void)
{
    unsigned long v;
    if (!inited) return tick_ms();
    disable();
    v = msc;
    enable();
    return (long)v;
}

/* ------------------------------------------------------------ MPU-401 */
static int mpu_wait_write(void)
{
    unsigned n = 0;
    while (inportb(MPU_STAT) & 0x40) if (++n > 20000u) return 0;
    return 1;
}

static int mpu_wait_read(void)
{
    unsigned n = 0;
    while (inportb(MPU_STAT) & 0x80) if (++n > 20000u) return 0;
    return 1;
}

static int mpu_detect(void)
{
    int i, ok = 0;
    if (inportb(MPU_STAT) == 0xFF) return 0;
    if (!mpu_wait_write()) return 0;
    outportb(MPU_STAT, 0xFF);
    for (i = 0; i < 50; i++) {
        if (!mpu_wait_read()) break;
        if (inportb(MPU_DATA) == 0xFE) { ok = 1; break; }
    }
    if (!ok) return 0;
    if (!mpu_wait_write()) return 0;
    outportb(MPU_STAT, 0x3F);
    if (mpu_wait_read()) inportb(MPU_DATA);
    return 1;
}

static void midi_byte(int b)
{
    if (mpu_wait_write()) outportb(MPU_DATA, b);
}

void midi_msg(int st, int d1, int d2)
{
    if (!mpu_ok) return;
    midi_byte(st);
    midi_byte(d1 & 127);
    if ((st & 0xF0) != 0xC0 && (st & 0xF0) != 0xD0) midi_byte(d2 & 127);
}

void midi_alloff(void)
{
    int c;
    if (!mpu_ok) return;
    for (c = 0; c < 16; c++) {
        midi_msg(0xB0 | c, 123, 0);
        midi_msg(0xB0 | c, 120, 0);
    }
}

/* ------------------------------------------------------------ OPL2 */
static void opl_w(int reg, int val)
{
    int i;
    outportb(0x388, reg);
    for (i = 0; i < 6; i++) inportb(0x388);
    outportb(0x389, val);
    for (i = 0; i < 35; i++) inportb(0x388);
}

static int opl_detect(void)
{
    int s1, s2, i;
    opl_w(4, 0x60);
    opl_w(4, 0x80);
    s1 = inportb(0x388);
    opl_w(2, 0xFF);
    opl_w(4, 0x21);
    for (i = 0; i < 400; i++) inportb(0x388);
    delay(2);
    s2 = inportb(0x388);
    opl_w(4, 0x60);
    opl_w(4, 0x80);
    return (s1 & 0xE0) == 0 && (s2 & 0xE0) == 0xC0;
}

static int op_off[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};
static unsigned fnum[12] = {0x157, 0x16B, 0x181, 0x198, 0x1B0, 0x1CA, 0x1E5, 0x202, 0x220, 0x241, 0x263, 0x287};

typedef struct { int tag, on, loaded, key; long age; BYTE r[11]; } VOICE;
static VOICE vc[9];
static long vage;

static void fm_load(int v, BYTE *r)
{
    int m = op_off[v], c = m + 3;
    opl_w(0x20 + m, r[0]); opl_w(0x20 + c, r[1]);
    opl_w(0x40 + m, r[2]); opl_w(0x40 + c, r[3]);
    opl_w(0x60 + m, r[4]); opl_w(0x60 + c, r[5]);
    opl_w(0x80 + m, r[6]); opl_w(0x80 + c, r[7]);
    opl_w(0xE0 + m, r[8] & 3); opl_w(0xE0 + c, r[9] & 3);
    opl_w(0xC0 + v, r[10] & 0x0F);
    memcpy(vc[v].r, r, 11);
    vc[v].loaded = 1;
}

static int tl_scale(int tl, int vel)
{
    int t = (tl & 63) + ((127 - vel) >> 2);
    if (t > 63) t = 63;
    return (tl & 0xC0) | t;
}

void fm_note_on(int tag, BYTE *r, int key, int vel)
{
    int v, best = -1, blk, f;
    long oldest = 0x7FFFFFFFL;
    if (!opl_ok) return;
    for (v = 0; v < 9; v++) if (vc[v].on && vc[v].tag == tag) { fm_note_off(tag); break; }
    for (v = 0; v < 9; v++)
        if (!vc[v].on && vc[v].loaded && !memcmp(vc[v].r, r, 11)) { best = v; break; }
    if (best < 0)
        for (v = 0; v < 9; v++)
            if (!vc[v].on && vc[v].age < oldest) { oldest = vc[v].age; best = v; }
    if (best < 0) {
        oldest = 0x7FFFFFFFL;
        for (v = 0; v < 9; v++) if (vc[v].age < oldest) { oldest = vc[v].age; best = v; }
        opl_w(0xB0 + best, 0);
    }
    v = best;
    if (!vc[v].loaded || memcmp(vc[v].r, r, 11)) fm_load(v, r);
    if (vel < 1) vel = 1;
    if (vel > 127) vel = 127;
    opl_w(0x40 + op_off[v] + 3, tl_scale(r[3], vel));
    if (r[10] & 1) opl_w(0x40 + op_off[v], tl_scale(r[2], vel));
    if (key < 0) key = 0;
    if (key > 127) key = 127;
    blk = key / 12 - 1;
    f = fnum[key % 12];
    if (blk < 0) { blk = 0; f >>= 1; }
    if (blk > 7) blk = 7;
    opl_w(0xA0 + v, f & 0xFF);
    opl_w(0xB0 + v, 0x20 | (blk << 2) | ((f >> 8) & 3));
    vc[v].tag = tag; vc[v].on = 1; vc[v].key = (blk << 10) | f;
    vc[v].age = ++vage;
}

void fm_note_off(int tag)
{
    int v;
    if (!opl_ok) return;
    for (v = 0; v < 9; v++)
        if (vc[v].on && vc[v].tag == tag) {
            opl_w(0xB0 + v, ((vc[v].key >> 10) << 2) | ((vc[v].key >> 8) & 3));
            vc[v].on = 0;
            vc[v].age = ++vage;
        }
}

void fm_alloff(void)
{
    int v;
    if (!opl_ok) return;
    for (v = 0; v < 9; v++) { opl_w(0xB0 + v, 0); vc[v].on = 0; }
}

/* ------------------------------------------------------------ PC speaker */
static int spk_tag[16], spk_key[16], nspk;

static void spk_update(void)
{
    long f;
    int k;
    if (!nspk) { nosound(); return; }
    k = spk_key[nspk - 1];
    f = 440L;
    {
        static int ratio[12] = {1000, 1059, 1122, 1189, 1260, 1335, 1414, 1498, 1587, 1682, 1782, 1888};
        int oct = k / 12 - 5, n = k % 12;
        f = 262L * ratio[n] / 1000L;
        while (oct > 0) { f *= 2; oct--; }
        while (oct < 0) { f /= 2; oct++; }
    }
    if (f < 20) f = 20;
    if (cfg_sound) sound((unsigned)f); else nosound();
}

void spk_on(int tag, int key)
{
    int i;
    for (i = 0; i < nspk; i++) if (spk_tag[i] == tag) break;
    if (i < nspk) { for (; i < nspk - 1; i++) { spk_tag[i] = spk_tag[i + 1]; spk_key[i] = spk_key[i + 1]; } nspk--; }
    if (nspk >= 16) { for (i = 0; i < 15; i++) { spk_tag[i] = spk_tag[i + 1]; spk_key[i] = spk_key[i + 1]; } nspk--; }
    spk_tag[nspk] = tag; spk_key[nspk] = key; nspk++;
    spk_update();
}

void spk_off(int tag)
{
    int i;
    for (i = 0; i < nspk; i++)
        if (spk_tag[i] == tag) {
            for (; i < nspk - 1; i++) { spk_tag[i] = spk_tag[i + 1]; spk_key[i] = spk_key[i + 1]; }
            nspk--;
            break;
        }
    spk_update();
}

/* ------------------------------------------------------------ init */
int snd_init(void)
{
    int r;
    refs++;
    if (inited) return 1;
    if (au_pwm()) au_stop();
    mpu_ok = mpu_detect();
    opl_ok = opl_detect();
    if (opl_ok) {
        for (r = 1; r < 0xF6; r++) opl_w(r, 0);
        opl_w(1, 0x20);
        memset(vc, 0, sizeof(vc));
    }
    nspk = 0;
    disable();
    old8 = getvect(8);
    msc = tick_ms();
    acc = 0;
    setvect(8, isr8);
    outportb(0x43, 0x36);
    outportb(0x40, PITDIV & 0xFF);
    outportb(0x40, PITDIV >> 8);
    enable();
    inited = 1;
    wlog("sound: MPU-401 %s, OPL2 %s", mpu_ok ? "found" : "not found", opl_ok ? "found" : "not found");
    return 1;
}

void snd_done(void)
{
    if (!inited) return;
    if (refs > 1) { refs--; return; }
    refs = 0;
    midi_alloff();
    fm_alloff();
    nspk = 0;
    nosound();
    disable();
    outportb(0x43, 0x36);
    outportb(0x40, 0);
    outportb(0x40, 0);
    setvect(8, old8);
    enable();
    inited = 0;
}

void snd_shutdown(void)
{
    if (inited) { refs = 1; snd_done(); }
}

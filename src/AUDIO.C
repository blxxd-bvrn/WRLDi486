/*
 * AUDIO.C - digital audio for WRLDi486: streaming .WAV playback and
 * recording.
 *
 *   Sound Blaster (DSP 1.x - 4.x): 8-bit DMA through a 16 KB ring split in two
 *   halves.  The card interrupts after each half; au_poll() (called from the
 *   window manager on every loop) refills / saves that half while the other
 *   half plays / records.  Sound files are read from / written to disk, so
 *   their length is limited only by disk space.
 *   PC speaker: pulse-width playback from the timer interrupt (no recording).
 *   16-bit and stereo files are converted to 8-bit mono while streaming.
 */
#include "wrld.h"

#define DMASZ 16384u
#define HALF  8192u

int au_sbok = -1;                   /* -1 unknown, 0 none, 1 present */
unsigned au_dspver;
static unsigned sb_base = 0x220;
static int sb_irq = 7, sb_dma = 1;
static int dma_page[4] = {0x87, 0x83, 0x81, 0x82};

static BYTE far *raw, far *dbuf, far *rbuf;
static unsigned long dphys;
static volatile int ready[2], curh;
static volatile long halves;
static volatile unsigned spos;      /* PC speaker read position */
static int mode;                    /* 0 idle, 1 SB play, 2 speaker play, 3 SB record */
static FILE *af;
static WAVINFO wi;
static int step;
static long base, outw, eofout, recbytes;
static int eofhit, peak;
static void interrupt (*old_irq)(void);
static void interrupt (*old8)(void);
static int old_mask, irq_hooked;
static unsigned pdiv, pacc;
static BYTE ptab[256];
static char recpath[96];

/* ------------------------------------------------------------ WAV helpers */
static long rd32(BYTE *p) { return (long)p[0] | ((long)p[1] << 8) | ((long)p[2] << 16) | ((long)p[3] << 24); }

int wav_info(FILE *f, WAVINFO *w)
{
    BYTE h[12], ck[8], fmt[16];
    long sz;
    int have = 0;
    memset(w, 0, sizeof(WAVINFO));
    fseek(f, 0L, SEEK_SET);
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return 0;
    for (;;) {
        if (fread(ck, 1, 8, f) != 8) return 0;
        sz = rd32(ck + 4);
        if (sz < 0) return 0;
        if (!memcmp(ck, "fmt ", 4)) {
            if (sz < 16 || fread(fmt, 1, 16, f) != 16) return 0;
            fseek(f, sz - 16 + (sz & 1), SEEK_CUR);
            if ((fmt[0] | (fmt[1] << 8)) != 1) return 0;
            w->chans = fmt[2] | (fmt[3] << 8);
            w->rate = (unsigned)rd32(fmt + 4);
            w->bits = fmt[14] | (fmt[15] << 8);
            have = 1;
        } else if (!memcmp(ck, "data", 4)) {
            w->dataofs = ftell(f);
            w->datalen = sz;
            break;
        } else fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    if (!have || (w->bits != 8 && w->bits != 16) || w->chans < 1 || w->chans > 2 || w->rate < 4000 || w->rate > 48000L) return 0;
    {
        long fl;
        fseek(f, 0L, SEEK_END);
        fl = ftell(f);
        if (w->datalen > fl - w->dataofs) w->datalen = fl - w->dataofs;
        fseek(f, w->dataofs, SEEK_SET);
    }
    w->frames = w->datalen / ((long)w->chans * (w->bits / 8));
    return 1;
}

static void w32(FILE *f, long v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); fputc((int)((v >> 16) & 255), f); fputc((int)((v >> 24) & 255), f); }

void wav_header(FILE *f, unsigned rate, long datalen)
{
    fseek(f, 0L, SEEK_SET);
    fwrite("RIFF", 1, 4, f); w32(f, 36 + datalen);
    fwrite("WAVEfmt ", 1, 8, f); w32(f, 16);
    fputc(1, f); fputc(0, f); fputc(1, f); fputc(0, f);
    w32(f, rate); w32(f, rate);
    fputc(1, f); fputc(0, f); fputc(8, f); fputc(0, f);
    fwrite("data", 1, 4, f); w32(f, datalen);
}

/* read up to n 8-bit mono samples (converted) from a positioned WAV stream */
int wav_read8(FILE *f, WAVINFO *w, int stp, BYTE far *out, BYTE far *tmp, unsigned n, long *left)
{
    unsigned frame = w->chans * (w->bits / 8), want, got = 0, i, k, rd;
    unsigned long need;
    while (got < n && *left > 0) {
        want = n - got;
        if (want > 2048) want = 2048;
        need = (unsigned long)want * frame * stp;
        if ((long)need > *left) { need = *left; want = (unsigned)(need / (frame * stp)); if (!want) { *left = 0; break; } need = (unsigned long)want * frame * stp; }
        rd = fread(tmp, 1, (unsigned)need, f);
        *left -= rd;
        k = rd / (frame * stp);
        for (i = 0; i < k; i++) {
            BYTE far *p = tmp + (unsigned)i * frame * stp;
            int v;
            if (w->bits == 8) {
                v = p[0];
                if (w->chans == 2) v = (v + p[1]) >> 1;
            } else {
                v = (signed char)p[1];
                if (w->chans == 2) v = (v + (signed char)p[3]) >> 1;
                v += 128;
            }
            out[got + i] = (BYTE)v;
        }
        got += k;
        if (rd < need) { *left = 0; break; }
    }
    return got;
}

/* ------------------------------------------------------------ Sound Blaster */
static int dsp_w(int v)
{
    unsigned n = 0;
    while (inportb(sb_base + 0xC) & 0x80) if (++n > 30000u) return 0;
    outportb(sb_base + 0xC, v);
    return 1;
}

static int dsp_r(void)
{
    unsigned n = 0;
    while (!(inportb(sb_base + 0xE) & 0x80)) if (++n > 30000u) return -1;
    return inportb(sb_base + 0xA);
}

static int dsp_reset(void)
{
    int i;
    unsigned n;
    outportb(sb_base + 6, 1);
    for (i = 0; i < 32; i++) inportb(sb_base + 6);
    outportb(sb_base + 6, 0);
    for (i = 0; i < 100; i++) {
        n = 0;
        while (!(inportb(sb_base + 0xE) & 0x80)) if (++n > 2000u) break;
        if (inportb(sb_base + 0xA) == 0xAA) return 1;
    }
    return 0;
}

static void parse_blaster(void)
{
    char *e = getenv("BLASTER");
    if (!e) return;
    while (*e) {
        while (*e == ' ') e++;
        switch (*e & 0xDF) {
        case 'A': sb_base = (unsigned)strtol(e + 1, NULL, 16); break;
        case 'I': sb_irq = atoi(e + 1); break;
        case 'D': sb_dma = atoi(e + 1); break;
        }
        while (*e && *e != ' ') e++;
    }
    if (sb_dma < 0 || sb_dma > 3) sb_dma = 1;
    if (sb_irq < 2 || sb_irq > 15) sb_irq = 7;
}

int au_detect(void)
{
    int a, b;
    if (au_sbok >= 0) return au_sbok;
    parse_blaster();
    au_sbok = dsp_reset();
    if (au_sbok) {
        dsp_w(0xE1);
        a = dsp_r(); b = dsp_r();
        au_dspver = (a < 0 || b < 0) ? 0x100 : (a << 8) | b;
    }
    return au_sbok;
}

static void mixer(int reg, int val) { outportb(sb_base + 4, reg); outportb(sb_base + 5, val); }

static void single_block(int rec, unsigned h)
{
    dsp_w(rec ? 0x24 : 0x14);
    dsp_w((HALF - 1) & 0xFF);
    dsp_w((HALF - 1) >> 8);
    (void)h;
}

static void interrupt sb_isr(void)
{
    inportb(sb_base + 0xE);
    if (mode == 1 || mode == 3) {
        ready[curh] = 1;
        curh ^= 1;
        halves++;
        if (au_dspver < 0x201) single_block(mode == 3, curh);
    }
    if (sb_irq >= 8) outportb(0xA0, 0x20);
    outportb(0x20, 0x20);
}

static void hook_irq(void)
{
    int vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    if (irq_hooked) return;
    disable();
    old_irq = getvect(vec);
    setvect(vec, sb_isr);
    if (sb_irq < 8) { old_mask = inportb(0x21); outportb(0x21, old_mask & ~(1 << sb_irq)); }
    else {
        old_mask = inportb(0xA1);
        outportb(0xA1, old_mask & ~(1 << (sb_irq - 8)));
        outportb(0x21, inportb(0x21) & ~4);
    }
    irq_hooked = 1;
    enable();
}

static void unhook_irq(void)
{
    int vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    if (!irq_hooked) return;
    disable();
    if (sb_irq < 8) outportb(0x21, (inportb(0x21) & ~(1 << sb_irq)) | (old_mask & (1 << sb_irq)));
    else outportb(0xA1, (inportb(0xA1) & ~(1 << (sb_irq - 8))) | (old_mask & (1 << (sb_irq - 8))));
    setvect(vec, old_irq);
    irq_hooked = 0;
    enable();
}

static void dma_setup(int rec)
{
    outportb(0x0A, 4 | sb_dma);
    outportb(0x0C, 0);
    outportb(0x0B, (rec ? 0x54 : 0x58) | sb_dma);
    outportb(sb_dma * 2, (int)(dphys & 0xFF));
    outportb(sb_dma * 2, (int)((dphys >> 8) & 0xFF));
    outportb(dma_page[sb_dma], (int)((dphys >> 16) & 0xFF));
    outportb(sb_dma * 2 + 1, (DMASZ - 1) & 0xFF);
    outportb(sb_dma * 2 + 1, (DMASZ - 1) >> 8);
    outportb(0x0A, sb_dma);
}

static unsigned dma_pos(void)
{
    unsigned lo, hi, c;
    disable();
    outportb(0x0C, 0);
    lo = inportb(sb_dma * 2 + 1);
    hi = inportb(sb_dma * 2 + 1);
    enable();
    c = lo | (hi << 8);
    if (c >= DMASZ) return 0;
    return DMASZ - 1 - c;
}

static void sb_go(int rec, unsigned rate)
{
    curh = 0; halves = 0; ready[0] = ready[1] = 0;
    hook_irq();
    dma_setup(rec);
    if (au_dspver >= 0x400) {
        if (rec) { mixer(0x3D, 0x01); mixer(0x3E, 0x01); mixer(0x3A, 0xE0); }
        dsp_w(rec ? 0x42 : 0x41);
        dsp_w(rate >> 8);
        dsp_w(rate & 0xFF);
        dsp_w(rec ? 0xCE : 0xC6);
        dsp_w(0x00);
        dsp_w((HALF - 1) & 0xFF);
        dsp_w((HALF - 1) >> 8);
    } else {
        if (au_dspver >= 0x300 && rec) mixer(0x0C, 0x00);
        dsp_w(rec ? 0xD3 : 0xD1);
        dsp_w(0x40);
        dsp_w(256 - (int)(1000000L / rate));
        if (au_dspver >= 0x201) {
            dsp_w(0x48);
            dsp_w((HALF - 1) & 0xFF);
            dsp_w((HALF - 1) >> 8);
            dsp_w(rec ? 0x2C : 0x1C);
        } else single_block(rec, 0);
    }
}

static void sb_halt(void)
{
    dsp_reset();
    dsp_w(0xD3);
    outportb(0x0A, 4 | sb_dma);
    unhook_irq();
}

/* ------------------------------------------------------------ PC speaker */
static void interrupt pwm_isr(void)
{
    outportb(0x42, ptab[dbuf[spos]]);
    if (++spos == HALF) { ready[0] = 1; curh = 1; halves++; }
    else if (spos >= DMASZ) { spos = 0; ready[1] = 1; curh = 0; halves++; }
    pacc += pdiv;
    if (pacc < pdiv) (*old8)();
    else outportb(0x20, 0x20);
}

static int pwm_go(unsigned rate)
{
    int i;
    pdiv = (unsigned)(1193182L / rate);
    if (pdiv < 40 || pdiv > 255 || snd_active()) return 0;
    for (i = 0; i < 256; i++) ptab[i] = (BYTE)(1 + (int)((long)i * (pdiv - 2) / 255));
    spos = 0; curh = 0; halves = 0; ready[0] = ready[1] = 0; pacc = 0;
    disable();
    outportb(0x61, inportb(0x61) | 3);
    outportb(0x43, 0x90);
    outportb(0x42, 1);
    old8 = getvect(8);
    setvect(8, pwm_isr);
    outportb(0x43, 0x36);
    outportb(0x40, pdiv & 0xFF);
    outportb(0x40, pdiv >> 8);
    enable();
    return 1;
}

static void pwm_halt(void)
{
    disable();
    outportb(0x43, 0x36);
    outportb(0x40, 0);
    outportb(0x40, 0);
    setvect(8, old8);
    outportb(0x61, inportb(0x61) & ~3);
    outportb(0x43, 0xB6);
    enable();
}

/* ------------------------------------------------------------ buffers */
static int alloc_dma(void)
{
    unsigned long p;
    raw = (BYTE far *)farmalloc(2L * DMASZ + 16);
    if (!raw) return 0;
    p = ((unsigned long)FP_SEG(raw) << 4) + FP_OFF(raw);
    if ((p & 0xFFFFUL) + DMASZ > 0x10000UL) { p = (p + 0xFFFFUL) & ~0xFFFFUL; }
    dphys = p;
    dbuf = (BYTE far *)MK_FP((unsigned)(p >> 4), (unsigned)(p & 15));
    {
        unsigned long rp = ((unsigned long)FP_SEG(raw) << 4) + FP_OFF(raw);
        unsigned long r2 = (p == rp) ? p + DMASZ : rp;
        rbuf = (BYTE far *)MK_FP((unsigned)(r2 >> 4), (unsigned)(r2 & 15));
    }
    return 1;
}

static void free_dma(void)
{
    if (raw) farfree(raw);
    raw = dbuf = rbuf = NULL;
}

static long src_left;

static void fill(int h)
{
    BYTE far *d = dbuf + (unsigned)h * HALF;
    int got = 0, i, pk = 0, v;
    if (!eofhit) {
        got = wav_read8(af, &wi, step, d, rbuf, HALF, &src_left);
        for (i = 0; i < got; i += 16) { v = d[i] - 128; if (v < 0) v = -v; if (v > pk) pk = v; }
        peak = pk;
        if (got < (int)HALF) { eofhit = 1; eofout = outw + got; }
    }
    if (got < (int)HALF) memset(d + got, 0x80, HALF - got);
    outw += HALF;
}

/* ------------------------------------------------------------ public */
int au_state(void) { return mode == 3 ? 2 : mode ? 1 : 0; }
unsigned au_rate(void) { return wi.rate / step; }
long au_len(void) { return mode == 3 ? recbytes : wi.frames / step; }
int au_level(void) { return peak; }
int au_pwm(void) { return mode == 2; }

long au_pos(void)
{
    long p;
    unsigned dp;
    if (!mode) return 0;
    if (mode == 2) dp = spos; else dp = dma_pos();
    p = halves * (long)HALF + (long)(dp % HALF);
    if (mode == 3) return p;
    if (eofhit && p > eofout) p = eofout;
    return base + p;
}

void au_stop(void)
{
    if (!mode) return;
    if (mode == 1 || mode == 3) {
        if (mode == 3) {
            unsigned dp = dma_pos(), part;
            int h = curh;
            part = dp >= (unsigned)h * HALF ? dp - h * HALF : 0;
            if (part > HALF) part = HALF;
            sb_halt();
            if (ready[h ^ 1]) { fwrite(dbuf + (h ^ 1) * HALF, 1, HALF, af); recbytes += HALF; ready[h ^ 1] = 0; }
            if (part) { fwrite(dbuf + h * HALF, 1, part, af); recbytes += part; }
            wav_header(af, wi.rate, recbytes);
        } else sb_halt();
    } else if (mode == 2) pwm_halt();
    mode = 0;
    if (af) { fclose(af); af = NULL; }
    free_dma();
    peak = 0;
}

void au_poll(void)
{
    int h;
    if (!mode) return;
    for (h = 0; h < 2; h++) {
        if (!ready[h]) continue;
        ready[h] = 0;
        if (mode == 3) {
            BYTE far *d = dbuf + (unsigned)h * HALF;
            int i, pk = 0, v;
            if (fwrite(d, 1, HALF, af) != HALF) { au_stop(); return; }
            recbytes += HALF;
            for (i = 0; i < (int)HALF; i += 8) { v = d[i] - 128; if (v < 0) v = -v; if (v > pk) pk = v; }
            peak = pk;
        } else fill(h);
    }
    if ((mode == 1 || mode == 2) && eofhit && halves * (long)HALF >= eofout + HALF) au_stop();
    if ((mode == 1 || mode == 2) && eofhit && au_pos() - base >= eofout) au_stop();
}

int au_play_file(const char *path, long start)
{
    au_stop();
    af = fopen(path, "rb");
    if (!af) return 0;
    if (!wav_info(af, &wi)) { fclose(af); af = NULL; return 0; }
    step = 1;
    while (wi.rate / step > 22050u) step++;
    if (start < 0) start = 0;
    if (start >= wi.frames / step) start = 0;
    fseek(af, wi.dataofs + start * step * (long)wi.chans * (wi.bits / 8), SEEK_SET);
    src_left = wi.datalen - start * step * (long)wi.chans * (wi.bits / 8);
    base = start;
    outw = 0; eofhit = 0; eofout = 0x7FFFFFFFL;
    if (!alloc_dma()) { fclose(af); af = NULL; return 0; }
    fill(0);
    fill(1);
    if (au_detect()) { mode = 1; sb_go(0, wi.rate / step); return 1; }
    if (pwm_go(wi.rate / step)) { mode = 2; return 2; }
    free_dma();
    fclose(af); af = NULL;
    return 0;
}

int au_record_file(const char *path, unsigned rate)
{
    au_stop();
    if (!au_detect()) return 0;
    if (rate > 22050u) rate = 22050u;
    if (rate < 5000u) rate = 5000u;
    str_ncpy(recpath, path, sizeof(recpath));
    af = fopen(path, "wb+");
    if (!af) return 0;
    wav_header(af, rate, 0);
    if (!alloc_dma()) { fclose(af); af = NULL; return 0; }
    memset(&wi, 0, sizeof(wi));
    wi.rate = rate; wi.bits = 8; wi.chans = 1;
    step = 1;
    recbytes = 0;
    base = 0;
    mode = 3;
    sb_go(1, rate);
    return 1;
}

/* the startup sound uses the same streaming engine */
int wav_play(const char *path) { return au_play_file(path, 0); }
void wav_poll(void) { au_poll(); }
void wav_stop(void) { au_stop(); }
int wav_playing(void) { return mode != 0; }

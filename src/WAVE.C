/*
 * WAVE.C - background playback of 8-bit PCM .WAV files (the startup sound).
 *
 *   Sound Blaster: single-cycle 8-bit DMA, the next block is started from
 *   the card's interrupt, so playback continues while WRLDi486 works.
 *   No Sound Blaster: PC speaker pulse-width playback driven by the timer
 *   interrupt at the sample rate (the BIOS clock keeps running).
 */
#include "wrld.h"

static BYTE far *wbuf;
static unsigned long wlen, wpos;
static unsigned wrate;
static volatile int wbusy, wdone;
static int wmode;                   /* 0 idle, 1 Sound Blaster, 2 PC speaker */
static unsigned sb_base = 0x220;
static int sb_irq = 7, sb_dma = 1;
static void interrupt (*old_irq)(void);
static void interrupt (*old8)(void);
static int old_mask;
static unsigned pwm_div, pwm_acc;
static unsigned long wchunk;
static BYTE pwmtab[256];

static int dma_page[4] = {0x87, 0x83, 0x81, 0x82};

/* ------------------------------------------------------------ Sound Blaster */
static int dsp_write(int v)
{
    unsigned n = 0;
    while (inportb(sb_base + 0xC) & 0x80) if (++n > 30000u) return 0;
    outportb(sb_base + 0xC, v);
    return 1;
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

static void sb_block(void)
{
    unsigned long phys = ((unsigned long)FP_SEG(wbuf) << 4) + FP_OFF(wbuf) + wpos;
    unsigned long n = wlen - wpos, room = 0x10000UL - (phys & 0xFFFFUL);
    if (n > room) n = room;
    if (n > 0xFFF0UL) n = 0xFFF0UL;
    wchunk = n;
    outportb(0x0A, 4 | sb_dma);
    outportb(0x0C, 0);
    outportb(0x0B, 0x48 | sb_dma);
    outportb(sb_dma * 2, (int)(phys & 0xFF));
    outportb(sb_dma * 2, (int)((phys >> 8) & 0xFF));
    outportb(dma_page[sb_dma], (int)((phys >> 16) & 0xFF));
    outportb(sb_dma * 2 + 1, (int)((n - 1) & 0xFF));
    outportb(sb_dma * 2 + 1, (int)(((n - 1) >> 8) & 0xFF));
    outportb(0x0A, sb_dma);
    dsp_write(0x14);
    dsp_write((int)((n - 1) & 0xFF));
    dsp_write((int)(((n - 1) >> 8) & 0xFF));
}

static void interrupt sb_isr(void)
{
    inportb(sb_base + 0xE);
    if (wbusy) {
        wpos += wchunk;
        if (wpos < wlen) sb_block();
        else { wbusy = 0; wdone = 1; }
    }
    if (sb_irq >= 8) outportb(0xA0, 0x20);
    outportb(0x20, 0x20);
}

static int sb_start(void)
{
    int vec, mask;
    parse_blaster();
    if (!dsp_reset()) return 0;
    vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    disable();
    old_irq = getvect(vec);
    setvect(vec, sb_isr);
    if (sb_irq < 8) { old_mask = inportb(0x21); outportb(0x21, old_mask & ~(1 << sb_irq)); }
    else {
        old_mask = inportb(0xA1);
        outportb(0xA1, old_mask & ~(1 << (sb_irq - 8)));
        mask = inportb(0x21);
        outportb(0x21, mask & ~4);
    }
    enable();
    dsp_write(0xD1);
    dsp_write(0x40);
    dsp_write(256 - (int)(1000000L / wrate));
    wpos = 0;
    wbusy = 1;
    wdone = 0;
    sb_block();
    return 1;
}

static void sb_stop(void)
{
    int vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    wbusy = 0;
    dsp_write(0xD0);
    dsp_write(0xD3);
    outportb(0x0A, 4 | sb_dma);
    disable();
    if (sb_irq < 8) outportb(0x21, (inportb(0x21) & ~(1 << sb_irq)) | (old_mask & (1 << sb_irq)));
    else outportb(0xA1, (inportb(0xA1) & ~(1 << (sb_irq - 8))) | (old_mask & (1 << (sb_irq - 8))));
    setvect(vec, old_irq);
    enable();
}

/* ------------------------------------------------------------ PC speaker (PWM) */
static void interrupt pwm_isr(void)
{
    if (wbusy) {
        outportb(0x42, pwmtab[wbuf[(unsigned)wpos]]);
        if (++wpos >= wlen) { wbusy = 0; wdone = 1; }
    }
    pwm_acc += pwm_div;
    if (pwm_acc < pwm_div) (*old8)();
    else outportb(0x20, 0x20);
}

static int pwm_start(void)
{
    pwm_div = (unsigned)(1193182L / wrate);
    if (pwm_div < 40 || pwm_div > 255) return 0;
    {
        int i;
        for (i = 0; i < 256; i++) pwmtab[i] = (BYTE)(1 + (int)((long)i * (pwm_div - 2) / 255));
    }
    wpos = 0;
    wbusy = 1;
    wdone = 0;
    pwm_acc = 0;
    disable();
    outportb(0x61, inportb(0x61) | 3);
    outportb(0x43, 0x90);
    outportb(0x42, 1);
    old8 = getvect(8);
    setvect(8, pwm_isr);
    outportb(0x43, 0x36);
    outportb(0x40, pwm_div & 0xFF);
    outportb(0x40, pwm_div >> 8);
    enable();
    return 1;
}

static void pwm_stop(void)
{
    wbusy = 0;
    disable();
    outportb(0x43, 0x36);
    outportb(0x40, 0);
    outportb(0x40, 0);
    setvect(8, old8);
    outportb(0x61, inportb(0x61) & ~3);
    outportb(0x43, 0xB6);
    enable();
}

/* ------------------------------------------------------------ public */
static long rd32(BYTE *p) { return (long)p[0] | ((long)p[1] << 8) | ((long)p[2] << 16) | ((long)p[3] << 24); }

void wav_stop(void)
{
    if (wmode == 1) sb_stop();
    else if (wmode == 2) pwm_stop();
    wmode = 0;
    if (wbuf) { farfree(wbuf); wbuf = NULL; }
}

void wav_poll(void)
{
    if (wmode && (wdone || !wbusy)) wav_stop();
}

int wav_playing(void) { return wmode != 0; }

int wav_play(const char *path)
{
    FILE *f;
    BYTE h[12], ck[8], fmt[16];
    long sz;
    int have_fmt = 0;
    unsigned long n, got;
    wav_stop();
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return 0; }
    for (;;) {
        if (fread(ck, 1, 8, f) != 8) { fclose(f); return 0; }
        sz = rd32(ck + 4);
        if (sz < 0) { fclose(f); return 0; }
        if (!memcmp(ck, "fmt ", 4)) {
            if (sz < 16 || fread(fmt, 1, 16, f) != 16) { fclose(f); return 0; }
            fseek(f, sz - 16 + (sz & 1), SEEK_CUR);
            if ((fmt[0] | (fmt[1] << 8)) != 1 || (fmt[2] | (fmt[3] << 8)) != 1 || (fmt[14] | (fmt[15] << 8)) != 8) { fclose(f); return 0; }
            wrate = (unsigned)rd32(fmt + 4);
            have_fmt = 1;
        } else if (!memcmp(ck, "data", 4)) break;
        else fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    if (!have_fmt || wrate < 4000 || wrate > 22050 || sz <= 0) { fclose(f); return 0; }
    if (sz > 65000L) sz = 65000L;
    wbuf = (BYTE far *)farmalloc(sz);
    if (!wbuf) { fclose(f); return 0; }
    for (got = 0, n = (unsigned long)sz; got < n; ) {
        unsigned part = (unsigned)((n - got) > 16384UL ? 16384UL : (n - got));
        unsigned r = fread(wbuf + (unsigned)got, 1, part, f);
        if (!r) break;
        got += r;
    }
    fclose(f);
    wlen = got;
    if (!wlen) { farfree(wbuf); wbuf = NULL; return 0; }
    if (sb_start()) { wmode = 1; return 1; }
    if (pwm_start()) { wmode = 2; return 2; }
    farfree(wbuf);
    wbuf = NULL;
    return 0;
}

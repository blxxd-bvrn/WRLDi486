/* MUSDLG.C - Classic WRLD Music Maker dialogs: channel settings, custom FM
 * sound editor, pattern properties and project settings. */
#include "wrld.h"
#include "music.h"

/* ------------------------------------------------------------ channel settings */
typedef struct { MSONG *s; int ci, type, sel, ok; } CHD;

static void chd_fill(WINDOW *d, CHD *c)
{
    char b[48];
    int i, n, sel = -1;
    MCHAN *ch = &c->s->ch[c->ci];
    list_clear(d, 14);
    if (c->type == MT_GM) {
        for (i = 0; i < 128; i++) { sprintf(b, "%03d %s", i + 1, gm_names[i] ? gm_names[i] : ""); list_add(d, 14, b, NULL, i); }
        sel = ch->type == MT_GM ? ch->prog : 0;
    } else if (c->type == MT_DRUM) {
        for (i = 27; i < 88; i++) {
            if (!drum_names[i] && (i < 35 || i > 81)) continue;
            sprintf(b, "%d %s", i, drum_names[i] ? drum_names[i] : "Drum");
            n = list_add(d, 14, b, NULL, i);
            if (i == ch->key) sel = n;
        }
        if (sel < 0) sel = 0;
    } else {
        for (i = 0; i < c->s->nsnd; i++) { sprintf(b, "%d %s", i + 1, c->s->snd[i].name); list_add(d, 14, b, NULL, i); }
        sel = ch->snd < c->s->nsnd ? ch->snd : 0;
    }
    ctl_setvalue(d, 14, sel);
    ctl_enable(d, 21, c->type == MT_FM);
}

static void chd_apply(WINDOW *d, CHD *c, MCHAN *dst)
{
    int i = ctl_getvalue(d, 14), k;
    long v = i >= 0 ? list_data(d, 14, i) : 0;
    str_ncpy(dst->name, ctl_gettext(d, 10), 16);
    if (!dst->name[0]) strcpy(dst->name, "Channel");
    dst->type = c->type;
    if (c->type == MT_GM) dst->prog = (BYTE)v;
    else if (c->type == MT_DRUM) dst->key = (BYTE)v;
    else dst->snd = (BYTE)v;
    if (c->type != MT_DRUM) {
        k = parse_key(ctl_gettext(d, 15));
        if (k >= 0) dst->key = k;
    }
    dst->vol = ctl_getvalue(d, 16);
    dst->pan = ctl_getvalue(d, 17);
}

static long chd_proc(WINDOW *w, int msg, int a, long b)
{
    CHD *c = (CHD *)w->data;
    char t[16];
    switch (msg) {
    case WM_PAINT:
        sprintf(t, "%d", ctl_getvalue(w, 16));
        g_text(174, 216, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
        sprintf(t, "%d", ctl_getvalue(w, 17) - 64);
        g_text(174, 262, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(12, 242, "L", FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(160, 242, "R", FNT_SANS, SYSC(SC_WINDOWTEXT));
        return 1;
    case WM_COMMAND:
        if ((a == 11 || a == 12 || a == 13) && b == CN_CLICKED) {
            int nt = a == 11 ? MT_GM : a == 12 ? MT_DRUM : MT_FM;
            if (nt == MT_FM && !c->s->nsnd) mm_addsound(c->s, 10);
            if (nt != c->type) { c->type = nt; chd_fill(w, c); }
            ctl_enable(w, 15, c->type != MT_DRUM);
            return 1;
        }
        if ((a == 16 || a == 17) && b == CN_CHANGE) { wm_invalrect(w, 170, 210, 40, 70); return 1; }
        if (a == 14 && b == CN_SELCHANGE && c->type == MT_DRUM) return 1;
        if ((a == 20 || (a == 14 && b == CN_DBLCLK)) && (b == CN_CLICKED || b == CN_DBLCLK)) {
            MCHAN save = c->s->ch[c->ci];
            int key;
            chd_apply(w, c, &c->s->ch[c->ci]);
            key = c->s->ch[c->ci].key;
            mm_setup_midi(c->s);
            mm_preview(c->s, c->ci, key, 110, 600);
            (void)save;
            return 1;
        }
        if (a == 21 && b == CN_CLICKED) {
            int i = ctl_getvalue(w, 14);
            mm_sound_editor(w, c->s, i >= 0 ? (int)list_data(w, 14, i) : 0);
            chd_fill(w, c);
            ctl_setvalue(w, 14, i);
            return 1;
        }
        if (a == IDOK && b == CN_CLICKED) {
            if (c->type != MT_DRUM && parse_key(ctl_gettext(w, 15)) < 0) {
                msgbox(w, "Please enter a note such as C4, F#3 or a MIDI note number (0-127).", "Channel Settings", MB_OK | MB_ICONEXCLAM);
                return 1;
            }
            chd_apply(w, c, &c->s->ch[c->ci]);
            c->s->dirty = 1;
            c->ok = 1;
            mm_setup_midi(c->s);
            dlg_end(w, IDOK);
            return 1;
        }
        if (a == IDCANCEL && b == CN_CLICKED) { dlg_end(w, IDCANCEL); return 1; }
        break;
    }
    return dlg_defproc(w, msg, a, b);
}

int mm_channel_dlg(WINDOW *owner, MSONG *s, int ci)
{
    CHD c;
    WINDOW *d;
    CONTROL *sb;
    char kn[8];
    MCHAN saved;
    if (ci < 0 || ci >= s->nch) return 0;
    saved = s->ch[ci];
    c.s = s; c.ci = ci; c.type = s->ch[ci].type; c.ok = 0;
    d = dlg_create(owner, "Channel Settings", 440, 300, chd_proc, &c);
    if (!d) return 0;
    ctl_add(d, CT_LABEL, 0, 12, 14, 50, 18, "&Name:", 0);
    ctl_add(d, CT_EDIT, 10, 64, 10, 148, 24, s->ch[ci].name, 0);
    ctl_add(d, CT_GROUP, 0, 12, 42, 200, 96, "Sound Source", 0);
    ctl_add(d, CT_RADIO, 11, 20, 62, 188, 22, "General &MIDI Instrument", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 12, 20, 86, 188, 22, "General MIDI &Drum", 0);
    ctl_add(d, CT_RADIO, 13, 20, 110, 188, 22, "&Custom FM Sound", 0);
    ctl_add(d, CT_LABEL, 0, 12, 152, 110, 18, "Default N&ote:", 0);
    key_name(s->ch[ci].key, kn);
    ctl_add(d, CT_EDIT, 15, 120, 148, 60, 24, kn, 0);
    ctl_add(d, CT_LABEL, 0, 12, 176, 200, 18, "(for the step sequencer)", 0);
    ctl_add(d, CT_LABEL, 0, 12, 198, 100, 18, "&Volume", 0);
    sb = ctl_add(d, CT_HSCROLL, 16, 12, 214, 156, 17, "", 0);
    if (sb) { sb->sb.min = 0; sb->sb.max = 127; sb->sb.page = 10; sb->sb.pos = s->ch[ci].vol; }
    ctl_add(d, CT_LABEL, 0, 24, 242, 100, 18, "&Pan", 0);
    sb = ctl_add(d, CT_HSCROLL, 17, 12, 260, 156, 17, "", 0);
    if (sb) { sb->sb.min = 0; sb->sb.max = 127; sb->sb.page = 8; sb->sb.pos = s->ch[ci].pan; }
    ctl_add(d, CT_LABEL, 0, 224, 10, 200, 18, "&Instrument / Sound:", 0);
    ctl_add(d, CT_LIST, 14, 224, 30, 204, 148, "", 0);
    ctl_add(d, CT_BUTTON, 20, 224, 190, 96, 26, "&Test", 0);
    ctl_add(d, CT_BUTTON, 21, 332, 190, 96, 26, "&Edit Sound...", 0);
    ctl_add(d, CT_BUTTON, IDOK, 224, 262, 96, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 332, 262, 96, 26, "Cancel", 0);
    ctl_setvalue(d, c.type == MT_GM ? 11 : c.type == MT_DRUM ? 12 : 13, 1);
    ctl_enable(d, 15, c.type != MT_DRUM);
    chd_fill(d, &c);
    ctl_focus(d, ctl_find(d, 14));
    dlg_run(d);
    mm_preview_off(s);
    if (!c.ok) { s->ch[ci] = saved; mm_setup_midi(s); }
    return c.ok;
}

/* ------------------------------------------------------------ custom FM sound editor */
typedef struct { MSONG *s; int si; int testing; long toff; int busy; } SED;
static char *wave_names[4] = {"Sine", "Half Sine", "Abs Sine", "Pulse"};
static char *slider_names[7] = {"Attack", "Decay", "Sustain", "Release", "Level", "Multiply", "Wave"};
static int slider_max[7] = {15, 15, 15, 15, 63, 15, 3};

static int get_param(MSOUND *d, int op, int p)
{
    switch (p) {
    case 0: return d->r[4 + op] >> 4;
    case 1: return d->r[4 + op] & 15;
    case 2: return 15 - (d->r[6 + op] >> 4);
    case 3: return d->r[6 + op] & 15;
    case 4: return 63 - (d->r[2 + op] & 63);
    case 5: return d->r[op] & 15;
    case 6: return d->r[8 + op] & 3;
    }
    return 0;
}

static void set_param(MSOUND *d, int op, int p, int v)
{
    switch (p) {
    case 0: d->r[4 + op] = (d->r[4 + op] & 0x0F) | (v << 4); break;
    case 1: d->r[4 + op] = (d->r[4 + op] & 0xF0) | (v & 15); break;
    case 2: d->r[6 + op] = (d->r[6 + op] & 0x0F) | ((15 - v) << 4); break;
    case 3: d->r[6 + op] = (d->r[6 + op] & 0xF0) | (v & 15); break;
    case 4: d->r[2 + op] = (d->r[2 + op] & 0xC0) | (63 - v); break;
    case 5: d->r[op] = (d->r[op] & 0xF0) | (v & 15); break;
    case 6: d->r[8 + op] = v & 3; break;
    }
}

static int flag_bits[4] = {0x80, 0x40, 0x20, 0x10};

static void sed_load(WINDOW *w, SED *e)
{
    MSOUND *d;
    int op, p, f;
    char kn[8];
    e->busy = 1;
    if (e->si >= e->s->nsnd) e->si = e->s->nsnd - 1;
    if (e->si < 0) e->si = 0;
    d = &e->s->snd[e->si];
    ctl_settext(w, 13, d->name);
    for (op = 0; op < 2; op++) {
        for (p = 0; p < 7; p++) {
            CONTROL *c = ctl_find(w, 20 + op * 10 + p);
            if (c) { c->sb.pos = get_param(d, op, p); ctl_invalidate(c); }
        }
        for (f = 0; f < 4; f++) ctl_setvalue(w, 40 + op * 10 + f, (d->r[op] & flag_bits[f]) != 0);
    }
    {
        CONTROL *c = ctl_find(w, 60);
        if (c) { c->sb.pos = (d->r[10] >> 1) & 7; ctl_invalidate(c); }
    }
    ctl_setvalue(w, (d->r[10] & 1) ? 62 : 61, 1);
    ctl_setvalue(w, 63, d->fixed);
    key_name(d->fixkey, kn);
    ctl_settext(w, 64, kn);
    ctl_enable(w, 64, d->fixed);
    ctl_enable(w, 12, e->s->nsnd > 1);
    e->busy = 0;
    wm_invalidate(w);
}

static void sed_fill(WINDOW *w, SED *e)
{
    char b[24];
    int i;
    list_clear(w, 10);
    for (i = 0; i < e->s->nsnd; i++) { sprintf(b, "%d %s", i + 1, e->s->snd[i].name); list_add(w, 10, b, NULL, i); }
    ctl_setvalue(w, 10, e->si);
}

static void sed_test(WINDOW *w, SED *e, int key)
{
    MSOUND *d = &e->s->snd[e->si];
    if (!opl_ok) { msgbox(w, "No FM synthesizer (AdLib / Sound Blaster) was found.\nCustom sounds play on the PC speaker instead.", "Sound Editor", MB_OK | MB_ICONINFO); }
    if (e->testing) { fm_note_off(9999); spk_off(9999); }
    if (opl_ok && mm_device != 2) fm_note_on(9999, d->r, d->fixed ? d->fixkey : key, 110);
    else spk_on(9999, d->fixed ? d->fixkey : key);
    e->testing = 1;
    e->toff = snd_ms() + 900;
}

static int sed_save_file(MSOUND *d, const char *path)
{
    FILE *f = fopen(path, "w");
    int i;
    if (!f) return 0;
    fprintf(f, "WRLDSOUND 1\n%s\n", d->name);
    for (i = 0; i < 11; i++) fprintf(f, "%02X ", d->r[i]);
    fprintf(f, "%d %d\n", d->fixed, d->fixkey);
    fclose(f);
    return 1;
}

static int sed_load_file(MSOUND *d, const char *path)
{
    FILE *f = fopen(path, "r");
    char line[80];
    int h[13], i, n;
    if (!f) return 0;
    if (!fgets(line, sizeof(line), f) || strncmp(line, "WRLDSOUND", 9)) { fclose(f); return 0; }
    if (!fgets(line, sizeof(line), f)) { fclose(f); return 0; }
    n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    str_ncpy(d->name, line, 16);
    if (!fgets(line, sizeof(line), f) ||
        sscanf(line, "%x %x %x %x %x %x %x %x %x %x %x %d %d", &h[0], &h[1], &h[2], &h[3], &h[4], &h[5], &h[6], &h[7], &h[8], &h[9], &h[10], &h[11], &h[12]) != 13) {
        fclose(f);
        return 0;
    }
    fclose(f);
    for (i = 0; i < 11; i++) d->r[i] = h[i];
    d->fixed = h[11] != 0;
    d->fixkey = h[12] & 127;
    return 1;
}

static void env_paint(MSOUND *d, int x, int y, int w, int h)
{
    int ar = d->r[5] >> 4, dr = d->r[5] & 15, sl = d->r[7] >> 4, rr = d->r[7] & 15;
    int sus = (d->r[1] & 0x20) != 0, pts[10], seg = w / 4;
    int ax = x + (15 - ar) * seg / 15, dx = ax + (15 - dr) * seg / 15, sy = y + sl * (h - 4) / 15 + 2;
    int sx = dx + (sus ? seg : seg / 3), rx = sx + (15 - rr) * seg / 15 + 2;
    g_fill(x, y, w, h, C_BLACK);
    g_rect(x, y, w, h, C_GRAY);
    pts[0] = x; pts[1] = y + h - 2;
    pts[2] = ax; pts[3] = y + 2;
    pts[4] = dx; pts[5] = sy;
    pts[6] = sx; pts[7] = sus ? sy : (sy + (y + h - 2)) / 2;
    pts[8] = rx > x + w - 2 ? x + w - 2 : rx; pts[9] = y + h - 2;
    g_line(pts[0], pts[1], pts[2], pts[3], C_LIME);
    g_line(pts[2], pts[3], pts[4], pts[5], C_LIME);
    g_line(pts[4], pts[5], pts[6], pts[7], C_LIME);
    g_line(pts[6], pts[7], pts[8], pts[9], C_LIME);
}

static long sed_proc(WINDOW *w, int msg, int a, long b)
{
    SED *e = (SED *)w->data;
    MSOUND *d = &e->s->snd[e->si < e->s->nsnd ? e->si : 0];
    char path[96], t[12];
    int op, p, i;
    switch (msg) {
    case WM_PAINT:
        for (op = 0; op < 2; op++)
            for (p = 0; p < 7; p++) {
                int x = 20 + op * 274, y = 96 + p * 20, v = get_param(d, op, p);
                if (p == 6) str_ncpy(t, wave_names[v], 12); else sprintf(t, "%d", v);
                g_text(x + 214, y + 1, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
            }
        sprintf(t, "%d", (d->r[10] >> 1) & 7);
        g_text(234, 295, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
        g_text(452, 290, "Envelope", FNT_SANS, SYSC(SC_WINDOWTEXT));
        env_paint(d, 452, 306, 96, 50);
        return 1;
    case WM_TIMER:
        if (e->testing && snd_ms() >= e->toff) { fm_note_off(9999); spk_off(9999); e->testing = 0; }
        return 1;
    case WM_COMMAND:
        if (e->busy) return 1;
        if (a >= 20 && a <= 36 && (a % 10) <= 6 && b == CN_CHANGE) {
            CONTROL *c = ctl_find(w, a);
            if (!c) return 1;
            set_param(d, a >= 30 ? 1 : 0, a % 10, c->sb.pos);
            e->s->dirty = 1;
            wm_invalidate(w);
            return 1;
        }
        if (a >= 40 && a <= 53 && (a % 10) <= 3 && b == CN_CLICKED) {
            op = a >= 50 ? 1 : 0;
            if (ctl_getvalue(w, a)) d->r[op] |= flag_bits[a % 10];
            else d->r[op] &= ~flag_bits[a % 10];
            e->s->dirty = 1;
            wm_invalidate(w);
            return 1;
        }
        switch (a) {
        case 10:
            if (b == CN_SELCHANGE) { e->si = ctl_getvalue(w, 10); sed_load(w, e); }
            return 1;
        case 11:
            if (b != CN_CLICKED) return 1;
            i = mm_addsound(e->s, 10);
            if (i < 0) { msgbox(w, "No more sounds can be added to this song.", "Sound Editor", MB_OK | MB_ICONEXCLAM); return 1; }
            sprintf(e->s->snd[i].name, "Sound %d", i + 1);
            e->si = i;
            sed_fill(w, e);
            sed_load(w, e);
            return 1;
        case 12:
            if (b != CN_CLICKED || e->s->nsnd <= 1) return 1;
            sprintf(path, "Delete the sound \"%s\"?", d->name);
            if (msgbox(w, path, "Sound Editor", MB_YESNO | MB_ICONQUESTION) != IDYES) return 1;
            for (i = e->si; i < e->s->nsnd - 1; i++) e->s->snd[i] = e->s->snd[i + 1];
            e->s->nsnd--;
            for (i = 0; i < e->s->nch; i++) {
                if (e->s->ch[i].snd == e->si) e->s->ch[i].snd = 0;
                else if (e->s->ch[i].snd > e->si) e->s->ch[i].snd--;
            }
            if (e->si >= e->s->nsnd) e->si = e->s->nsnd - 1;
            e->s->dirty = 1;
            sed_fill(w, e);
            sed_load(w, e);
            return 1;
        case 13:
            if (b == CN_CHANGE) {
                str_ncpy(d->name, ctl_gettext(w, 13), 16);
                {
                    CONTROL *c = ctl_find(w, 10);
                    if (c && e->si < c->nitems && c->items[e->si].text) {
                        char nb[24];
                        sprintf(nb, "%d %s", e->si + 1, d->name);
                        free(c->items[e->si].text);
                        c->items[e->si].text = (char *)malloc(strlen(nb) + 1);
                        if (c->items[e->si].text) strcpy(c->items[e->si].text, nb);
                        ctl_invalidate(c);
                    }
                }
                e->s->dirty = 1;
            }
            return 1;
        case 14:
            if (b == CN_SELCHANGE) {
                char nm[16];
                i = ctl_getvalue(w, 14);
                strcpy(nm, d->name);
                mm_preset(i, d);
                if (strncmp(nm, "Sound ", 6)) strcpy(d->name, nm);
                e->s->dirty = 1;
                sed_fill(w, e);
                sed_load(w, e);
                sed_test(w, e, 60);
            }
            return 1;
        case 60:
            if (b == CN_CHANGE) {
                CONTROL *c = ctl_find(w, 60);
                if (c) d->r[10] = (d->r[10] & 0xF1) | ((c->sb.pos & 7) << 1);
                e->s->dirty = 1;
                wm_invalrect(w, 230, 292, 30, 20);
            }
            return 1;
        case 61: case 62:
            if (b == CN_CLICKED) { d->r[10] = (d->r[10] & 0xFE) | (a == 62 ? 1 : 0); e->s->dirty = 1; }
            return 1;
        case 63:
            if (b == CN_CLICKED) { d->fixed = ctl_getvalue(w, 63); ctl_enable(w, 64, d->fixed); e->s->dirty = 1; }
            return 1;
        case 64:
            if (b == CN_CHANGE) { i = parse_key(ctl_gettext(w, 64)); if (i >= 0) { d->fixkey = i; e->s->dirty = 1; } }
            return 1;
        case 70: case 71: case 72:
            if (b == CN_CLICKED) sed_test(w, e, a == 70 ? 48 : a == 71 ? 60 : 72);
            return 1;
        case 73:
            if (b != CN_CLICKED) return 1;
            path_join(path, g_home, "MUSIC\\SOUNDS\\");
            {
                char fn[16];
                int k = 0;
                for (i = 0; d->name[i] && k < 8; i++) if ((d->name[i] >= 'A' && d->name[i] <= 'Z') || (d->name[i] >= 'a' && d->name[i] <= 'z') || (d->name[i] >= '0' && d->name[i] <= '9')) fn[k++] = d->name[i];
                fn[k] = 0;
                if (!k) strcpy(fn, "SOUND");
                strcat(fn, ".WSN");
                strcat(path, fn);
            }
            if (filedlg(w, "Save Sound", path, "Sounds (*.WSN)|*.WSN", 1) == IDOK && !sed_save_file(d, path))
                msgbox(w, "Cannot save the sound file.", "Sound Editor", MB_OK | MB_ICONSTOP);
            return 1;
        case 74:
            if (b != CN_CLICKED) return 1;
            path_join(path, g_home, "MUSIC\\SOUNDS\\*.WSN");
            if (filedlg(w, "Load Sound", path, "Sounds (*.WSN)|*.WSN|All Files (*.*)|*.*", 0) == IDOK) {
                if (!sed_load_file(d, path)) msgbox(w, "This is not a WRLD sound file.", "Sound Editor", MB_OK | MB_ICONEXCLAM);
                else { e->s->dirty = 1; sed_fill(w, e); sed_load(w, e); sed_test(w, e, 60); }
            }
            return 1;
        case IDOK: case IDCANCEL:
            if (b == CN_CLICKED) dlg_end(w, IDOK);
            return 1;
        }
        break;
    case WM_KEY:
        {
            static char keys[] = "zsxdcvgbhnjm";
            char *q = (a > 0 && a < 128) ? strchr(keys, a | 0x20) : NULL;
            if (q && !(w->focus && w->focus->type == CT_EDIT)) { sed_test(w, e, 60 + (int)(q - keys)); return 1; }
        }
        break;
    case WM_DESTROY:
        fm_note_off(9999);
        spk_off(9999);
        break;
    }
    return dlg_defproc(w, msg, a, b);
}

void mm_sound_editor(WINDOW *owner, MSONG *s, int si)
{
    SED e;
    WINDOW *d;
    int op, p, i;
    char *flags[4] = {"&Tremolo", "&Vibrato", "S&ustain", "&KSR"};
    char *flags2[4] = {"Tremolo", "Vibrato", "Sustain", "KSR"};
    if (!s->nsnd) mm_addsound(s, 10);
    e.s = s; e.si = si; e.testing = 0; e.busy = 0;
    d = dlg_create(owner, "Custom Sound Editor", 560, 372, sed_proc, &e);
    if (!d) return;
    ctl_add(d, CT_LABEL, 0, 12, 14, 56, 18, "&Sound:", 0);
    ctl_add(d, CT_COMBO, 10, 70, 10, 160, 24, "", 0);
    ctl_add(d, CT_BUTTON, 11, 238, 10, 60, 24, "&New", 0);
    ctl_add(d, CT_BUTTON, 12, 302, 10, 64, 24, "&Delete", 0);
    ctl_add(d, CT_LABEL, 0, 376, 14, 44, 18, "Na&me:", 0);
    ctl_add(d, CT_EDIT, 13, 424, 10, 124, 24, "", 0);
    ctl_add(d, CT_LABEL, 0, 12, 46, 100, 18, "Load &Preset:", 0);
    ctl_add(d, CT_COMBO, 14, 112, 42, 160, 24, "", 0);
    for (i = 0; i < mm_npresets(); i++) list_add(d, 14, mm_preset_name(i), NULL, i);
    ctl_add(d, CT_BUTTON, 70, 286, 42, 84, 24, "Test C&3", 0);
    ctl_add(d, CT_BUTTON, 71, 374, 42, 84, 24, "Test C&4", 0);
    ctl_add(d, CT_BUTTON, 72, 462, 42, 86, 24, "Test C&5", 0);
    for (op = 0; op < 2; op++) {
        int gx = 12 + op * 274;
        CONTROL *c;
        ctl_add(d, CT_GROUP, 0, gx, 74, 262, 210, op ? "Carrier (heard)" : "Modulator (tone colour)", 0);
        for (p = 0; p < 7; p++) {
            int y = 96 + p * 20;
            ctl_add(d, CT_LABEL, 0, gx + 8, y + 1, 70, 18, slider_names[p], 0);
            c = ctl_add(d, CT_HSCROLL, 20 + op * 10 + p, gx + 76, y, 136, 17, "", 0);
            if (c) { c->sb.min = 0; c->sb.max = slider_max[p]; c->sb.page = p == 4 ? 8 : 2; }
        }
        for (i = 0; i < 4; i++)
            ctl_add(d, CT_CHECK, 40 + op * 10 + i, gx + 8 + (i % 2) * 124, 240 + (i / 2) * 20, 116, 20, op ? flags2[i] : flags[i], 0);
    }
    ctl_add(d, CT_LABEL, 0, 12, 296, 80, 18, "&Feedback:", 0);
    {
        CONTROL *c = ctl_add(d, CT_HSCROLL, 60, 92, 294, 136, 17, "", 0);
        if (c) { c->sb.min = 0; c->sb.max = 7; c->sb.page = 1; }
    }
    ctl_add(d, CT_RADIO, 61, 286, 294, 72, 20, "F&M", CF_GROUPSTART);
    ctl_add(d, CT_RADIO, 62, 362, 294, 84, 20, "&Additive", 0);
    ctl_add(d, CT_CHECK, 63, 12, 322, 120, 20, "Fi&xed Pitch:", 0);
    ctl_add(d, CT_EDIT, 64, 132, 320, 56, 24, "", 0);
    ctl_add(d, CT_BUTTON, 73, 196, 320, 84, 26, "Sa&ve Sound...", 0);
    ctl_add(d, CT_BUTTON, 74, 286, 320, 84, 26, "&Load Sound...", 0);
    ctl_add(d, CT_BUTTON, IDOK, 374, 336, 70, 26, "Close", CF_DEFAULT);
    sed_fill(d, &e);
    sed_load(d, &e);
    wm_settimer(d, 100);
    ctl_focus(d, ctl_find(d, 10));
    dlg_run(d);
    fm_note_off(9999);
    spk_off(9999);
}

/* ------------------------------------------------------------ pattern properties */
typedef struct { MSONG *s; int pi; } PD;

static long pd_proc(WINDOW *w, int msg, int a, long b)
{
    PD *p = (PD *)w->data;
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        int bars = ctl_getvalue(w, 11) + 1;
        str_ncpy(p->s->pat[p->pi].name, ctl_gettext(w, 10), 16);
        if (!p->s->pat[p->pi].name[0]) sprintf(p->s->pat[p->pi].name, "Pattern %d", p->pi + 1);
        if (bars >= 1 && bars <= 8) p->s->pat[p->pi].len = bars * p->s->bpb * 4;
        p->s->dirty = 1;
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

int mm_pattern_dlg(WINDOW *owner, MSONG *s, int pi)
{
    PD p;
    WINDOW *d;
    char t[40];
    int i, bars;
    if (pi < 0 || pi >= s->npat) return 0;
    p.s = s; p.pi = pi;
    sprintf(t, "Pattern %d Properties", pi + 1);
    d = dlg_create(owner, t, 320, 104, pd_proc, &p);
    if (!d) return 0;
    ctl_add(d, CT_LABEL, 0, 12, 14, 60, 18, "&Name:", 0);
    ctl_add(d, CT_EDIT, 10, 76, 10, 140, 24, s->pat[pi].name, 0);
    ctl_add(d, CT_LABEL, 0, 12, 50, 60, 18, "&Length:", 0);
    ctl_add(d, CT_COMBO, 11, 76, 46, 140, 24, "", 0);
    for (i = 1; i <= 8; i++) { sprintf(t, "%d bar%s (%d steps)", i, i > 1 ? "s" : "", i * s->bpb * 4); list_add(d, 11, t, NULL, i); }
    bars = (s->pat[pi].len + s->bpb * 4 - 1) / (s->bpb * 4);
    if (bars < 1) bars = 1;
    if (bars > 8) bars = 8;
    ctl_setvalue(d, 11, bars - 1);
    ctl_add(d, CT_BUTTON, IDOK, 232, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 232, 42, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 10));
    return dlg_run(d) == IDOK;
}

/* ------------------------------------------------------------ project settings */
static long pj_proc(WINDOW *w, int msg, int a, long b)
{
    MSONG *s = (MSONG *)w->data;
    char t[60];
    if (msg == WM_PAINT) {
        int i, n = 0;
        for (i = 0; i < s->npat; i++) n += s->pat[i].nn;
        sprintf(t, "%d channels, %d patterns, %d notes, %d song blocks", s->nch, s->npat, n, s->nblk);
        g_text(12, 118, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
        sprintf(t, "%d custom FM sounds", s->nsnd);
        g_text(12, 134, t, FNT_SANS, SYSC(SC_WINDOWTEXT));
        return 1;
    }
    if (msg == WM_COMMAND && a == IDOK && b == CN_CLICKED) {
        int tempo = atoi(ctl_gettext(w, 11)), bpb = ctl_getvalue(w, 12) + 2, i;
        if (tempo < 30 || tempo > 300) { msgbox(w, "The tempo must be between 30 and 300 BPM.", "Project Settings", MB_OK | MB_ICONEXCLAM); return 1; }
        str_ncpy(s->name, ctl_gettext(w, 10), 32);
        s->tempo = tempo;
        if (bpb != s->bpb && bpb >= 2 && bpb <= 7) {
            for (i = 0; i < s->npat; i++) {
                int bars = (s->pat[i].len + s->bpb * 4 - 1) / (s->bpb * 4);
                s->pat[i].len = bars * bpb * 4;
            }
            s->bpb = bpb;
        }
        s->dirty = 1;
        mp.tick0 = mp.tick; mp.t0 = snd_ms();
        dlg_end(w, IDOK);
        return 1;
    }
    return dlg_defproc(w, msg, a, b);
}

int mm_project_dlg(WINDOW *owner, MSONG *s)
{
    WINDOW *d = dlg_create(owner, "Project Settings", 340, 156, pj_proc, s);
    char t[16];
    int i;
    if (!d) return 0;
    ctl_add(d, CT_LABEL, 0, 12, 14, 90, 18, "Song &Title:", 0);
    ctl_add(d, CT_EDIT, 10, 104, 10, 140, 24, s->name, 0);
    ctl_add(d, CT_LABEL, 0, 12, 46, 90, 18, "&Tempo (BPM):", 0);
    sprintf(t, "%d", s->tempo);
    ctl_add(d, CT_EDIT, 11, 104, 42, 60, 24, t, 0);
    ctl_add(d, CT_LABEL, 0, 12, 80, 90, 18, "&Beats/Bar:", 0);
    ctl_add(d, CT_COMBO, 12, 104, 76, 90, 24, "", 0);
    for (i = 2; i <= 7; i++) { sprintf(t, "%d / 4", i); list_add(d, 12, t, NULL, i); }
    ctl_setvalue(d, 12, s->bpb - 2);
    ctl_add(d, CT_BUTTON, IDOK, 252, 10, 76, 26, "OK", CF_DEFAULT);
    ctl_add(d, CT_BUTTON, IDCANCEL, 252, 42, 76, 26, "Cancel", 0);
    ctl_focus(d, ctl_find(d, 10));
    return dlg_run(d) == IDOK;
}

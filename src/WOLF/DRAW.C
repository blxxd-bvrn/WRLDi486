/* DRAW.C - 2D drawing: fonts, boxes, pictures, view border, status bar */
#include "WOLF.H"

byte font8[1024];

static word tinyglyph[36] = {
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227,
    011152, 055655, 044447, 057755, 065555, 025552, 065644, 025563, 065655,
    034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247,
    075557, 026227, 061247, 061216, 055711, 074616, 034757, 071222, 075757, 075716
};

static word fseg, foff, savebp;

static void GetFontPtr(void)
{
    savebp = _BP;
    _AX = 0x1130;
    _BH = 3;
    geninterrupt(0x10);
    fseg = _ES;
    foff = _BP;
    _BP = savebp;
}

void InitFont(void)
{
    byte far *f;
    int i;
    GetFontPtr();
    if (fseg == 0) { fseg = 0xF000; foff = 0xFA6E; }
    f = (byte far *)MK_FP(fseg, foff);
    for (i = 0; i < 1024; i++) font8[i] = f[i];
}

void FillRect(int x, int y, int w, int h, byte c)
{
    int j;
    byte far *d;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCRW) w = SCRW - x;
    if (y + h > SCRH) h = SCRH - y;
    if (w <= 0 || h <= 0) return;
    d = screen + (word)y * 320u + x;
    for (j = 0; j < h; j++, d += 320) memset(d, c, w);
}

void Bevel(int x, int y, int w, int h, byte hi, byte lo)
{
    FillRect(x, y, w, 1, hi);
    FillRect(x, y, 1, h, hi);
    FillRect(x, y + h - 1, w, 1, lo);
    FillRect(x + w - 1, y, 1, h, lo);
}

void DrawChar(int x, int y, int ch, byte c)
{
    int r, b;
    byte bits;
    byte far *d;
    ch &= 127;
    for (r = 0; r < 8; r++) {
        if (y + r < 0 || y + r >= SCRH) continue;
        bits = font8[ch * 8 + r];
        d = screen + (word)(y + r) * 320u + x;
        for (b = 0; b < 8; b++)
            if ((bits & (0x80 >> b)) && x + b >= 0 && x + b < SCRW) d[b] = c;
    }
}

void DrawText(int x, int y, char *s, byte c)
{
    while (*s) {
        DrawChar(x, y, *s++, c);
        x += 8;
    }
}

void DrawTextSh(int x, int y, char *s, byte c)
{
    DrawText(x + 1, y + 1, s, C_BLACK);
    DrawText(x, y, s, c);
}

int TextW(char *s) { return (int)strlen(s) * 8; }

void DrawTextC(int y, char *s, byte c)
{
    DrawTextSh((SCRW - TextW(s)) / 2, y, s, c);
}

static void BigChar(int x, int y, int ch, int sx, int sy, byte c)
{
    int r, b;
    byte bits;
    ch &= 127;
    for (r = 0; r < 8; r++) {
        bits = font8[ch * 8 + r];
        for (b = 0; b < 8; b++)
            if (bits & (0x80 >> b)) FillRect(x + b * sx, y + r * sy, sx, sy, c);
    }
}

void DrawBig(int x, int y, char *s, int sx, int sy, byte c, byte sh)
{
    int o = sx > 1 ? sx / 2 + 1 : 1, xx = x;
    char *p;
    if (sh != TRANSP)
        for (p = s; *p; p++) { BigChar(xx + o, y + o, *p, sx, sy, sh); xx += 8 * sx; }
    for (p = s; *p; p++) { BigChar(x, y, *p, sx, sy, c); x += 8 * sx; }
}

void DrawBigC(int y, char *s, int sx, int sy, byte c, byte sh)
{
    DrawBig((SCRW - (int)strlen(s) * 8 * sx) / 2, y, s, sx, sy, c, sh);
}

/* scaled text with a vertical colour gradient and a 1-pixel outline */
void DrawGrad(int x, int y, char *s, int sx, int sy, int ramp, byte outline)
{
    int r, b, ox, oy, xx;
    char *p;
    byte bits;
    for (oy = -1; oy <= 2; oy++)
        for (ox = -1; ox <= 2; ox++) {
            if (!ox && !oy) continue;
            for (p = s, xx = x; *p; p++, xx += 8 * sx)
                for (r = 0; r < 8; r++) {
                    bits = font8[(*p & 127) * 8 + r];
                    for (b = 0; b < 8; b++)
                        if (bits & (0x80 >> b))
                            FillRect(xx + b * sx + ox, y + r * sy + oy, sx, sy, outline);
                }
        }
    for (p = s, xx = x; *p; p++, xx += 8 * sx)
        for (r = 0; r < 8 * sy; r++) {
            bits = font8[(*p & 127) * 8 + r / sy];
            for (b = 0; b < 8; b++)
                if (bits & (0x80 >> b))
                    FillRect(xx + b * sx, y + r, sx, 1, CL(ramp, 15 - (r * 9) / (8 * sy)));
        }
}

void DrawTiny(int x, int y, char *s, byte c)
{
    int r, b, g;
    word bits;
    for (; *s; s++, x += 4) {
        if (*s >= 'A' && *s <= 'Z') g = *s - 'A';
        else if (*s >= '0' && *s <= '9') g = 26 + *s - '0';
        else continue;
        bits = tinyglyph[g];
        for (r = 0; r < 5; r++)
            for (b = 0; b < 3; b++)
                if (bits & (1 << ((4 - r) * 3 + (2 - b))))
                    screen[(word)(y + r) * 320u + x + b] = c;
    }
}

void DrawPic(int x, int y, int w, int h, byte far *p)
{
    int i, j;
    byte far *d;
    byte c;
    for (j = 0; j < h; j++) {
        d = screen + (word)(y + j) * 320u + x;
        for (i = 0; i < w; i++) {
            c = *p++;
            if (c != TRANSP) d[i] = c;
        }
    }
}

void DrawSpriteFlat(int idx, int x, int y, int scale)
{
    sprite_t *s = &sprites[idx];
    int i, j;
    byte c;
    for (i = 0; i < s->w; i++)
        for (j = 0; j < s->h; j++) {
            c = s->data[i * s->h + j];
            if (c != TRANSP)
                FillRect(x + (s->x0 + i) * scale, y + (s->y0 + j) * scale, scale, scale, c);
        }
}

void DrawGunCursor(int x, int y, int frame)
{
    byte g = frame ? CL(R_GREY, 10) : CL(R_GREY, 7);
    FillRect(x, y + 1, 16, 4, g);
    FillRect(x, y + 1, 16, 1, CL(R_GREY, 13));
    FillRect(x + 16, y + 2, 3, 2, CL(R_GREY, 5));
    FillRect(x + 1, y + 5, 5, 6, CL(R_WOOD, 6));
    FillRect(x + 7, y + 5, 3, 2, CL(R_GREY, 4));
    FillRect(x + 14, y, 1, 1, CL(R_GREY, 12));
    if (frame) FillRect(x + 19, y + 1, 3, 4, CL(R_GOLD, 13));
}

void DrawKeyIcon(int x, int y, int silver)
{
    byte k = silver ? CL(R_STEEL, 12) : CL(R_GOLD, 11);
    byte kd = silver ? CL(R_STEEL, 6) : CL(R_GOLD, 6);
    FillRect(x + 1, y + 1, 6, 5, k);
    FillRect(x + 3, y + 3, 2, 1, kd);
    FillRect(x + 3, y + 6, 2, 9, k);
    FillRect(x + 5, y + 10, 2, 1, k);
    FillRect(x + 5, y + 13, 2, 1, k);
    FillRect(x + 4, y + 6, 1, 9, kd);
}

void DrawBorder(void)
{
    FillRect(0, 0, 320, STATUSY, C_BORDER);
    FillRect(VIEWX - 1, VIEWY - 1, VIEWW + 2, 1, C_DKTEAL);
    FillRect(VIEWX - 1, VIEWY - 1, 1, VIEWH + 2, C_DKTEAL);
    FillRect(VIEWX - 1, VIEWY + VIEWH, VIEWW + 2, 1, CL(R_TEAL, 6));
    FillRect(VIEWX + VIEWW, VIEWY - 1, 1, VIEWH + 2, CL(R_TEAL, 6));
}

/* ---------------- status bar ---------------- */
static int st_floor = -1, st_lives = -1, st_health = -1, st_ammo = -1;
static int st_keys = -1, st_weapon = -1, st_face = -1;
static long st_score = -1;
int statusdirty;

static void BigDigit(int x, int y, int d)
{
    int r, b;
    byte bits;
    FillRect(x, y, 8, 16, C_SBAR);
    if (d == -1) return;
    for (r = 0; r < 8; r++) {
        bits = font8[('0' + d) * 8 + r];
        for (b = 0; b < 8; b++)
            if (bits & (0x80 >> b)) {
                screen[(word)(y + r * 2) * 320u + x + b] = C_WHITE;
                screen[(word)(y + r * 2 + 1) * 320u + x + b] = CL(R_GREY, 12);
            }
    }
}

static void Number(int x, int y, int width, long n)
{
    int i;
    long v = n;
    for (i = width - 1; i >= 0; i--) {
        if (v == 0 && i < width - 1) BigDigit(x + i * 8, y, -1);
        else BigDigit(x + i * 8, y, (int)(v % 10));
        v /= 10;
    }
}

static void Section(int x0, int x1, char *label)
{
    Bevel(x0, 162, x1 - x0, 36, C_SBARLO, C_SBARHI);
    if (label) DrawTiny(x0 + (x1 - x0 - (int)strlen(label) * 4) / 2 + 1, 165, label, CL(R_GREY, 13));
}

void StatusDirty(void)
{
    st_floor = st_lives = st_health = st_ammo = st_keys = st_weapon = st_face = -1;
    st_score = -1;
}

void DrawStatusBar(void)
{
    FillRect(0, STATUSY, 320, 40, C_SBAR);
    FillRect(0, STATUSY, 320, 1, C_SBARHI);
    FillRect(0, 199, 320, 1, C_SBARLO);
    Section(4, 44, "FLOOR");
    Section(44, 104, "SCORE");
    Section(104, 132, "LIVES");
    Section(132, 164, 0);
    Section(164, 208, "HEALTH");
    Section(208, 240, "AMMO");
    Section(240, 252, 0);
    Section(252, 316, 0);
    StatusDirty();
    UpdateStatus();
}

void UpdateStatus(void)
{
    int f;
    if (st_floor != pl.level + 1) { st_floor = pl.level + 1; Number(16, 176, 2, (long)st_floor); statusdirty = 1; }
    if (st_score != pl.score) { st_score = pl.score; Number(48, 176, 6, pl.score); statusdirty = 1; }
    if (st_lives != pl.lives) { st_lives = pl.lives; Number(112, 176, 1, (long)pl.lives); statusdirty = 1; }
    if (st_health != pl.health) {
        st_health = pl.health;
        Number(168, 176, 3, (long)pl.health);
        BigDigit(193, 176, '%' - '0');
        statusdirty = 1;
    }
    if (st_ammo != pl.ammo) { st_ammo = pl.ammo; Number(216, 176, 2, (long)pl.ammo); statusdirty = 1; }
    if (st_keys != pl.keys) {
        st_keys = pl.keys;
        FillRect(242, 164, 8, 32, C_SBAR);
        if (pl.keys & 1) DrawKeyIcon(242, 164, 0);
        if (pl.keys & 2) DrawKeyIcon(242, 180, 1);
        statusdirty = 1;
    }
    if (st_weapon != pl.weapon) {
        st_weapon = pl.weapon;
        FillRect(256, 168, 48, 24, C_SBAR);
        DrawPic(256, 168, 48, 24, wpic[pl.weapon]);
        statusdirty = 1;
    }
    f = FaceIndex();
    if (st_face != f) {
        st_face = f;
        FillRect(136, 164, 24, 32, C_SBAR);
        DrawPic(136, 164, 24, 32, faceimg[f]);
        statusdirty = 1;
    }
}

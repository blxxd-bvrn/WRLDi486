/* GAME.C - game flow: level start, play loop, death, intermission, victory */
#include "WOLF.H"
#include <math.h>

int game_inprogress;
int menu_newgame;
int menu_difficulty = 1;

static long tot_time;
static int tot_kill, tot_secret, tot_treasure, tot_levels;

void QuitProgram(void);

void NewGameSetup(int diff)
{
    memset(&pl, 0, sizeof(pl));
    pl.difficulty = diff;
    pl.health = 100;
    pl.lives = 3;
    pl.ammo = 8;
    pl.weapon = pl.bestweapon = pl.chosen = WP_PISTOL;
    pl.nextextra = 40000L;
    pl.level = 0;
    if (auto_level > 0 && auto_level <= numlevels) pl.level = auto_level - 1;
    tot_time = 0;
    tot_kill = tot_secret = tot_treasure = tot_levels = 0;
}

void DrawPlayScreen(void)
{
    DrawBorder();
    DrawStatusBar();
}

void FizzleFade(byte color, int toview)
{
    unsigned long rnd = 1;
    int x, y, per = 0;
    word off;
    byte far *vga = (byte far *)MK_FP(0xA000, 0);
    do {
        y = (int)(rnd & 0xFF);
        x = (int)((rnd >> 8) & 0x1FF);
        if (rnd & 1) rnd = (rnd >> 1) ^ 0x12000L;
        else rnd >>= 1;
        if (x < VIEWW && y < VIEWH) {
            off = (word)(VIEWY + y) * 320u + VIEWX + x;
            if (toview) vga[off] = screen[off];
            else vga[off] = screen[off] = color;
        }
        if (++per >= 2200) { per = 0; WaitTics(1); }
    } while (rnd != 1);
    off = VIEWY * 320u + VIEWX;
    if (toview) vga[off] = screen[off];
    else vga[off] = screen[off] = color;
}

static void GetReady(void)
{
    int i, x0 = 72, y0 = 46, w = 176, h = 64;
    char buf[60];
    FadeOut(12);
    DrawPlayScreen();
    FillRect(VIEWX, VIEWY, VIEWW, VIEWH, C_BORDER);
    FillRect(x0, y0, w, h, C_MENUBOX);
    Bevel(x0, y0, w, h, C_MENUHI, C_MENULO);
    Bevel(x0 + 2, y0 + 2, w - 4, h - 4, C_MENULO, C_MENUHI);
    DrawGrad(x0 + 9, y0 + 9, "GET READY!", 2, 2, R_GOLD, C_BLACK);
    sprintf(buf, "Floor %d: %s", pl.level + 1, levelname);
    if (strlen(buf) > 21) buf[21] = 0;
    DrawTextSh(x0 + (w - TextW(buf)) / 2, y0 + 32, buf, C_MTEXT);
    FillRect(x0 + 12, y0 + 46, w - 24, 8, C_BLACK);
    Present();
    FadeIn(12);
    for (i = 0; i <= 20; i++) {
        FillRect(x0 + 13, y0 + 47, (w - 26) * i / 20, 6, CL(R_RED, 10));
        FillRect(x0 + 13, y0 + 47, (w - 26) * i / 20, 1, CL(R_RED, 14));
        PresentRows(y0 + 46, y0 + 54);
        WaitTics(3);
    }
    ClearKeys();
    RenderView();
    FizzleFade(0, 1);
}

static void Paused(void)
{
    FillRect(VIEWX + 100, VIEWY + 60, 104, 28, C_MENUBOX);
    Bevel(VIEWX + 100, VIEWY + 60, 104, 28, C_MENUHI, C_MENULO);
    DrawBig(VIEWX + 104, VIEWY + 66, "PAUSED", 2, 2, C_WHITE, C_BLACK);
    Present();
    StopSound();
    WaitKeyTimeout(-1);
    ClearKeys();
}

static int PlayLoop(void)
{
    int tics, i, k, r, lr = -1, lg = -1;
    levelexit = 0;
    ClearKeys();
    for (;;) {
        tics = GetTics();
        PlayerControl(tics);
        for (i = 0; i < tics; i++) {
            UpdateDoors(1);
            UpdatePushwall(1);
            ActorsTic();
            PlayerTic();
        }
        CheckPickups();
        pl.leveltics += tics;
        RenderView();
        UpdateStatus();
        if (redshift != lr || goldshift != lg) {
            lr = redshift; lg = goldshift;
            WaitVBL();
            SetTintPal(redshift, goldshift);
        }
        if (statusdirty) { Present(); statusdirty = 0; }
        else PresentRows(VIEWY, VIEWY + VIEWH);
        while ((k = GetKey()) != 0) {
            if (k == SC_ESC) {
                StopSound();
                r = MainMenu(1);
                if (r == MR_NEWGAME) return EX_ABORT;
                FadeOut(10);
                DrawPlayScreen();
                RenderView();
                Present();
                FadeIn(10);
                lr = lg = -1;
                ClearKeys();
                GetTics();
            } else if (k == SC_P) {
                Paused();
                DrawPlayScreen();
            }
        }
        if (levelexit) return EX_COMPLETE;
        if (pl.dead) return EX_DIED;
    }
}

static void DeathSequence(void)
{
    int target, diff, i, step;
    double a;
    a = atan2((double)(((long)pl.killery << 16) + HALFUNIT - pl.y),
              (double)(((long)pl.killerx << 16) + HALFUNIT - pl.x));
    target = (int)(a * ANGLES / (2.0 * 3.14159265)) & ANGMASK;
    SetTintPal(0, 0);
    for (i = 0; i < 80; i++) {
        diff = (target - pl.angle) & ANGMASK;
        if (diff > ANG180) diff -= ANGLES;
        if (diff == 0) break;
        step = diff > 0 ? 16 : -16;
        if (abs(diff) < 16) step = diff;
        pl.angle = (pl.angle + step) & ANGMASK;
        RenderView();
        UpdateStatus();
        Present();
        WaitTics(1);
    }
    RenderView();
    UpdateStatus();
    Present();
    FizzleFade(CL(R_BLOOD, 8), 0);
    WaitTics(70);
    FadeOut(16);
}

static void GameOver(void)
{
    FillRect(VIEWX, VIEWY, VIEWW, VIEWH, CL(R_BLOOD, 8));
    DrawGrad(CENTERX + VIEWX - 72, VIEWY + 56, "GAME OVER", 2, 3, R_GREY, C_BLACK);
    Present();
    FadeIn(12);
    WaitKeyTimeout(auto_mode ? 70 : 350);
    FadeOut(16);
}

static void BigRight(int y, char *s, byte c)
{
    DrawBig(304 - (int)strlen(s) * 16, y, s, 2, 2, c, C_BLACK);
}

static void TimeStr(char *buf, long secs)
{
    if (secs > 5999) secs = 5999;
    sprintf(buf, "%02ld:%02ld", secs / 60, secs % 60);
}

static void Portrait(int x, int y, int scale, int face)
{
    int i, j;
    byte c;
    FillRect(x - 4, y - 4, 24 * scale + 8, 32 * scale + 8, C_BLACK);
    Bevel(x - 4, y - 4, 24 * scale + 8, 32 * scale + 8, CL(R_TEAL, 9), C_DKTEAL);
    FillRect(x, y, 24 * scale, 32 * scale, CL(R_BLUE, 3));
    for (j = 0; j < 32; j++)
        for (i = 0; i < 24; i++) {
            c = faceimg[face][j * 24 + i];
            if (c != TRANSP) FillRect(x + i * scale, y + j * scale, scale, scale, c);
        }
}

static int Tally(int y, char *label, int value)
{
    int v, bonus = 0;
    char buf[20];
    DrawBig(16, y, label, 2, 2, C_WHITE, C_BLACK);
    v = 0;
    for (;;) {
        if (v > value) v = value;
        sprintf(buf, "%3d%%", v);
        FillRect(240, y, 80, 18, C_INTERBG);
        BigRight(y, buf, C_YELLOW);
        PresentRows(y, y + 18);
        PlaySound(SND_TALLY);
        WaitTics(2);
        if (v >= value) break;
        v += 5;
    }
    if (value >= 100) {
        bonus = 1;
        PlaySound(SND_BONUS);
        WaitTics(20);
    }
    WaitTics(20);
    return bonus;
}

static void Intermission(void)
{
    char buf[40];
    long secs, bonus = 0;
    int kr, sr, tr, n;
    secs = pl.leveltics / 70L;
    kr = pl.killtotal ? pl.killcount * 100 / pl.killtotal : 100;
    sr = pl.secrettotal ? pl.secretcount * 100 / pl.secrettotal : 100;
    tr = pl.treasuretotal ? pl.treasurecount * 100 / pl.treasuretotal : 100;
    tot_time += secs;
    tot_kill += kr; tot_secret += sr; tot_treasure += tr; tot_levels++;
    if (secs < levelpar) bonus = (long)(levelpar - secs) * 500L;
    FadeOut(16);
    SetTintPal(0, 0);
    SetPalScaled(0, 1);
    FillRect(0, 0, 320, 200, C_INTERBG);
    Portrait(16, 14, 3, pl.health > 50 ? 22 : FaceIndex());
    sprintf(buf, "FLOOR %d", pl.level + 1);
    DrawGrad(112, 18, buf, 2, 2, R_GREY, C_BLACK);
    DrawGrad(112, 40, "COMPLETED", 2, 2, R_GREY, C_BLACK);
    DrawBig(112, 70, "BONUS", 2, 2, C_WHITE, C_BLACK);
    DrawBig(112, 92, "TIME", 2, 2, C_WHITE, C_BLACK);
    TimeStr(buf, secs);
    BigRight(92, buf, C_YELLOW);
    DrawBig(112, 110, "PAR", 2, 2, C_WHITE, C_BLACK);
    TimeStr(buf, (long)levelpar);
    BigRight(110, buf, C_YELLOW);
    sprintf(buf, "%ld", bonus);
    BigRight(70, buf, C_YELLOW);
    Present();
    FadeIn(16);
    ClearKeys();
    WaitTics(30);
    n = Tally(134, "KILL RATIO", kr);
    n += Tally(154, "SECRET RATIO", sr);
    n += Tally(174, "TREASURE", tr);
    if (n) {
        bonus += 10000L * n;
        FillRect(196, 70, 124, 18, C_INTERBG);
        sprintf(buf, "%ld", bonus);
        BigRight(70, buf, C_YELLOW);
        PresentRows(70, 88);
    }
    GivePoints(bonus);
    WaitKeyTimeout(auto_mode ? 90 : 1050);
    FadeOut(16);
}

static void Victory(void)
{
    char buf[40];
    int n = tot_levels ? tot_levels : 1;
    FillRect(0, 0, 320, 200, C_INTERBG);
    Portrait(16, 20, 3, 22);
    DrawGrad(116, 20, "YOU WIN!", 3, 3, R_GOLD, C_BLACK);
    DrawBig(116, 62, "TOTAL TIME", 1, 2, C_WHITE, C_BLACK);
    TimeStr(buf, tot_time);
    DrawBig(232, 62, buf, 1, 2, C_YELLOW, C_BLACK);
    DrawBig(116, 90, "AVERAGES", 1, 2, C_WHITE, C_BLACK);
    sprintf(buf, "KILL     %3d%%", tot_kill / n);
    DrawBig(116, 110, buf, 1, 2, C_YELLOW, C_BLACK);
    sprintf(buf, "SECRET   %3d%%", tot_secret / n);
    DrawBig(116, 128, buf, 1, 2, C_YELLOW, C_BLACK);
    sprintf(buf, "TREASURE %3d%%", tot_treasure / n);
    DrawBig(116, 146, buf, 1, 2, C_YELLOW, C_BLACK);
    DrawTextC(176, "Agent W escaped Fort Eisenfels!", C_WHITE);
    DrawTextC(188, "The free world thanks you.", C_MTEXT);
    Present();
    FadeIn(20);
    PlaySound(SND_LIFE);
    WaitKeyTimeout(auto_mode ? 140 : 2100);
    FadeOut(16);
}

void GameLoop(void)
{
    int r;
    game_inprogress = 1;
    for (;;) {
        if (!LoadLevel(pl.level)) Fatal("cannot load level file");
        pl.oldscore = pl.score;
        pl.leveltics = 0;
        pl.dead = 0;
        pl.keys = 0;
        pl.atkframe = 0;
        redshift = goldshift = 0;
        GetReady();
        r = PlayLoop();
        StopSound();
        SetTintPal(0, 0);
        if (r == EX_ABORT) { menu_newgame = 1; break; }
        if (r == EX_COMPLETE) {
            WaitTics(20);
            Intermission();
            pl.level++;
            if (pl.level >= numlevels) {
                Victory();
                game_inprogress = 0;
                HighScores(pl.score, numlevels);
                break;
            }
        } else {
            DeathSequence();
            pl.lives--;
            if (pl.lives < 0) {
                game_inprogress = 0;
                GameOver();
                HighScores(pl.score, pl.level + 1);
                break;
            }
            pl.health = 100;
            pl.ammo = 8;
            pl.weapon = pl.bestweapon = pl.chosen = WP_PISTOL;
            pl.score = pl.oldscore;
            pl.dead = 0;
        }
    }
    game_inprogress = 0;
}

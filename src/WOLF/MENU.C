/* MENU.C - title screen, control panel menus, help, high scores */
#include "WOLF.H"

void QuitProgram(void);

char *diffnames[4] = {
    "I bruise like a peach.",
    "Wake me if it's loud.",
    "Combat boots on!",
    "Total, utter mayhem!"
};

typedef struct { char name[16]; long score; int floor; } score_t;
static score_t scores[7];
static int scoresloaded;

/* ------------------------------------------------------------------ */
void LoadConfig(void)
{
    FILE *f = fopen("WRLDCFG.DAT", "rb");
    if (!f) return;
    sound_on = fgetc(f) == 1;
    always_run = fgetc(f) == 1;
    fclose(f);
}

void SaveConfig(void)
{
    FILE *f;
    if (auto_mode) return;
    f = fopen("WRLDCFG.DAT", "wb");
    if (!f) return;
    fputc(sound_on ? 1 : 0, f);
    fputc(always_run ? 1 : 0, f);
    fclose(f);
}

static void LoadScores(void)
{
    static char *defn[7] = { "Agent W", "Major Mayhem", "Doc Ricochet", "Lt. Tumbleweed",
                             "Sir Lagalot", "The Janitor", "Pvt. Panic" };
    FILE *f;
    int i;
    if (scoresloaded) return;
    scoresloaded = 1;
    for (i = 0; i < 7; i++) {
        strcpy(scores[i].name, defn[i]);
        scores[i].score = 10000L - i * 1500L;
        scores[i].floor = 3 - i / 3;
    }
    f = fopen("WRLDHS.DAT", "rb");
    if (!f) return;
    fread(scores, sizeof(scores), 1, f);
    fclose(f);
    for (i = 0; i < 7; i++) scores[i].name[15] = 0;
}

static void SaveScores(void)
{
    FILE *f;
    if (auto_mode) return;
    f = fopen("WRLDHS.DAT", "wb");
    if (!f) return;
    fwrite(scores, sizeof(scores), 1, f);
    fclose(f);
}

/* ------------------------------------------------------------------ */
static void MenuBack(char *title)
{
    int y;
    FillRect(0, 0, 320, 200, C_MENUBG);
    FillRect(0, 8, 320, 26, C_BLACK);
    FillRect(0, 9, 320, 1, C_MENUHI);
    FillRect(0, 32, 320, 1, C_MENUHI);
    for (y = 11; y < 31; y += 4) FillRect(0, y, 320, 1, CL(R_BLOOD, 3));
    if (title) {
        int w = (int)strlen(title) * 16;
        FillRect((320 - w) / 2 - 8, 8, w + 16, 26, C_BLACK);
        DrawGrad((320 - w) / 2, 13, title, 2, 2, R_GREY, C_BLACK);
    }
}

static void Window(int x, int y, int w, int h)
{
    FillRect(x, y, w, h, C_MENUBOX);
    Bevel(x, y, w, h, C_MENULO, C_MENUHI);
    Bevel(x + 1, y + 1, w - 2, h - 2, C_MENULO, C_MENUHI);
}

static void Footer(char *s)
{
    Window(16, 178, 288, 16);
    DrawText((320 - TextW(s)) / 2, 182, s, C_MTEXT);
}

int Confirm(char *msg)
{
    int k, w, lines = 1, l, maxl = 0, cur = 0, y;
    char buf[64];
    char *p;
    for (p = msg; *p; p++) {
        if (*p == '\n') { lines++; cur = 0; }
        else if (++cur > maxl) maxl = cur;
    }
    w = maxl * 8 + 24;
    Window((320 - w) / 2, 80 - lines * 5, w, lines * 10 + 16);
    FillRect((320 - w) / 2 + 2, 82 - lines * 5, w - 4, lines * 10 + 12, C_MENUBOX);
    Bevel((320 - w) / 2, 80 - lines * 5, w, lines * 10 + 16, C_MENUHI, C_MENULO);
    y = 88 - lines * 5;
    p = msg;
    for (l = 0; l < lines; l++) {
        cur = 0;
        while (*p && *p != '\n' && cur < 63) buf[cur++] = *p++;
        buf[cur] = 0;
        if (*p == '\n') p++;
        DrawTextSh((320 - TextW(buf)) / 2, y, buf, C_MSEL);
        y += 10;
    }
    Present();
    ClearKeys();
    for (;;) {
        k = GetKey();
        if (k == SC_Y) { PlaySound(SND_MENUSEL); return 1; }
        if (k == SC_N || k == SC_ESC) { PlaySound(SND_MENUMOVE); return 0; }
        WaitTics(1);
    }
}

/* ------------------------------------------------------------------ */
static void DrawScores(int hilite)
{
    int i;
    char buf[20];
    MenuBack("HIGH SCORES");
    Window(24, 44, 272, 126);
    DrawTiny(48, 52, "NAME", C_YELLOW);
    DrawTiny(184, 52, "FLOOR", C_YELLOW);
    DrawTiny(246, 52, "SCORE", C_YELLOW);
    for (i = 0; i < 7; i++) {
        byte c = i == hilite ? C_YELLOW : C_MSEL;
        DrawTextSh(48, 64 + i * 15, scores[i].name, c);
        sprintf(buf, "%d", scores[i].floor);
        DrawTextSh(192, 64 + i * 15, buf, c);
        sprintf(buf, "%7ld", scores[i].score);
        DrawTextSh(224, 64 + i * 15, buf, c);
    }
}

void ShowScores(void)
{
    LoadScores();
    FadeOut(10);
    DrawScores(-1);
    Footer("Press any key");
    Present();
    FadeIn(10);
    WaitKeyTimeout(auto_mode ? 100 : -1);
    FadeOut(10);
}

void HighScores(long score, int floor)
{
    int i, pos = -1, len = 0, k, ch, blink = 0;
    LoadScores();
    for (i = 0; i < 7; i++) if (score > scores[i].score) { pos = i; break; }
    if (pos >= 0) {
        for (i = 6; i > pos; i--) scores[i] = scores[i - 1];
        scores[pos].name[0] = 0;
        scores[pos].score = score;
        scores[pos].floor = floor;
    }
    DrawScores(pos);
    if (pos >= 0) Footer("New high score! Type your name");
    else Footer("Press any key");
    Present();
    FadeIn(12);
    if (pos >= 0) {
        if (auto_mode) {
            strcpy(scores[pos].name, "Autopilot");
            DrawScores(pos);
            Footer("New high score!");
            Present();
            WaitTics(60);
        } else {
            ClearKeys();
            for (;;) {
                FillRect(46, 62 + pos * 15, 136, 12, C_MENUBOX);
                DrawTextSh(48, 64 + pos * 15, scores[pos].name, C_YELLOW);
                if ((blink++ >> 4) & 1) FillRect(48 + len * 8, 71 + pos * 15, 8, 2, C_YELLOW);
                Present();
                k = GetKey();
                if (k == SC_ENTER && len > 0) break;
                if (k == SC_BKSP && len > 0) scores[pos].name[--len] = 0;
                else if (k) {
                    ch = KeyAscii(k);
                    if (ch && len < 14) {
                        if (len && ch >= 'A' && ch <= 'Z') ch += 32;
                        scores[pos].name[len++] = (char)ch;
                        scores[pos].name[len] = 0;
                    }
                }
                WaitTics(1);
            }
        }
        SaveScores();
        DrawScores(pos);
        Footer("Press any key");
        Present();
    }
    WaitKeyTimeout(auto_mode ? 80 : -1);
    FadeOut(12);
}

/* ------------------------------------------------------------------ */
static void TitleDraw(void)
{
    int y, x;
    byte far *t;
    for (y = 0; y < 200; y++) FillRect(0, y, 320, 1, CL(R_BLOOD, y < 100 ? 1 + y / 25 : 5 - (y - 100) / 34));
    t = tex[T_GREY];
    for (y = 150; y < 200; y++)
        for (x = 0; x < 320; x++)
            screen[(word)y * 320u + x] = shade[shade[t[((x & 63) << 6) + ((y - 150) & 63)]]];
    FillRect(0, 148, 320, 2, C_BLACK);
    DrawSpriteFlat(SPR_GUARD + 4 + 0, -8, 72, 2);
    DrawSpriteFlat(SPR_OFFICER + 0, 200, 72, 2);
    DrawGrad(28, 16, "WRLDenstein", 3, 4, R_GOLD, C_BLACK);
    DrawGrad(112, 54, "3D", 6, 6, R_RED, CL(R_GOLD, 6));
    DrawTextC(110, "MISSION ONE:", C_YELLOW);
    DrawTextC(122, "BREAKOUT FROM FORT EISENFELS", C_WHITE);
}

void TitleScreen(void)
{
    int t = 0, k = 0;
    TitleDraw();
    Present();
    FadeIn(30);
    ClearKeys();
    while (t < (auto_mode ? 140 : 2100)) {
        k = GetKey();
        if (k) break;
        if ((t & 31) == 0) {
            FillRect(0, 190, 320, 10, C_BLACK);
            if (t & 32) DrawTextC(191, "Press any key", C_YELLOW);
            PresentRows(190, 200);
        }
        WaitTics(1);
        t++;
    }
    FadeOut(20);
}

/* ------------------------------------------------------------------ */
static int RunList(char *title, char **items, int n, int x, int y, int sel, int *enabled,
                   void (*extra)(int))
{
    int i, k, blink = 0, w = 0;
    for (i = 0; i < n; i++) if ((int)strlen(items[i]) > w) w = (int)strlen(items[i]);
    w = w * 8 + 52;
    for (;;) {
        MenuBack(title);
        Window(x - 32, y - 8, w, n * 13 + 12);
        for (i = 0; i < n; i++) {
            byte c = (enabled && !enabled[i]) ? C_MDIS : (i == sel ? C_MSEL : C_MTEXT);
            DrawTextSh(x, y + i * 13, items[i], c);
        }
        DrawGunCursor(x - 26, y + sel * 13 - 2, (blink >> 3) & 1);
        Footer("\030\031 Move   Enter Select   Esc Back");
        if (extra) extra(sel);
        Present();
        k = GetKey();
        if (k == SC_UP || k == SC_DOWN) {
            do {
                sel = (sel + (k == SC_UP ? n - 1 : 1)) % n;
            } while (enabled && !enabled[sel]);
            PlaySound(SND_MENUMOVE);
            blink = 0;
        } else if (k == SC_ENTER || k == SC_SPACE) {
            PlaySound(SND_MENUSEL);
            return sel;
        } else if (k == SC_ESC) {
            PlaySound(SND_MENUMOVE);
            return -1;
        }
        WaitTics(1);
        blink++;
    }
}

static int diffsel = 1;

static void DiffFace(int sel)
{
    static int fi[4] = { 22, 4, 10, 19 };
    int i, j;
    byte c;
    FillRect(250, 66, 52, 68, C_BLACK);
    Bevel(250, 66, 52, 68, C_MENULO, C_MENUHI);
    FillRect(252, 68, 48, 64, CL(R_BLUE, 3));
    for (j = 0; j < 32; j++)
        for (i = 0; i < 24; i++) {
            c = faceimg[fi[sel]][j * 24 + i];
            if (c != TRANSP) FillRect(252 + i * 2, 68 + j * 2, 2, 2, c);
        }
}

static int DifficultyMenu(void)
{
    int r;
    r = RunList("HOW TOUGH ARE YOU?", diffnames, 4, 52, 76, diffsel, 0, DiffFace);
    if (r >= 0) diffsel = r;
    return r;
}

static void SoundMenu(void)
{
    char *items[2];
    int r, sel = 0;
    for (;;) {
        items[0] = sound_on ? "PC Speaker: ON" : "PC Speaker: OFF";
        items[1] = "Test sound";
        r = RunList("SOUND", items, 2, 112, 80, sel, 0, 0);
        if (r < 0) break;
        sel = r;
        if (r == 0) { sound_on = !sound_on; if (!sound_on) StopSound(); }
        if (r == 1) PlaySound(SND_TREASURE);
    }
    SaveConfig();
}

static void ControlExtra(int sel)
{
    sel = sel;
    Window(16, 100, 288, 72);
    DrawText(24, 106, "Arrows  move / turn   Ctrl  fire", C_MTEXT);
    DrawText(24, 116, "Alt+\033\032 strafe        Shift run", C_MTEXT);
    DrawText(24, 126, "Space   open / use     1-4 weapon", C_MTEXT);
    DrawText(24, 136, "Esc     menu           P   pause", C_MTEXT);
    DrawText(24, 146, "F12     screenshot", C_MTEXT);
    DrawText(24, 158, "Shift inverts run when always-run.", C_MDIS);
}

static void ControlMenu(void)
{
    char *items[1];
    int r;
    for (;;) {
        items[0] = always_run ? "Always run: ON" : "Always run: OFF";
        r = RunList("CONTROL", items, 1, 108, 60, 0, 0, ControlExtra);
        if (r < 0) break;
        always_run = !always_run;
    }
    SaveConfig();
}

static char *helppages[3][12] = {
    { "THE STORY",
      "",
      "Agent W was caught snooping in",
      "the Iron Ministry and thrown",
      "into the dungeons of Fort",
      "Eisenfels.",
      "A guard got careless. Now Agent",
      "W has a knife, a pistol, eight",
      "bullets and a bad attitude.",
      "",
      "Fight your way up through the",
      "fort, floor by floor. Get out!" },
    { "PLAYING THE GAME",
      "",
      "Arrows walk and turn. Hold",
      "Shift to run, Alt to sidestep.",
      "Ctrl fires the current weapon.",
      "Space opens doors and uses",
      "switches.",
      "Gold and silver keys open the",
      "locked doors of their colour.",
      "Every floor has an elevator:",
      "press Space on its switch to",
      "ride up to the next floor." },
    { "SECRETS AND SCORING",
      "",
      "Some walls are not what they",
      "seem. Press Space on them!",
      "",
      "Cross 100, chalice 500,",
      "chest 1000, crown 5000 points.",
      "Every 40000 points: extra life.",
      "",
      "100% kills, secrets or treasure",
      "on a floor: 10000 bonus points.",
      "Beat the par time for more!" }
};
static void ReadThis(void)
{
    int page = 0, i, k;
    char buf[20];
    FadeOut(10);
    for (;;) {
        MenuBack("READ THIS!");
        Window(16, 42, 288, 132);
        DrawTextSh(28, 50, helppages[page][0], C_YELLOW);
        for (i = 1; i < 12; i++) DrawText(28, 56 + i * 9, helppages[page][i], C_MSEL);
        sprintf(buf, "pg %d of 3", page + 1);
        DrawText(220, 164, buf, C_MTEXT);
        Footer("\033\032 Turn page     Esc Back");
        Present();
        if (curpal[3 * C_WHITE] == 0) FadeIn(10);
        k = WaitKeyTimeout(auto_mode ? 50 : -1);
        if (auto_mode && !k) k = page < 2 ? SC_RIGHT : SC_ESC;
        if (k == SC_RIGHT || k == SC_DOWN || k == SC_PGDN || k == SC_ENTER || k == SC_SPACE) {
            if (page < 2) { page++; PlaySound(SND_MENUMOVE); }
            else if (k == SC_ENTER || k == SC_SPACE) break;
        } else if (k == SC_LEFT || k == SC_UP || k == SC_PGUP) {
            if (page > 0) { page--; PlaySound(SND_MENUMOVE); }
        } else if (k == SC_ESC) break;
    }
    FadeOut(10);
}

int MainMenu(int ingame)
{
    static char *items[7] = { "New Game", "Sound", "Control", "Read This!", "View Scores",
                              "Back to Game", "Quit" };
    int enabled[7] = { 1, 1, 1, 1, 1, 1, 1 };
    int sel, r, needfade = 1;
    enabled[5] = ingame;
    sel = ingame ? 5 : 0;
    FadeOut(10);
    for (;;) {
        if (needfade) {
            MenuBack("OPTIONS");
            Present();
            FadeIn(10);
            needfade = 0;
        }
        r = RunList("OPTIONS", items, 7, 112, 52, sel, enabled, 0);
        if (r < 0) {
            if (ingame) { FadeOut(10); return MR_BACK; }
            r = 6;
        }
        sel = r;
        switch (r) {
        case 0:
            if (ingame && !Confirm("You are in the middle of a game.\nAbandon it and start over? Y/N"))
                break;
            if (DifficultyMenu() >= 0) {
                menu_difficulty = diffsel;
                FadeOut(10);
                return MR_NEWGAME;
            }
            break;
        case 1: SoundMenu(); break;
        case 2: ControlMenu(); break;
        case 3: ReadThis(); needfade = 1; break;
        case 4: ShowScores(); needfade = 1; break;
        case 5: FadeOut(10); return MR_BACK;
        case 6:
            if (Confirm("Are you sure you want to quit? Y/N")) QuitProgram();
            break;
        }
    }
}

/* WOLF.C - WRLDenstein 3D main program
   usage: WOLF3D [/AUTO[=script]] [/NOSOUND] [/LEVEL=n] */
#include "WOLF.H"

unsigned _stklen = 16384;

void QuitProgram(void)
{
    FadeOut(16);
    SaveConfig();
    SysShutdown();
    printf("Thanks for playing WRLDenstein 3D!\n");
    exit(0);
}

static void Usage(void)
{
    printf("WRLDenstein 3D\n");
    printf("  /AUTO[=file]  run scripted demo (default AUTO.SCR), writes C:\\SHOTS\\Wnn.BMP\n");
    printf("  /NOSOUND      disable PC speaker\n");
    printf("  /LEVEL=n      start new games on floor n\n");
    exit(0);
}

int main(int argc, char *argv[])
{
    int i, r;
    void far *p;
    char *autofile = 0;

    for (i = 1; i < argc; i++) {
        strupr(argv[i]);
        if (!strncmp(argv[i] + 1, "AUTO", 4)) autofile = argv[i][5] == '=' ? argv[i] + 6 : "AUTO.SCR";
        else if (!strcmp(argv[i] + 1, "NOSOUND")) sound_on = 0;
        else if (!strncmp(argv[i] + 1, "LEVEL=", 6)) auto_level = atoi(argv[i] + 7);
        else if (argv[i][1] == '?' || argv[i][1] == 'H') Usage();
    }
    atexit(SysShutdown);
    printf("WRLDenstein 3D - generating graphics...\n");
    p = FarAlloc(64016L);
    screen = (byte far *)MK_FP(FP_SEG(p) + (FP_OFF(p) >> 4) + 1, 0);
    memset(screen, 0, 64000u);
    LoadConfig();
    if (autofile) {
        int snd = sound_on;
        AutoInit(autofile);
        sound_on = snd;
    }
    BuildPalette();
    InitRender();
    GenTextures();
    GenSprites();
    InitSounds();
    InitFont();
    if (!CountLevels()) Fatal("no level files found (LEVEL1.MAP)");
    if (auto_mode) printf("%d floors, %lu bytes of memory left\n", numlevels, farcoreleft());
    SysInit();
    SetMode13();
    SetPalScaled(0, 1);
    if (auto_mode) SeedRnd(4242);
    else SeedRnd((word)ticks ^ 0x5A5A);

    TitleScreen();
    for (;;) {
        r = MainMenu(0);
        if (r == MR_NEWGAME) {
            do {
                menu_newgame = 0;
                NewGameSetup(menu_difficulty);
                GameLoop();
            } while (menu_newgame);
        }
    }
}

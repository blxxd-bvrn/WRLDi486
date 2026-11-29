/* WOLF.H - WRLDenstein 3D shared declarations (Turbo C 2.01, large model) */
#ifndef WOLF_H
#define WOLF_H

#include <dos.h>
#include <alloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char byte;
typedef unsigned int word;
typedef long fixed;

#define FRACUNIT    65536L
#define HALFUNIT    32768L

/* ---------------- screen layout ---------------- */
#define SCRW        320
#define SCRH        200
#define VIEWX       8
#define VIEWY       4
#define VIEWW       304
#define VIEWH       152
#define CENTERX     152
#define CENTERY     76
#define STATUSY     160
#define HSCALE      190L       /* projection: pixels for one tile at distance 1 */

#define MAPSIZE     64

#define ANGLES      2048
#define ANGMASK     2047
#define ANG45       256
#define ANG90       512
#define ANG180      1024
#define ANG270      1536

/* ---------------- palette ---------------- */
#define R_GREY      0
#define R_RED       1
#define R_WOOD      2
#define R_SKIN      3
#define R_GOLD      4
#define R_GREEN     5
#define R_KHAKI     6
#define R_BLUE      7
#define R_TEAL      8
#define R_PURPLE    9
#define R_SLATE     10
#define R_BLOOD     11
#define R_STEEL     12
#define R_BRICK     13
#define R_ORANGE    14
#define R_MISC      15
#define CL(r,l)     ((byte)(((r)<<4)+(l)))

#define C_BLACK     0
#define C_WHITE     15
#define C_CEIL      3
#define C_FLOOR     7
#define C_BORDER    240
#define C_MENUBG    241
#define C_MENUBOX   242
#define C_MENUHI    243
#define C_MENULO    244
#define C_SBAR      245
#define C_SBARHI    246
#define C_SBARLO    247
#define C_MTEXT     248
#define C_MSEL      249
#define C_MDIS      250
#define C_YELLOW    251
#define C_INTERBG   252
#define C_DKTEAL    253
#define TRANSP      255

/* ---------------- scancodes ---------------- */
#define SC_ESC      0x01
#define SC_1        0x02
#define SC_2        0x03
#define SC_3        0x04
#define SC_4        0x05
#define SC_BKSP     0x0E
#define SC_TAB      0x0F
#define SC_Y        0x15
#define SC_P        0x19
#define SC_ENTER    0x1C
#define SC_CTRL     0x1D
#define SC_LSHIFT   0x2A
#define SC_N        0x31
#define SC_RSHIFT   0x36
#define SC_ALT      0x38
#define SC_SPACE    0x39
#define SC_F12      0x58
#define SC_UP       0x48
#define SC_DOWN     0x50
#define SC_LEFT     0x4B
#define SC_RIGHT    0x4D
#define SC_PGUP     0x49
#define SC_PGDN     0x51

/* ---------------- textures ---------------- */
#define T_GREY      1
#define T_GREYBAN   2
#define T_GREYPIC   3
#define T_BLUE      4
#define T_BLUECELL  5
#define T_BLUESKEL  6
#define T_WOOD      7
#define T_WOODCREST 8
#define T_WOODPIC   9
#define T_BRICK     10
#define T_BRICKWR   11
#define T_STEEL     12
#define T_ELEV      13
#define T_SWITCH    14
#define T_SWITCHON  15
#define T_MOSS      16
#define T_DOOR      17
#define T_DOORSIDE  18
#define T_LOCKDOOR  19
#define T_ELEVDOOR  20
#define NUMTEX      21

/* ---------------- sprites ---------------- */
#define EF_SHOOT1   12
#define EF_SHOOT2   13
#define EF_PAIN     14
#define EF_DIE1     15
#define EF_DIE2     16
#define EF_DIE3     17
#define EF_DEAD     18
#define NUMEFRAMES  19
#define SPR_GUARD   0
#define SPR_OFFICER 19
#define SPR_STAT    38
enum {
    S_BARREL, S_TABLE, S_LAMP, S_CHANDELIER, S_PLANT, S_PILLAR, S_BONES,
    S_FLAG, S_VASE, S_ARMOR, S_PUDDLE, S_BLOODBONES,
    S_FOOD, S_MEDKIT, S_CLIP, S_MGUN, S_CHAIN, S_CROSS, S_CHALICE, S_CHEST,
    S_CROWN, S_LIFE, S_GOLDKEY, S_SILVERKEY, NUMSTATSPR
};
#define SPR_WEAPON  (SPR_STAT + NUMSTATSPR)
#define NUMSPRITES  (SPR_WEAPON + 16)

typedef struct {
    byte x0, y0, w, h;
    byte far *data;          /* column major, w*h bytes */
} sprite_t;

/* ---------------- map ---------------- */
#define PWTILE      0x40
#define DOORBIT     0x80
#define FL_PUSH     1
#define FL_BLOCK    2

#define MAXDOORS    64
#define DR_CLOSED   0
#define DR_OPENING  1
#define DR_OPEN     2
#define DR_CLOSING  3
typedef struct {
    byte tx, ty;
    byte vertical;           /* 1: door plane runs north-south (pass east-west) */
    byte lock;               /* 0 none, 1 gold, 2 silver */
    byte action;
    byte tex;
    byte area1, area2;
    word pos;                /* 0 closed .. 0xFFFF open */
    int timer;
} door_t;

#define MAXSTATICS  250
typedef struct {
    byte tx, ty;
    byte type;               /* index into statinfo */
    byte active;
} static_t;

#define SF_BLOCK    1
#define SF_PICKUP   2
#define SF_TREASURE 4
typedef struct {
    char ch;
    byte sprite;
    byte flags;
    byte kind;
} statinfo_t;

enum {
    K_NONE, K_FOOD, K_MEDKIT, K_CLIP, K_CLIPDROP, K_MGUN, K_CHAIN, K_CROSS,
    K_CHALICE, K_CHEST, K_CROWN, K_LIFE, K_GOLDKEY, K_SILVERKEY
};

/* ---------------- actors ---------------- */
#define MAXACTORS   100
#define AT_GUARD    0
#define AT_OFFICER  1
enum { ST_STAND, ST_PATROL, ST_CHASE, ST_SHOOT1, ST_SHOOT2, ST_PAIN,
       ST_DIE1, ST_DIE2, ST_DIE3, ST_DEAD };
#define AF_SHOOTABLE 1
#define AF_ATTACK    2
#define AF_SEEN      4
#define NODIR       8
typedef struct {
    byte active, type, state;
    byte dir;
    fixed x, y;
    int tx, ty;
    fixed dist;
    int speed;
    int hp;
    int tic;
    int anim;
    int flags;
    int reaction;
    int burst;
} actor_t;

/* ---------------- player ---------------- */
#define WP_KNIFE    0
#define WP_PISTOL   1
#define WP_MGUN     2
#define WP_CHAIN    3
typedef struct {
    fixed x, y;
    int angle;
    int health, lives, ammo;
    long score, oldscore, nextextra;
    int weapon, bestweapon, chosen;
    int keys;                /* bit0 gold, bit1 silver */
    int level, difficulty;
    int atkframe, atkcount, atkheld;
    int facecount, faceframe, grin;
    int killcount, killtotal, secretcount, secrettotal;
    int treasurecount, treasuretotal;
    long leveltics;
    int running;
    int dead;
    int killerx, killery;
    int victory;
} player_t;

/* exit codes from PlayLoop */
#define EX_NONE     0
#define EX_COMPLETE 1
#define EX_DIED     2
#define EX_ABORT    3

/* menu results */
#define MR_NONE     0
#define MR_NEWGAME  1
#define MR_BACK     2
#define MR_QUIT     3

/* ---------------- sounds ---------------- */
enum { SND_PISTOL, SND_MGUN, SND_CHAIN, SND_KNIFE, SND_DOOROPEN, SND_DOORCLOSE,
       SND_PICKUP, SND_TREASURE, SND_HEALTH, SND_AMMO, SND_KEY, SND_LIFE,
       SND_GUARDSHOT, SND_ALERT, SND_PAIN, SND_DEATH, SND_PLAYERPAIN,
       SND_PLAYERDEATH, SND_PUSHWALL, SND_NOWAY, SND_MENUMOVE, SND_MENUSEL,
       SND_SWITCH, SND_TALLY, SND_BONUS, SND_WEAPON, NUMSOUNDS };

/* ================= SYS.C ================= */
extern byte far *screen;
extern volatile byte keydown[128];
extern volatile word ticks;
extern int sound_on;
extern int auto_mode;
extern int auto_level;
extern int always_run;
extern byte basepal[768];
extern byte curpal[768];
extern byte shade[256];

void SysInit(void);
void SysShutdown(void);
void Fatal(char *msg);
void far *FarAlloc(unsigned long n);
void SetMode13(void);
void WaitVBL(void);
void Present(void);
void PresentRows(int y0, int y1);
void SetPal(byte *p);
void SetPalScaled(int num, int den);
void FadeOut(int steps);
void FadeIn(int steps);
void SetTintPal(int red, int gold);
int  GetTics(void);
void WaitTics(int n);
int  GetKey(void);
void ClearKeys(void);
int  AnyKeyDown(void);
int  WaitKeyTimeout(int tics);
void PlaySound(int n);
void StopSound(void);
void InitSounds(void);
void SaveShot(void);
int  Rnd(void);
void SeedRnd(word s);
void AutoInit(char *fname);
int  KeyAscii(int sc);

/* ================= GFX.C ================= */
extern byte far *cv;
extern byte far *tex[NUMTEX];
extern sprite_t sprites[NUMSPRITES];
void BuildPalette(void);
void CClear(byte c);
void CPix(int x, int y, byte c);
byte CGet(int x, int y);
void CRect(int x0, int y0, int x1, int y1, byte c);
void CEllipse(int cx, int cy, int rx, int ry, byte c);
void CLine(int x0, int y0, int x1, int y1, byte c);
void CThick(int x0, int y0, int x1, int y1, int r, byte c);
void CQuad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, byte c);
void CShade(void);
void COutline(byte c);
void CNoise(int x0, int y0, int x1, int y1, int amt);
byte Lev(byte c, int d);
void CToSprite(int idx);
void GenTextures(void);

/* ================= SPR.C ================= */
extern byte far *faceimg[23];   /* 7 levels x 3 looks, dead, grin; 24x32 row major */
extern byte far *wpic[4];       /* 48x24 row major */
void GenSprites(void);

/* ================= DRAW.C ================= */
extern byte font8[1024];
extern int statusdirty;
void InitFont(void);
void FillRect(int x, int y, int w, int h, byte c);
void Bevel(int x, int y, int w, int h, byte hi, byte lo);
void DrawChar(int x, int y, int ch, byte c);
void DrawText(int x, int y, char *s, byte c);
void DrawTextSh(int x, int y, char *s, byte c);
void DrawTextC(int y, char *s, byte c);
int  TextW(char *s);
void DrawBig(int x, int y, char *s, int sx, int sy, byte c, byte sh);
void DrawBigC(int y, char *s, int sx, int sy, byte c, byte sh);
void DrawGrad(int x, int y, char *s, int sx, int sy, int ramp, byte outline);
void DrawTiny(int x, int y, char *s, byte c);
void DrawPic(int x, int y, int w, int h, byte far *p);
void DrawSpriteFlat(int idx, int x, int y, int scale);
void DrawBorder(void);
void DrawStatusBar(void);
void StatusDirty(void);
void UpdateStatus(void);
void DrawKeyIcon(int x, int y, int silver);
void DrawGunCursor(int x, int y, int frame);

/* ================= RENDER.C ================= */
extern fixed far *sintab;
extern fixed zbuf[VIEWW];
#define SINF(a) sintab[(a) & ANGMASK]
#define COSF(a) sintab[((a) + ANG90) & ANGMASK]
fixed FixMul(fixed a, fixed b);
void InitRender(void);
void RenderView(void);
int  ProjectPoint(fixed x, fixed y, fixed *depth, int *scrx);

/* ================= MAP.C ================= */
extern byte tilemap[MAPSIZE][MAPSIZE];
extern byte flagmap[MAPSIZE][MAPSIZE];
extern byte areamap[MAPSIZE][MAPSIZE];
extern byte actmap[MAPSIZE][MAPSIZE];
extern door_t doors[MAXDOORS];
extern int numdoors;
extern static_t statics[MAXSTATICS];
extern int numstatics;
extern statinfo_t statinfo[];
extern int pwactive, pwx, pwy, pwnx, pwny, pwdir;
extern word pwpos;
extern byte pwtex;
extern char levelname[40];
extern int levelpar;
extern int numlevels;
int  CountLevels(void);
int  LoadLevel(int n);
void UpdateDoors(int tics);
void UpdatePushwall(int tics);
void OperateDoor(int d);
int  PushWall(int tx, int ty, int dx, int dy);
int  SpawnStatic(int tx, int ty, int kind);
int  DoorBlocks(int tx, int ty);
int  TileSolid(int tx, int ty);
void ConnectAreas(byte *reach);
int  CheckLine(fixed x1, fixed y1, fixed x2, fixed y2);

/* ================= ACTOR.C ================= */
extern actor_t actors[MAXACTORS];
extern int numactors;
void SpawnActor(int type, int tx, int ty, int dir, int patrol);
void ActorsTic(void);
void DamageActor(actor_t *a, int dmg);
void MadeNoise(void);
int  ActorSprite(actor_t *a, int *mirror);

/* ================= PLAYER.C ================= */
extern player_t pl;
void PlayerControl(int tics);
void PlayerTic(void);
void PlayerDamage(int pts, actor_t *src);
void GivePoints(long n);
void CheckPickups(void);
void PlayerWarp(int tx, int ty, int ang);
void AutoGive(char *what, int n);
void WeaponSprite(int *spr);
int  FaceIndex(void);
extern int redshift, goldshift;
extern int levelexit, godmode;
void OpenDoorAI(int n);

/* ================= GAME.C ================= */
extern int game_inprogress;
extern int menu_newgame;
extern int menu_difficulty;
void NewGameSetup(int diff);
void GameLoop(void);
void DrawPlayScreen(void);
void FizzleFade(byte color, int toview);

/* ================= MENU.C ================= */
int  MainMenu(int ingame);
void TitleScreen(void);
void HighScores(long score, int floor);
void ShowScores(void);
int  Confirm(char *msg);
void LoadConfig(void);
void SaveConfig(void);
extern char *diffnames[4];

/* ================= WOLF.C ================= */
void QuitProgram(void);

#endif

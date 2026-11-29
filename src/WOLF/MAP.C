/* MAP.C - level loading, doors, pushwalls, statics, areas, line of sight */
#include "WOLF.H"

byte tilemap[MAPSIZE][MAPSIZE];
byte flagmap[MAPSIZE][MAPSIZE];
byte areamap[MAPSIZE][MAPSIZE];
byte actmap[MAPSIZE][MAPSIZE];
door_t doors[MAXDOORS];
int numdoors;
static_t statics[MAXSTATICS];
int numstatics;
int pwactive, pwx, pwy, pwnx, pwny, pwdir;
static int pwmoved;
word pwpos;
byte pwtex;
char levelname[40];
int levelpar;
int numlevels;
static int lastarea;

statinfo_t statinfo[] = {
    {'b', SPR_STAT + S_BARREL, SF_BLOCK, K_NONE},
    {'t', SPR_STAT + S_TABLE, SF_BLOCK, K_NONE},
    {'l', SPR_STAT + S_LAMP, 0, K_NONE},
    {'c', SPR_STAT + S_CHANDELIER, 0, K_NONE},
    {'f', SPR_STAT + S_PLANT, SF_BLOCK, K_NONE},
    {'i', SPR_STAT + S_PILLAR, SF_BLOCK, K_NONE},
    {'k', SPR_STAT + S_BONES, 0, K_NONE},
    {'n', SPR_STAT + S_FLAG, SF_BLOCK, K_NONE},
    {'v', SPR_STAT + S_VASE, SF_BLOCK, K_NONE},
    {'u', SPR_STAT + S_ARMOR, SF_BLOCK, K_NONE},
    {'w', SPR_STAT + S_PUDDLE, 0, K_NONE},
    {'j', SPR_STAT + S_BLOODBONES, 0, K_NONE},
    {'e', SPR_STAT + S_FOOD, SF_PICKUP, K_FOOD},
    {'m', SPR_STAT + S_MEDKIT, SF_PICKUP, K_MEDKIT},
    {'a', SPR_STAT + S_CLIP, SF_PICKUP, K_CLIP},
    {'r', SPR_STAT + S_MGUN, SF_PICKUP, K_MGUN},
    {'R', SPR_STAT + S_CHAIN, SF_PICKUP, K_CHAIN},
    {'x', SPR_STAT + S_CROSS, SF_PICKUP | SF_TREASURE, K_CROSS},
    {'q', SPR_STAT + S_CHALICE, SF_PICKUP | SF_TREASURE, K_CHALICE},
    {'o', SPR_STAT + S_CHEST, SF_PICKUP | SF_TREASURE, K_CHEST},
    {'^', SPR_STAT + S_CROWN, SF_PICKUP | SF_TREASURE, K_CROWN},
    {'&', SPR_STAT + S_LIFE, SF_PICKUP | SF_TREASURE, K_LIFE},
    {'y', SPR_STAT + S_GOLDKEY, SF_PICKUP, K_GOLDKEY},
    {'z', SPR_STAT + S_SILVERKEY, SF_PICKUP, K_SILVERKEY},
    {1, SPR_STAT + S_CLIP, SF_PICKUP, K_CLIPDROP},
    {0, 0, 0, 0}
};

static byte walltex[15] = { T_GREY, T_GREYBAN, T_GREYPIC, T_BLUE, T_BLUECELL, T_BLUESKEL,
    T_WOOD, T_WOODCREST, T_WOODPIC, T_BRICK, T_BRICKWR, T_STEEL, T_ELEV, T_SWITCH, T_MOSS };

int CountLevels(void)
{
    char name[20];
    FILE *f;
    int n;
    for (n = 0; n < 9; n++) {
        sprintf(name, "LEVEL%d.MAP", n + 1);
        f = fopen(name, "rt");
        if (!f) break;
        fclose(f);
    }
    numlevels = n;
    return n;
}

static int AddStatic(int tx, int ty, int type)
{
    int i;
    for (i = 0; i < numstatics; i++) if (!statics[i].active) break;
    if (i == numstatics) {
        if (numstatics >= MAXSTATICS) return -1;
        numstatics++;
    }
    statics[i].tx = (byte)tx;
    statics[i].ty = (byte)ty;
    statics[i].type = (byte)type;
    statics[i].active = 1;
    if (statinfo[type].flags & SF_BLOCK) flagmap[ty][tx] |= FL_BLOCK;
    return i;
}

int SpawnStatic(int tx, int ty, int kind)
{
    int t;
    for (t = 0; statinfo[t].ch; t++)
        if (statinfo[t].kind == kind && (kind != K_CLIP || statinfo[t].ch != 1)) {
            if (kind == K_CLIPDROP && statinfo[t].ch != 1) continue;
            return AddStatic(tx, ty, t);
        }
    return -1;
}

static int IsWall(int x, int y)
{
    byte t;
    if ((unsigned)x >= MAPSIZE || (unsigned)y >= MAPSIZE) return 1;
    t = tilemap[y][x];
    return t && t < PWTILE;
}

static int BestDir(int tx, int ty)
{
    static int ddx[4] = { 1, 0, -1, 0 }, ddy[4] = { 0, -1, 0, 1 };
    int d, n, best = 6, bestn = -1, x, y;
    for (d = 0; d < 4; d++) {
        x = tx; y = ty;
        for (n = 0; n < 12; n++) {
            x += ddx[d]; y += ddy[d];
            if (IsWall(x, y) || (tilemap[y][x] & DOORBIT)) break;
        }
        if (n > bestn) { bestn = n; best = d * 2; }
    }
    return best;
}

static void FloodAreas(void)
{
    word far *q;
    int x, y, head, tail, cx, cy, k, nx, ny, area = 0;
    static int ddx[4] = { 1, 0, -1, 0 }, ddy[4] = { 0, -1, 0, 1 };
    memset(areamap, 255, sizeof(areamap));
    q = (word far *)FarAlloc(8192L);
    for (y = 0; y < MAPSIZE; y++)
        for (x = 0; x < MAPSIZE; x++) {
            if (tilemap[y][x] || areamap[y][x] != 255) continue;
            if (area >= 250) area = 249;
            head = tail = 0;
            q[tail++] = (word)((y << 6) | x);
            areamap[y][x] = (byte)area;
            while (head < tail) {
                cx = q[head] & 63;
                cy = q[head] >> 6;
                head++;
                for (k = 0; k < 4; k++) {
                    nx = cx + ddx[k]; ny = cy + ddy[k];
                    if ((unsigned)nx >= MAPSIZE || (unsigned)ny >= MAPSIZE) continue;
                    if (tilemap[ny][nx] || areamap[ny][nx] != 255) continue;
                    areamap[ny][nx] = (byte)area;
                    if (tail < 4096) q[tail++] = (word)((ny << 6) | nx);
                }
            }
            area++;
        }
    farfree(q);
}

static void ParseTile(int x, int y, int ch)
{
    char *p;
    static char walls[] = "ABCDEFGHIJKLMNO";
    int i;
    if (ch == ' ') return;
    tilemap[y][x] = 0;
    p = strchr(walls, ch);
    if (p && ch) { tilemap[y][x] = walltex[(int)(p - walls)]; return; }
    switch (ch) {
    case '.': return;
    case '+': case 'Y': case 'Z': case 'Q':
        if (numdoors >= MAXDOORS) return;
        doors[numdoors].tx = (byte)x;
        doors[numdoors].ty = (byte)y;
        doors[numdoors].lock = (byte)(ch == 'Y' ? 1 : ch == 'Z' ? 2 : 0);
        doors[numdoors].tex = (byte)(ch == 'Q' ? T_ELEVDOOR : (ch == '+' ? T_DOOR : T_LOCKDOOR));
        doors[numdoors].action = DR_CLOSED;
        doors[numdoors].pos = 0;
        doors[numdoors].timer = 0;
        tilemap[y][x] = (byte)(DOORBIT | numdoors);
        numdoors++;
        return;
    case '*':
        tilemap[y][x] = T_GREY;
        flagmap[y][x] |= FL_PUSH;
        pl.secrettotal++;
        return;
    case 'X':
        pl.x = ((fixed)x << 16) + HALFUNIT;
        pl.y = ((fixed)y << 16) + HALFUNIT;
        return;
    case 'g': SpawnActor(AT_GUARD, x, y, 0, 0); return;
    case 'h': SpawnActor(AT_GUARD, x, y, 0, 1); return;
    case 's': SpawnActor(AT_OFFICER, x, y, 0, 0); return;
    case 'p': SpawnActor(AT_OFFICER, x, y, 0, 1); return;
    case '1': if (pl.difficulty >= 2) SpawnActor(AT_GUARD, x, y, 0, 0); return;
    case '2': if (pl.difficulty >= 2) SpawnActor(AT_OFFICER, x, y, 0, 0); return;
    case '3': if (pl.difficulty >= 1) SpawnActor(AT_GUARD, x, y, 0, 0); return;
    }
    for (i = 0; statinfo[i].ch; i++)
        if (statinfo[i].ch == ch) {
            AddStatic(x, y, i);
            if (statinfo[i].flags & SF_TREASURE) pl.treasuretotal++;
            return;
        }
}

int LoadLevel(int n)
{
    char name[20], line[100];
    FILE *f;
    int x, y, inmap = 0, k;
    door_t *d;
    sprintf(name, "LEVEL%d.MAP", n + 1);
    f = fopen(name, "rt");
    if (!f) return 0;
    memset(tilemap, T_GREY, sizeof(tilemap));
    memset(flagmap, 0, sizeof(flagmap));
    memset(actmap, 0, sizeof(actmap));
    numdoors = numstatics = numactors = 0;
    pwactive = 0; pwpos = 0;
    pl.killtotal = pl.secrettotal = pl.treasuretotal = 0;
    pl.killcount = pl.secretcount = pl.treasurecount = 0;
    pl.x = pl.y = 0x20000L + HALFUNIT;
    strcpy(levelname, "Unknown Floor");
    levelpar = 120;
    y = 0;
    while (fgets(line, 100, f)) {
        k = strlen(line);
        while (k > 0 && (line[k - 1] == '\n' || line[k - 1] == '\r')) line[--k] = 0;
        if (!inmap) {
            if (line[0] == ';') continue;
            if (!strncmp(line, "NAME ", 5)) { strncpy(levelname, line + 5, 39); levelname[39] = 0; }
            else if (!strncmp(line, "PAR ", 4)) levelpar = atoi(line + 4);
            else if (!strncmp(line, "MAP", 3)) inmap = 1;
            continue;
        }
        if (y >= MAPSIZE) break;
        for (x = 0; line[x] && x < MAPSIZE; x++) ParseTile(x, y, line[x]);
        y++;
    }
    fclose(f);
    for (k = 0; k < MAPSIZE; k++) {
        if (!tilemap[0][k]) tilemap[0][k] = T_GREY;
        if (!tilemap[MAPSIZE - 1][k]) tilemap[MAPSIZE - 1][k] = T_GREY;
        if (!tilemap[k][0]) tilemap[k][0] = T_GREY;
        if (!tilemap[k][MAPSIZE - 1]) tilemap[k][MAPSIZE - 1] = T_GREY;
    }
    /* pushwall textures from neighbouring walls */
    for (y = 1; y < MAPSIZE - 1; y++)
        for (x = 1; x < MAPSIZE - 1; x++) {
            if (!(flagmap[y][x] & FL_PUSH)) continue;
            if (IsWall(x - 1, y) && !(flagmap[y][x - 1] & FL_PUSH)) tilemap[y][x] = tilemap[y][x - 1];
            else if (IsWall(x + 1, y) && !(flagmap[y][x + 1] & FL_PUSH)) tilemap[y][x] = tilemap[y][x + 1];
            else if (IsWall(x, y - 1) && !(flagmap[y - 1][x] & FL_PUSH)) tilemap[y][x] = tilemap[y - 1][x];
            else if (IsWall(x, y + 1) && !(flagmap[y + 1][x] & FL_PUSH)) tilemap[y][x] = tilemap[y + 1][x];
            if (tilemap[y][x] == T_SWITCH) tilemap[y][x] = T_ELEV;
        }
    FloodAreas();
    for (k = 0, d = doors; k < numdoors; k++, d++) {
        d->vertical = (byte)(IsWall(d->tx, d->ty - 1) && IsWall(d->tx, d->ty + 1));
        if (d->vertical) { d->area1 = areamap[d->ty][d->tx - 1]; d->area2 = areamap[d->ty][d->tx + 1]; }
        else { d->area1 = areamap[d->ty - 1][d->tx]; d->area2 = areamap[d->ty + 1][d->tx]; }
    }
    for (k = 0; k < numactors; k++)
        actors[k].dir = (byte)BestDir(actors[k].tx, actors[k].ty);
    k = BestDir((int)(pl.x >> 16), (int)(pl.y >> 16));
    pl.angle = (ANGLES - k * ANG45) & ANGMASK;
    lastarea = areamap[(int)(pl.y >> 16)][(int)(pl.x >> 16)];
    return 1;
}

/* ------------------------------------------------------------------ */
static int PlayerInTile(int tx, int ty)
{
    fixed x0, x1, y0, y1;
    x0 = (fixed)tx << 16; x1 = x0 + 65536L;
    y0 = (fixed)ty << 16; y1 = y0 + 65536L;
    return pl.x + 0x5800L > x0 && pl.x - 0x5800L < x1 && pl.y + 0x5800L > y0 && pl.y - 0x5800L < y1;
}

static int DoorOccupied(door_t *d)
{
    if (actmap[d->ty][d->tx]) return 1;
    return PlayerInTile(d->tx, d->ty);
}

static void DoorSound(door_t *d, int snd)
{
    int dx = abs(d->tx - (int)(pl.x >> 16)), dy = abs(d->ty - (int)(pl.y >> 16));
    if (dx + dy < 12) PlaySound(snd);
}

void UpdateDoors(int tics)
{
    int i;
    word amt = (word)tics << 10;
    door_t *d;
    for (i = 0, d = doors; i < numdoors; i++, d++) {
        switch (d->action) {
        case DR_OPENING:
            if ((long)d->pos + amt >= 0xFFFFL) {
                d->pos = 0xFFFF;
                d->action = DR_OPEN;
                d->timer = 0;
            } else d->pos += amt;
            break;
        case DR_OPEN:
            d->timer += tics;
            if (d->timer >= 300) {
                if (!DoorOccupied(d)) {
                    d->action = DR_CLOSING;
                    DoorSound(d, SND_DOORCLOSE);
                } else d->timer = 260;
            }
            break;
        case DR_CLOSING:
            if (DoorOccupied(d)) { d->action = DR_OPENING; break; }
            if (d->pos <= amt) { d->pos = 0; d->action = DR_CLOSED; }
            else d->pos -= amt;
            break;
        }
    }
}

void OperateDoor(int n)
{
    door_t *d = &doors[n];
    if (d->lock && !(pl.keys & d->lock)) {
        PlaySound(SND_NOWAY);
        return;
    }
    if (d->action == DR_CLOSED || d->action == DR_CLOSING) {
        d->action = DR_OPENING;
        DoorSound(d, SND_DOOROPEN);
    } else if (!DoorOccupied(d)) {
        d->action = DR_CLOSING;
        DoorSound(d, SND_DOORCLOSE);
    }
}

void OpenDoorAI(int n)
{
    door_t *d = &doors[n];
    if (d->action == DR_CLOSED || d->action == DR_CLOSING) {
        d->action = DR_OPENING;
        DoorSound(d, SND_DOOROPEN);
    } else if (d->action == DR_OPEN) d->timer = 0;
}

int DoorBlocks(int tx, int ty)
{
    byte t = tilemap[ty][tx];
    if (!(t & DOORBIT)) return 0;
    return doors[t & 0x3F].action != DR_OPEN;
}

int TileSolid(int tx, int ty)
{
    byte t;
    if ((unsigned)tx >= MAPSIZE || (unsigned)ty >= MAPSIZE) return 1;
    t = tilemap[ty][tx];
    if (!t) return (flagmap[ty][tx] & FL_BLOCK) != 0;
    if (t & DOORBIT) return doors[t & 0x3F].action != DR_OPEN;
    return 1;
}

int PushWall(int tx, int ty, int dx, int dy)
{
    int nx = tx + dx, ny = ty + dy;
    if (pwactive) return 0;
    if (tilemap[ny][nx] || actmap[ny][nx] || (flagmap[ny][nx] & FL_BLOCK) || PlayerInTile(nx, ny)) {
        PlaySound(SND_NOWAY);
        return 0;
    }
    pwtex = tilemap[ty][tx];
    flagmap[ty][tx] &= ~FL_PUSH;
    tilemap[ty][tx] = PWTILE;
    tilemap[ny][nx] = PWTILE;
    pwx = tx; pwy = ty; pwnx = nx; pwny = ny;
    pwdir = dx > 0 ? 0 : dy > 0 ? 1 : dx < 0 ? 2 : 3;
    pwpos = 0;
    pwmoved = 0;
    pwactive = 1;
    pl.secretcount++;
    PlaySound(SND_PUSHWALL);
    return 1;
}

void UpdatePushwall(int tics)
{
    long np;
    int dx, dy, nx, ny, ox, oy;
    if (!pwactive) return;
    np = (long)pwpos + (long)tics * 512L;
    if (np >= 65536L) {
        np -= 65536L;
        dx = pwdir == 0 ? 1 : pwdir == 2 ? -1 : 0;
        dy = pwdir == 1 ? 1 : pwdir == 3 ? -1 : 0;
        ox = pwx; oy = pwy;
        tilemap[oy][ox] = 0;
        areamap[oy][ox] = areamap[oy - dy][ox - dx];
        pwx = pwnx; pwy = pwny;
        pwmoved++;
        nx = pwx + dx; ny = pwy + dy;
        if (pwmoved >= 2 || tilemap[ny][nx] || actmap[ny][nx] || (flagmap[ny][nx] & FL_BLOCK) ||
            PlayerInTile(nx, ny)) {
            tilemap[pwy][pwx] = pwtex;
            pwactive = 0;
            pwpos = 0;
            return;
        }
        pwnx = nx; pwny = ny;
        tilemap[ny][nx] = PWTILE;
        PlaySound(SND_PUSHWALL);
    }
    pwpos = (word)np;
}

void ConnectAreas(byte *reach)
{
    int i, changed, a;
    door_t *d;
    memset(reach, 0, 256);
    a = areamap[(int)(pl.y >> 16)][(int)(pl.x >> 16)];
    if (a == 255) a = lastarea;
    else lastarea = a;
    reach[a] = 1;
    do {
        changed = 0;
        for (i = 0, d = doors; i < numdoors; i++, d++) {
            if (d->action == DR_CLOSED) continue;
            if (reach[d->area1] != reach[d->area2]) {
                reach[d->area1] = reach[d->area2] = 1;
                changed = 1;
            }
        }
    } while (changed);
}

int CheckLine(fixed x1, fixed y1, fixed x2, fixed y2)
{
    fixed dx, dy, sx, sy, x, y;
    int n, i, tx, ty, ltx = -1, lty = -1;
    byte t;
    dx = x2 - x1;
    dy = y2 - y1;
    n = (int)((labs(dx) > labs(dy) ? labs(dx) : labs(dy)) >> 14) + 1;
    sx = dx / n;
    sy = dy / n;
    x = x1; y = y1;
    for (i = 1; i < n; i++) {
        x += sx; y += sy;
        tx = (int)(x >> 16); ty = (int)(y >> 16);
        if (tx == ltx && ty == lty) continue;
        ltx = tx; lty = ty;
        t = tilemap[ty][tx];
        if (!t) continue;
        if (t & DOORBIT) {
            if (doors[t & 0x3F].pos < 0x8000) return 0;
            continue;
        }
        return 0;
    }
    return 1;
}

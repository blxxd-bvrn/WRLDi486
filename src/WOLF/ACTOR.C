/* ACTOR.C - enemy behaviour: stand, patrol, chase, shoot, pain, death */
#include "WOLF.H"

actor_t actors[MAXACTORS];
int numactors;

static int dxs[9] = { 1, 1, 0, -1, -1, -1, 0, 1, 0 };
static int dys[9] = { 0, -1, -1, -1, 0, 1, 1, 1, 0 };
static int opposite[9] = { 4, 5, 6, 7, 0, 1, 2, 3, 8 };
static int ptx, pty;

void OpenDoorAI(int n);

void SpawnActor(int type, int tx, int ty, int dir, int patrol)
{
    actor_t *a;
    if (numactors >= MAXACTORS) return;
    a = &actors[numactors];
    memset(a, 0, sizeof(actor_t));
    a->active = 1;
    a->type = (byte)type;
    a->state = (byte)(patrol ? ST_PATROL : ST_STAND);
    a->x = ((fixed)tx << 16) + HALFUNIT;
    a->y = ((fixed)ty << 16) + HALFUNIT;
    a->tx = tx;
    a->ty = ty;
    a->dir = (byte)dir;
    a->dist = 0;
    a->speed = 512;
    a->hp = type == AT_OFFICER ? 100 : 25;
    a->flags = AF_SHOOTABLE;
    actmap[ty][tx] = (byte)(numactors + 1);
    numactors++;
    pl.killtotal++;
}

static int PlayerTile(int x, int y)
{
    return x == ptx && y == pty;
}

static int TryWalk(actor_t *a, int dir)
{
    int nx, ny, idx;
    byte t;
    if (dir >= NODIR) return 0;
    nx = a->tx + dxs[dir];
    ny = a->ty + dys[dir];
    if ((unsigned)nx >= MAPSIZE || (unsigned)ny >= MAPSIZE) return 0;
    if (actmap[ny][nx] || PlayerTile(nx, ny)) return 0;
    t = tilemap[ny][nx];
    idx = (int)(a - actors) + 1;
    if (t & DOORBIT) {
        if (doors[t & 0x3F].lock) return 0;
        actmap[a->ty][a->tx] = 0;
        actmap[ny][nx] = (byte)idx;
        a->tx = nx; a->ty = ny;
        a->dir = (byte)dir;
        if (doors[t & 0x3F].action != DR_OPEN) {
            OpenDoorAI(t & 0x3F);
            a->dist = -(fixed)((t & 0x3F) + 1);
        } else a->dist = 65536L;
        return 1;
    }
    if (t || (flagmap[ny][nx] & FL_BLOCK)) return 0;
    actmap[a->ty][a->tx] = 0;
    actmap[ny][nx] = (byte)idx;
    a->tx = nx; a->ty = ny;
    a->dir = (byte)dir;
    a->dist = 65536L;
    return 1;
}

static void SelectChaseDir(actor_t *a)
{
    int deltax, deltay, d1, d2, tmp, olddir, turnaround, tdir;
    olddir = a->dir;
    turnaround = opposite[olddir];
    deltax = ptx - a->tx;
    deltay = pty - a->ty;
    d1 = d2 = NODIR;
    if (deltax > 0) d1 = 0; else if (deltax < 0) d1 = 4;
    if (deltay > 0) d2 = 6; else if (deltay < 0) d2 = 2;
    if (abs(deltay) > abs(deltax)) { tmp = d1; d1 = d2; d2 = tmp; }
    if (d1 == turnaround) d1 = NODIR;
    if (d2 == turnaround) d2 = NODIR;
    a->dist = 0;
    if (d1 != NODIR && TryWalk(a, d1)) return;
    if (d2 != NODIR && TryWalk(a, d2)) return;
    if (olddir != NODIR && !(olddir & 1) && TryWalk(a, olddir)) return;
    if (Rnd() > 128) {
        for (tdir = 0; tdir <= 6; tdir += 2) if (tdir != turnaround && TryWalk(a, tdir)) return;
    } else {
        for (tdir = 6; tdir >= 0; tdir -= 2) if (tdir != turnaround && TryWalk(a, tdir)) return;
    }
    if (turnaround != NODIR && TryWalk(a, turnaround)) return;
    a->dist = 0;
}

static void SelectPatrolDir(actor_t *a)
{
    int d = a->dir & 6, l, r;
    a->dist = 0;
    if (TryWalk(a, d)) return;
    l = (d + 2) & 7; r = (d + 6) & 7;
    if (Rnd() & 1) { int t = l; l = r; r = t; }
    if (TryWalk(a, l)) return;
    if (TryWalk(a, r)) return;
    if (TryWalk(a, (d + 4) & 7)) return;
    a->dist = 0;
}

static int MoveActor(actor_t *a, fixed move)
{
    fixed nx, ny;
    nx = a->x + dxs[a->dir] * move;
    ny = a->y + dys[a->dir] * move;
    if (labs(nx - pl.x) < 0xE000L && labs(ny - pl.y) < 0xE000L &&
        labs(nx - pl.x) + labs(ny - pl.y) < labs(a->x - pl.x) + labs(a->y - pl.y))
        return 0;
    a->x = nx;
    a->y = ny;
    a->dist -= move;
    a->anim++;
    return 1;
}

static int Walk(actor_t *a, int chase)
{
    fixed move = a->speed;
    int d, guard = 0;
    while (move > 0 && guard++ < 4) {
        if (a->dist < 0) {
            d = (int)(-a->dist) - 1;
            OpenDoorAI(d);
            if (doors[d].action != DR_OPEN) return 0;
            a->dist = 65536L;
        }
        if (move < a->dist) return MoveActor(a, move);
        if (a->dist > 0) {
            fixed dd = a->dist;
            if (!MoveActor(a, dd)) return 0;
            move -= dd;
        }
        a->x = ((fixed)a->tx << 16) + HALFUNIT;
        a->y = ((fixed)a->ty << 16) + HALFUNIT;
        a->dist = 0;
        if (chase) SelectChaseDir(a); else SelectPatrolDir(a);
        if (a->dist == 0) return 0;
    }
    return 1;
}

static int FacingPlayer(actor_t *a)
{
    fixed dx = pl.x - a->x, dy = pl.y - a->y;
    if (a->dir >= NODIR) return 1;
    return (dxs[a->dir] * (dx >> 8) + dys[a->dir] * (dy >> 8)) > 0;
}

static int CheckSight(actor_t *a)
{
    fixed dx, dy;
    if (pl.dead) return 0;
    dx = labs(pl.x - a->x);
    dy = labs(pl.y - a->y);
    if (dx > 0x180000L || dy > 0x180000L) return 0;
    if (!(dx < 0x18000L && dy < 0x18000L) && !FacingPlayer(a)) return 0;
    return CheckLine(a->x, a->y, pl.x, pl.y);
}

static void FirstSight(actor_t *a)
{
    if (a->flags & AF_ATTACK) return;
    a->flags |= AF_ATTACK;
    if (a->state == ST_STAND || a->state == ST_PATROL) a->state = ST_CHASE;
    a->speed = a->type == AT_OFFICER ? 2048 : 1536;
    a->reaction = 8 + (Rnd() >> 3);
    PlaySound(SND_ALERT);
}

static void Fire(actor_t *a)
{
    int dist, hitchance, damage, sx, vis;
    fixed dep;
    PlaySound(SND_GUARDSHOT);
    if (pl.dead || !CheckLine(a->x, a->y, pl.x, pl.y)) return;
    dist = abs((int)(a->x >> 16) - ptx);
    if (abs((int)(a->y >> 16) - pty) > dist) dist = abs((int)(a->y >> 16) - pty);
    vis = ProjectPoint(a->x, a->y, &dep, &sx) && sx > -20 && sx < VIEWW + 20;
    if (pl.running) hitchance = vis ? 160 - dist * 16 : 160 - dist * 8;
    else hitchance = vis ? 256 - dist * 16 : 256 - dist * 8;
    if (Rnd() < hitchance) {
        if (dist < 2) damage = Rnd() >> 2;
        else if (dist < 4) damage = Rnd() >> 3;
        else damage = Rnd() >> 4;
        PlayerDamage(damage, a);
    }
}

static void Kill(actor_t *a)
{
    int idx = (int)(a - actors) + 1, tx, ty;
    a->state = ST_DIE1;
    a->tic = 8;
    a->flags &= ~AF_SHOOTABLE;
    if (actmap[a->ty][a->tx] == idx) actmap[a->ty][a->tx] = 0;
    GivePoints(a->type == AT_OFFICER ? 500L : 100L);
    pl.killcount++;
    PlaySound(SND_DEATH);
    tx = (int)(a->x >> 16);
    ty = (int)(a->y >> 16);
    if (a->type == AT_OFFICER && pl.bestweapon < WP_MGUN) SpawnStatic(tx, ty, K_MGUN);
    else SpawnStatic(tx, ty, K_CLIPDROP);
}

void DamageActor(actor_t *a, int dmg)
{
    if (!(a->flags & AF_SHOOTABLE)) return;
    if (!(a->flags & AF_ATTACK)) dmg <<= 1;
    a->hp -= dmg;
    if (a->hp <= 0) { Kill(a); return; }
    if (!(a->flags & AF_ATTACK)) FirstSight(a);
    a->state = ST_PAIN;
    a->tic = 10;
    PlaySound(SND_PAIN);
}

static void T_Chase(actor_t *a)
{
    int dist, dx, dy;
    if (a->reaction > 0) a->reaction--;
    else if (!pl.dead && a->dist >= 0 && CheckLine(a->x, a->y, pl.x, pl.y)) {
        dx = abs((int)(a->x >> 16) - ptx);
        dy = abs((int)(a->y >> 16) - pty);
        dist = dx > dy ? dx : dy;
        if (dist == 0 || (dist == 1 && a->dist < 0x4000L) || (long)Rnd() * dist < 16L) {
            a->state = ST_SHOOT1;
            a->tic = a->type == AT_OFFICER ? 14 : 20;
            a->burst = a->type == AT_OFFICER ? 3 : 1;
            return;
        }
    }
    if (!pl.dead) Walk(a, 1);
}

void ActorsTic(void)
{
    int i;
    actor_t *a;
    ptx = (int)(pl.x >> 16);
    pty = (int)(pl.y >> 16);
    for (i = 0, a = actors; i < numactors; i++, a++) {
        if (!a->active) continue;
        switch (a->state) {
        case ST_STAND:
            if (CheckSight(a)) FirstSight(a);
            break;
        case ST_PATROL:
            if (CheckSight(a)) { FirstSight(a); break; }
            Walk(a, 0);
            break;
        case ST_CHASE:
            T_Chase(a);
            break;
        case ST_SHOOT1:
            if (--a->tic <= 0) {
                a->state = ST_SHOOT2;
                a->tic = 10;
                Fire(a);
            }
            break;
        case ST_SHOOT2:
            if (--a->tic <= 0) {
                if (--a->burst > 0 && !pl.dead) { a->state = ST_SHOOT1; a->tic = 5; }
                else { a->state = ST_CHASE; a->reaction = 6; }
            }
            break;
        case ST_PAIN:
            if (--a->tic <= 0) a->state = ST_CHASE;
            break;
        case ST_DIE1:
        case ST_DIE2:
        case ST_DIE3:
            if (--a->tic <= 0) { a->state++; a->tic = 8; }
            break;
        }
    }
}

void MadeNoise(void)
{
    byte reach[256];
    int i, ar;
    actor_t *a;
    ConnectAreas(reach);
    for (i = 0, a = actors; i < numactors; i++, a++) {
        if (!a->active || !(a->flags & AF_SHOOTABLE) || (a->flags & AF_ATTACK)) continue;
        ar = areamap[(int)(a->y >> 16)][(int)(a->x >> 16)];
        if (ar != 255 && reach[ar]) FirstSight(a);
    }
}

static int Dir8(fixed dx, fixed dy)
{
    fixed ax = labs(dx) >> 4, ay = labs(dy) >> 4;
    if (ay * 256 < ax * 106) return dx > 0 ? 0 : 4;
    if (ax * 256 < ay * 106) return dy < 0 ? 2 : 6;
    if (dx > 0) return dy < 0 ? 1 : 7;
    return dy < 0 ? 3 : 5;
}

int ActorSprite(actor_t *a, int *mirror)
{
    int base, rel, view, f;
    base = a->type == AT_OFFICER ? SPR_OFFICER : SPR_GUARD;
    *mirror = 0;
    switch (a->state) {
    case ST_SHOOT1: return base + EF_SHOOT1;
    case ST_SHOOT2: return base + EF_SHOOT2;
    case ST_PAIN: return base + EF_PAIN;
    case ST_DIE1: return base + EF_DIE1;
    case ST_DIE2: return base + EF_DIE2;
    case ST_DIE3: return base + EF_DIE3;
    case ST_DEAD: return base + EF_DEAD;
    }
    if (a->dir >= NODIR) rel = 0;
    else rel = (Dir8(pl.x - a->x, pl.y - a->y) - a->dir) & 7;
    if (rel == 0 || rel == 1 || rel == 7) view = 0;
    else if (rel == 2) { view = 1; *mirror = 1; }
    else if (rel == 6) view = 1;
    else view = 2;
    f = 0;
    if (a->state != ST_STAND && a->dist != 0)
        f = (a->anim / (a->state == ST_PATROL ? 16 : 9)) & 3;
    if (a->state == ST_STAND) f = 0;
    return base + view * 4 + f;
}

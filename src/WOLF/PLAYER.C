/* PLAYER.C - player movement, use, weapons, pickups, damage, face */
#include "WOLF.H"

player_t pl;
int redshift, goldshift;
int levelexit;
int godmode;
static int damagecount, bonuscount;
static int useheld;

#define PLAYERSIZE  0x5800L
#define WALKSPEED   3700L
#define RUNSPEED    7000L
#define SHOOTDELTA  30

static int TryMove(fixed x, fixed y)
{
    int xl, xh, yl, yh, tx, ty, i;
    actor_t *a;
    xl = (int)((x - PLAYERSIZE) >> 16);
    xh = (int)((x + PLAYERSIZE) >> 16);
    yl = (int)((y - PLAYERSIZE) >> 16);
    yh = (int)((y + PLAYERSIZE) >> 16);
    for (ty = yl; ty <= yh; ty++)
        for (tx = xl; tx <= xh; tx++)
            if (TileSolid(tx, ty)) return 0;
    for (i = 0, a = actors; i < numactors; i++, a++) {
        if (!a->active || !(a->flags & AF_SHOOTABLE)) continue;
        if (labs(a->x - x) < 0xB000L && labs(a->y - y) < 0xB000L &&
            labs(a->x - x) + labs(a->y - y) < labs(a->x - pl.x) + labs(a->y - pl.y))
            return 0;
    }
    return 1;
}

static void ClipMove(fixed dx, fixed dy)
{
    if (TryMove(pl.x + dx, pl.y + dy)) { pl.x += dx; pl.y += dy; return; }
    if (dx && TryMove(pl.x + dx, pl.y)) { pl.x += dx; return; }
    if (dy && TryMove(pl.x, pl.y + dy)) pl.y += dy;
}

static void DoUse(void)
{
    static int udx[4] = { 1, 0, -1, 0 }, udy[4] = { 0, 1, 0, -1 };
    int q, tx, ty;
    byte t;
    q = ((pl.angle + ANG45) & ANGMASK) >> 9;
    tx = (int)(pl.x >> 16) + udx[q];
    ty = (int)(pl.y >> 16) + udy[q];
    t = tilemap[ty][tx];
    if (flagmap[ty][tx] & FL_PUSH) { PushWall(tx, ty, udx[q], udy[q]); return; }
    if (t & DOORBIT) { OperateDoor(t & 0x3F); return; }
    if (t == T_SWITCH) {
        tilemap[ty][tx] = T_SWITCHON;
        PlaySound(SND_SWITCH);
        levelexit = 1;
        return;
    }
    if (t) PlaySound(SND_NOWAY);
}

void PlayerControl(int tics)
{
    int run, strafe, turn = 0, fwd = 0, side = 0, i, w;
    fixed spd, mx, my;
    if (pl.dead) return;
    run = keydown[SC_LSHIFT] || keydown[SC_RSHIFT];
    if (always_run) run = !run;
    strafe = keydown[SC_ALT];
    if (keydown[SC_LEFT]) { if (strafe) side--; else turn--; }
    if (keydown[SC_RIGHT]) { if (strafe) side++; else turn++; }
    if (keydown[SC_UP]) fwd++;
    if (keydown[SC_DOWN]) fwd--;
    pl.angle = (pl.angle + turn * (run ? 18 : 10) * tics) & ANGMASK;
    spd = run ? RUNSPEED : WALKSPEED;
    pl.running = run && (fwd || side);
    if (fwd || side) {
        mx = FixMul(COSF(pl.angle), fwd * spd) + FixMul(COSF(pl.angle + ANG90), side * spd * 3 / 4);
        my = FixMul(SINF(pl.angle), fwd * spd) + FixMul(SINF(pl.angle + ANG90), side * spd * 3 / 4);
        for (i = 0; i < tics; i++) ClipMove(mx, my);
    }
    if (keydown[SC_SPACE]) {
        if (!useheld) { useheld = 1; DoUse(); }
    } else useheld = 0;
    if (!pl.atkframe) {
        for (w = 0; w < 4; w++)
            if (keydown[SC_1 + w] && w <= pl.bestweapon && (w == WP_KNIFE || pl.ammo > 0) && pl.weapon != w) {
                pl.weapon = pl.chosen = w;
            }
    }
}

/* ------------------------------------------------------------------ */
static actor_t *AimTarget(fixed maxdist)
{
    actor_t *a, *best = 0;
    fixed bestd = 0x7FFFFFFFL, dep;
    int i, sx;
    for (i = 0, a = actors; i < numactors; i++, a++) {
        if (!a->active || !(a->flags & AF_SHOOTABLE)) continue;
        if (!ProjectPoint(a->x, a->y, &dep, &sx)) continue;
        if (abs(sx - CENTERX) >= SHOOTDELTA) continue;
        if (dep >= bestd || dep > maxdist) continue;
        if (!CheckLine(pl.x, pl.y, a->x, a->y)) continue;
        best = a;
        bestd = dep;
    }
    return best;
}

static void GunAttack(void)
{
    actor_t *a;
    int dist, dx, dy, dmg;
    if (pl.ammo <= 0) return;
    pl.ammo--;
    PlaySound(pl.weapon == WP_PISTOL ? SND_PISTOL : pl.weapon == WP_MGUN ? SND_MGUN : SND_CHAIN);
    MadeNoise();
    a = AimTarget(0x7FFFFFFFL);
    if (!a) return;
    dx = abs((int)(a->x >> 16) - (int)(pl.x >> 16));
    dy = abs((int)(a->y >> 16) - (int)(pl.y >> 16));
    dist = dx > dy ? dx : dy;
    if (dist < 2) dmg = Rnd() / 4;
    else if (dist < 4) dmg = Rnd() / 6;
    else {
        if (Rnd() / 12 < dist) return;
        dmg = Rnd() / 6;
    }
    DamageActor(a, dmg);
}

static void KnifeAttack(void)
{
    actor_t *a;
    PlaySound(SND_KNIFE);
    a = AimTarget(0x18000L);
    if (a) DamageActor(a, Rnd() >> 4);
}

static void EndAttack(void)
{
    pl.atkframe = 0;
    if (pl.ammo == 0 && pl.weapon != WP_KNIFE) pl.weapon = WP_KNIFE;
}

void PlayerTic(void)
{
    int fire = keydown[SC_CTRL] && !pl.dead;
    if (!fire) pl.atkheld = 0;
    if (pl.grin > 0) pl.grin--;
    if (damagecount > 0) damagecount--;
    if (bonuscount > 0) bonuscount--;
    redshift = damagecount > 0 ? (damagecount + 9) / 10 : 0;
    if (redshift > 8) redshift = 8;
    pl.facecount++;
    if (pl.facecount > Rnd()) {
        pl.facecount = 0;
        pl.faceframe = Rnd() >> 6;
        if (pl.faceframe == 3) pl.faceframe = 1;
    }
    if (!pl.atkframe) {
        if (fire && !pl.atkheld) {
            pl.atkheld = 1;
            if (pl.weapon != WP_KNIFE && pl.ammo == 0) pl.weapon = WP_KNIFE;
            pl.atkframe = 1;
            pl.atkcount = pl.weapon == WP_CHAIN ? 4 : 6;
            if (pl.weapon != WP_KNIFE) GunAttack();
        }
        return;
    }
    if (--pl.atkcount > 0) return;
    switch (pl.weapon) {
    case WP_KNIFE:
        if (pl.atkframe == 1) { pl.atkframe = 2; pl.atkcount = 6; KnifeAttack(); }
        else if (pl.atkframe == 2) { pl.atkframe = 3; pl.atkcount = 6; }
        else EndAttack();
        break;
    case WP_PISTOL:
        if (pl.atkframe == 1) { pl.atkframe = 2; pl.atkcount = 6; }
        else if (pl.atkframe == 2) { pl.atkframe = 3; pl.atkcount = 6; }
        else EndAttack();
        break;
    case WP_MGUN:
        if (pl.atkframe == 1) { pl.atkframe = 2; pl.atkcount = 6; }
        else if (pl.atkframe == 2) {
            if (fire && pl.ammo > 0) { pl.atkframe = 1; pl.atkcount = 6; GunAttack(); }
            else { pl.atkframe = 3; pl.atkcount = 6; }
        } else EndAttack();
        break;
    case WP_CHAIN:
        if (pl.atkframe == 1) {
            pl.atkframe = 2; pl.atkcount = 4;
            if (pl.ammo > 0) GunAttack();
        } else if (pl.atkframe == 2) {
            if (fire && pl.ammo > 0) { pl.atkframe = 1; pl.atkcount = 4; GunAttack(); }
            else { pl.atkframe = 3; pl.atkcount = 6; }
        } else EndAttack();
        break;
    }
}

void WeaponSprite(int *spr)
{
    if (pl.dead) { *spr = -1; return; }
    *spr = SPR_WEAPON + pl.weapon * 4 + pl.atkframe;
}

int FaceIndex(void)
{
    int l;
    if (pl.health <= 0) return 21;
    if (pl.grin > 0) return 22;
    l = (100 - pl.health) / 16;
    if (l < 0) l = 0;
    if (l > 6) l = 6;
    return l * 3 + pl.faceframe;
}

void PlayerDamage(int pts, actor_t *src)
{
    if (pl.dead || pts <= 0) return;
    if (pl.difficulty == 0) pts >>= 2;
    if (godmode) pts = 0;
    if (pts <= 0) pts = 1;
    if (godmode) return;
    pl.health -= pts;
    damagecount += pts;
    if (damagecount > 80) damagecount = 80;
    if (pl.health <= 0) {
        pl.health = 0;
        pl.dead = 1;
        if (src) { pl.killerx = (int)(src->x >> 16); pl.killery = (int)(src->y >> 16); }
        else { pl.killerx = (int)(pl.x >> 16); pl.killery = (int)(pl.y >> 16); }
        PlaySound(SND_PLAYERDEATH);
    } else PlaySound(SND_PLAYERPAIN);
}

void GivePoints(long n)
{
    pl.score += n;
    while (pl.score >= pl.nextextra) {
        pl.nextextra += 40000L;
        if (pl.lives < 9) pl.lives++;
        PlaySound(SND_LIFE);
    }
}

static void GiveAmmo(int n)
{
    if (pl.ammo == 0 && pl.weapon == WP_KNIFE && pl.chosen > WP_KNIFE && !pl.atkframe)
        pl.weapon = pl.chosen;
    pl.ammo += n;
    if (pl.ammo > 99) pl.ammo = 99;
}

static void GiveWeapon(int w)
{
    GiveAmmo(6);
    if (w > pl.bestweapon) pl.bestweapon = w;
    if (!pl.atkframe) pl.weapon = w;
    pl.chosen = w;
}

void CheckPickups(void)
{
    int i, tx, ty, kind, ok;
    static_t *st;
    tx = (int)(pl.x >> 16);
    ty = (int)(pl.y >> 16);
    for (i = 0, st = statics; i < numstatics; i++, st++) {
        if (!st->active || st->tx != tx || st->ty != ty) continue;
        if (!(statinfo[st->type].flags & SF_PICKUP)) continue;
        kind = statinfo[st->type].kind;
        ok = 1;
        switch (kind) {
        case K_FOOD:
            if (pl.health >= 100) { ok = 0; break; }
            pl.health += 10; PlaySound(SND_HEALTH); break;
        case K_MEDKIT:
            if (pl.health >= 100) { ok = 0; break; }
            pl.health += 25; PlaySound(SND_HEALTH); break;
        case K_CLIP:
            if (pl.ammo >= 99) { ok = 0; break; }
            GiveAmmo(8); PlaySound(SND_AMMO); break;
        case K_CLIPDROP:
            if (pl.ammo >= 99) { ok = 0; break; }
            GiveAmmo(4); PlaySound(SND_AMMO); break;
        case K_MGUN: GiveWeapon(WP_MGUN); PlaySound(SND_WEAPON); break;
        case K_CHAIN: GiveWeapon(WP_CHAIN); PlaySound(SND_WEAPON); pl.grin = 120; break;
        case K_CROSS: GivePoints(100L); PlaySound(SND_TREASURE); pl.treasurecount++; break;
        case K_CHALICE: GivePoints(500L); PlaySound(SND_TREASURE); pl.treasurecount++; break;
        case K_CHEST: GivePoints(1000L); PlaySound(SND_TREASURE); pl.treasurecount++; break;
        case K_CROWN: GivePoints(5000L); PlaySound(SND_TREASURE); pl.treasurecount++; break;
        case K_LIFE:
            pl.health = 100; GiveAmmo(25);
            if (pl.lives < 9) pl.lives++;
            pl.treasurecount++;
            PlaySound(SND_LIFE); break;
        case K_GOLDKEY: pl.keys |= 1; PlaySound(SND_KEY); break;
        case K_SILVERKEY: pl.keys |= 2; PlaySound(SND_KEY); break;
        }
        if (pl.health > 100) pl.health = 100;
        if (ok) {
            st->active = 0;
            bonuscount = 6;
        }
    }
    goldshift = bonuscount > 0 ? (bonuscount + 1) / 2 : 0;
}

void PlayerWarp(int tx, int ty, int ang)
{
    pl.x = ((fixed)tx << 16) + HALFUNIT;
    pl.y = ((fixed)ty << 16) + HALFUNIT;
    pl.angle = (int)(((long)ang * ANGLES / 360L) & ANGMASK);
}

void AutoGive(char *what, int n)
{
    if (!strcmp(what, "GOLD")) pl.keys |= 1;
    else if (!strcmp(what, "SILVER")) pl.keys |= 2;
    else if (!strcmp(what, "MG")) GiveWeapon(WP_MGUN);
    else if (!strcmp(what, "CHAIN")) GiveWeapon(WP_CHAIN);
    else if (!strcmp(what, "AMMO")) GiveAmmo(n);
    else if (!strcmp(what, "HEALTH")) pl.health = n;
    else if (!strcmp(what, "GOD")) godmode = n;
    else if (!strcmp(what, "LIVES")) pl.lives = n;
    else if (!strcmp(what, "SCORE")) GivePoints((long)n);
    else if (!strcmp(what, "EXIT")) levelexit = 1;
}

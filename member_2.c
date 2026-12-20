#include <stdio.h>
#include <string.h>
#include <math.h>
#define MAXP 100
#define MAXT 50
#define MAXE 64

typedef enum { ARROW, CANNON, FROST } TowerType;
typedef enum { RUNNER, SOLDIER, TANK } EnemyType;
typedef enum { T_FIRST, T_STRONG, T_NEAREST } TargetMode;
typedef union { float splash; float slow; } Effect;
typedef struct { int x, y; } Pt;
typedef struct { TowerType type; int x, y, level; float range; int damage, reload, cooldown, invested;
                 TargetMode mode; Effect fx; } Tower;
typedef struct { EnemyType type; float hp, maxhp, speed, pos, slowF; int reward, dmg, alive, slowTimer; } Enemy;
typedef struct { Pt path[MAXP]; int pathLen; Tower towers[MAXT]; int nT; Enemy enemies[MAXE]; int nE;
                 EnemyType queue[MAXE]; int qn, qi; int gold, baseHP, score, kills; float diffHP; } Game;

                 void spawnEnemy(Game *g, EnemyType t, float hpMult) {
    static const float HP[] = {20, 50, 150}, SP[] = {1.0f, 0.5f, 0.25f};
    static const int RW[] = {10, 20, 40}, DM[] = {1, 2, 5};
    Enemy *e = &g->enemies[g->nE++];
    e->type = t; e->maxhp = e->hp = HP[t] * hpMult * g->diffHP; e->speed = SP[t];
    e->reward = RW[t]; e->dmg = DM[t]; e->pos = 0; e->alive = 1; e->slowTimer = 0; e->slowF = 1.0f;
}

static float dist(Pt a, Pt b) { return sqrtf((float)((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y))); }
static Pt where(Game *g, Enemy *e) { return g->path[(int)e->pos]; }

Enemy *pickTarget(Game *g, Tower *t) {
    Enemy *best = NULL; Pt tp = {t->x, t->y}; int i;
    for (i = 0; i < g->nE; i++) {
        Enemy *e = &g->enemies[i];
        if (!e->alive || dist(tp, where(g, e)) > t->range) continue;
        if (!best || (t->mode == T_FIRST   && e->pos > best->pos) ||
                     (t->mode == T_STRONG  && e->hp  > best->hp) ||
                     (t->mode == T_NEAREST && dist(tp, where(g, e)) < dist(tp, where(g, best))))
            best = e;
    }
    return best;
}
static void hitEnemy(Game *g, Enemy *e, int dmg) {
    e->hp -= dmg;
    if (e->hp <= 0 && e->alive) { e->alive = 0; g->gold += e->reward; g->kills++; g->score += 10; }
}


void towerFire(Game *g, Tower *t) {
    Enemy *e = pickTarget(g, t); int i;
    if (!e) return;
    t->cooldown = t->reload;
    if (t->type == CANNON) {
        Pt c = where(g, e);
        for (i = 0; i < g->nE; i++)
            if (g->enemies[i].alive && dist(c, where(g, &g->enemies[i])) <= t->fx.splash)
                hitEnemy(g, &g->enemies[i], t->damage);
    } else {
        if (t->type == FROST) { e->slowF = t->fx.slow; e->slowTimer = 3; }
        hitEnemy(g, e, t->damage);
    }
}

void moveEnemies(Game *g) {
    int i;
    for (i = 0; i < g->nE; i++) {
        Enemy *e = &g->enemies[i];
        if (!e->alive) continue;
        e->pos += e->speed * (e->slowTimer > 0 ? e->slowF : 1.0f);
        if (e->slowTimer > 0) e->slowTimer--;
        if (e->pos >= g->pathLen - 1) { e->alive = 0; g->baseHP -= e->dmg; }
    }
}

int enemiesAlive(Game *g) { int i, c = 0; for (i = 0; i < g->nE; i++) c += g->enemies[i].alive; return c; }

void tick(Game *g, int n, float hpMult) {
    int i;
    if (g->qi < g->qn && n % 2 == 0) spawnEnemy(g, g->queue[g->qi++], hpMult);
    moveEnemies(g);
    for (i = 0; i < g->nT; i++) {
        Tower *t = &g->towers[i];
        if (t->cooldown > 0) t->cooldown--;
        if (t->cooldown == 0) towerFire(g, t);
    }
}
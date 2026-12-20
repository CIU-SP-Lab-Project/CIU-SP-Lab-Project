/*
 * upgrade.c - MEMBER 3: tower upgrades (levels 1 to 3).
 * Cost: half the tower price x current level. Each level: +50% damage.
 * Level 3: +1 range, Cannon splash +1, Frost slow lasts longer.
 */
#include "game.h"

int upgrade_cost(const Tower *t) {
    if (t->level >= MAX_LEVEL) return -1;
    return (tower_stats(t->type)->cost / 2) * t->level;
}

UpgradeResult upgrade_tower(Game *g, int row, int col) {
    int idx = tower_index_at(g, row, col), cost;
    Tower *t;

    if (idx < 0) return UPG_NO_TOWER;
    t = &g->towers[idx];
    cost = upgrade_cost(t);
    if (cost < 0) return UPG_MAX_LEVEL;
    if (!gold_spend(g, cost)) return UPG_NO_GOLD;

    t->level++;
    t->invested += cost;
    t->damage = t->damage * 3 / 2;
    if (t->level == MAX_LEVEL) {
        t->range++;
        if (t->type == TOWER_CANNON) t->fx.splash_radius++;
    }
    if (t->type == TOWER_FROST) t->fx.slow_ticks++;
    return UPG_OK;
}

const char *upgrade_result_text(UpgradeResult r) {
    switch (r) {
        case UPG_OK:        return "tower upgraded";
        case UPG_NO_TOWER:  return "there is no tower at that position";
        case UPG_MAX_LEVEL: return "that tower is already at the maximum level";
        case UPG_NO_GOLD:   return "not enough gold";
    }
    return "unknown error";
}

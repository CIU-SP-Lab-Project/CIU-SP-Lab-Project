/* tower.c - Member 1: tower placement, selling, targeting setup, gold/resource handling */
#include "game.h"
#include <math.h>
#include <stdio.h>

double calc_distance(int r1, int c1, int r2, int c2) {
    double dr = (double)(r1 - r2);
    double dc = (double)(c1 - c2);
    return sqrt(dr * dr + dc * dc);
}

const char *tower_type_name(TowerType type) {
    switch (type) {
        case TOWER_ARROW:  return "Arrow";
        case TOWER_CANNON: return "Cannon";
        case TOWER_FROST:  return "Frost";
        default:           return "Unknown";
    }
}

char tower_type_symbol(TowerType type) {
    switch (type) {
        case TOWER_ARROW:  return 'A';
        case TOWER_CANNON: return 'C';
        case TOWER_FROST:  return 'F';
        default:           return 'T';
    }
}

const char *targeting_name(TargetingStrategy strat) {
    switch (strat) {
        case TARGET_FIRST:     return "First";
        case TARGET_STRONGEST: return "Strongest";
        case TARGET_NEAREST:   return "Nearest";
        default:               return "Unknown";
    }
}

int tower_base_cost(TowerType type) {
    switch (type) {
        case TOWER_ARROW:  return 50;
        case TOWER_CANNON: return 100;
        case TOWER_FROST:  return 75;
        default:           return 50;
    }
}

int tower_sell_value(const Tower *t) {
    if (!t) {
        return 0;
    }
    return (t->total_invested * 70) / 100;
}

static void init_tower_stats(Tower *t, TowerType type) {
    t->type = type;
    t->level = 1;
    t->cost = tower_base_cost(type);
    t->total_invested = t->cost;
    t->cooldown = 0;
    t->kills = 0;

    switch (type) {
        case TOWER_ARROW:
            t->range = 2.3;
            t->damage = 16;
            t->reload_time = 1;
            t->effect.arrow.crit_chance = 0.15;
            break;
        case TOWER_CANNON:
            t->range = 2.6;
            t->damage = 34;
            t->reload_time = 3;
            t->effect.cannon.splash_radius = 1.45;
            break;
        case TOWER_FROST:
            t->range = 2.4;
            t->damage = 9;
            t->reload_time = 2;
            t->effect.frost.slow_factor = 0.55;
            t->effect.frost.slow_duration = 3;
            break;
    }
}

Tower *game_find_tower_at(GameState *state, int row, int col) {
    if (!state) {
        return NULL;
    }
    for (int i = 0; i < state->tower_count; i++) {
        if (state->towers[i].row == row && state->towers[i].col == col) {
            return &state->towers[i];
        }
    }
    return NULL;
}

int game_place_tower(GameState *state, TowerType type, int row, int col,
                     TargetingStrategy strat, char *msg, size_t msg_size) {
    if (!state) {
        return 0;
    }
    if (!map_is_valid_cell(row, col)) {
        if (msg) snprintf(msg, msg_size, "Invalid coordinates (%d, %d).", row, col);
        return 0;
    }
    if (!map_can_build(state, row, col)) {
        if (msg) snprintf(msg, msg_size, "Cell (%d, %d) is not buildable (path/occupied/rock).", row, col);
        return 0;
    }
    if (state->tower_count >= MAX_TOWERS) {
        if (msg) snprintf(msg, msg_size, "Maximum tower limit (%d) reached.", MAX_TOWERS);
        return 0;
    }

    int cost = tower_base_cost(type);
    if (state->gold < cost) {
        if (msg) snprintf(msg, msg_size, "Not enough gold! %s Tower costs %dg (you have %dg).",
                          tower_type_name(type), cost, state->gold);
        return 0;
    }

    Tower *t = &state->towers[state->tower_count++];
    t->id = state->next_tower_id++;
    t->row = row;
    t->col = col;
    t->targeting = strat;
    init_tower_stats(t, type);

    state->gold -= cost;
    state->grid[row][col] = CELL_TOWER;

    if (msg) {
        snprintf(msg, msg_size, "Placed %s Tower at (%d, %d) [%s] for %dg. Gold left: %dg.",
                 tower_type_name(type), row, col, targeting_name(strat), cost, state->gold);
    }
    return 1;
}

int game_sell_tower(GameState *state, int row, int col, char *msg, size_t msg_size) {
    if (!state) {
        return 0;
    }
    int idx = -1;
    for (int i = 0; i < state->tower_count; i++) {
        if (state->towers[i].row == row && state->towers[i].col == col) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (msg) snprintf(msg, msg_size, "No tower found at (%d, %d).", row, col);
        return 0;
    }

    Tower sold = state->towers[idx];
    int refund = tower_sell_value(&sold);
    state->gold += refund;
    state->grid[row][col] = CELL_EMPTY;

    for (int i = idx; i < state->tower_count - 1; i++) {
        state->towers[i] = state->towers[i + 1];
    }
    state->tower_count--;

    if (msg) {
        snprintf(msg, msg_size, "Sold Lv%d %s Tower at (%d, %d) for %dg. Gold: %dg.",
                 sold.level, tower_type_name(sold.type), row, col, refund, state->gold);
    }
    return 1;
}

int game_set_tower_targeting(GameState *state, int row, int col,
                             TargetingStrategy strat, char *msg, size_t msg_size) {
    Tower *t = game_find_tower_at(state, row, col);
    if (!t) {
        if (msg) snprintf(msg, msg_size, "No tower found at (%d, %d).", row, col);
        return 0;
    }
    t->targeting = strat;
    if (msg) {
        snprintf(msg, msg_size, "%s Tower at (%d, %d) targeting set to %s.",
                 tower_type_name(t->type), row, col, targeting_name(strat));
    }
    return 1;
}

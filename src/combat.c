/* combat.c - Member 2: targeting, enemy movement, tower attacks, one combat tick */
#include "game.h"

static Coord enemy_cell(const GameState *state, const Enemy *e) {
    return state->path[e->path_index];
}

static double dist_to_enemy(const GameState *state, const Tower *t, const Enemy *e) {
    Coord c = enemy_cell(state, e);
    return calc_distance(t->row, t->col, c.row, c.col);
}

/* Picks the enemy a tower shoots at, using the tower's targeting strategy.
   Only active enemies inside the range count. Returns NULL if there is none. */
Enemy *select_target(GameState *state, const Tower *t) {
    Enemy *best = NULL;
    int i;

    for (i = 0; i < state->enemy_count; i++) {
        Enemy *e = &state->enemies[i];
        int better = 0;

        if (!e->active || dist_to_enemy(state, t, e) > t->range) continue;
        if (!best) {
            best = e;
            continue;
        }
        switch (t->targeting) {
            case TARGET_STRONGEST:
                better = e->hp > best->hp;
                break;
            case TARGET_NEAREST:
                better = dist_to_enemy(state, t, e) < dist_to_enemy(state, t, best);
                break;
            default: /* TARGET_FIRST: furthest along the path */
                better = e->path_index > best->path_index ||
                         (e->path_index == best->path_index && e->move_progress > best->move_progress);
                break;
        }
        if (better) best = e;
    }
    return best;
}

/* Moves every active enemy along the path. An enemy that reaches the base
   hurts the base and is removed (no reward). */
void enemies_move(GameState *state) {
    int i;
    for (i = 0; i < state->enemy_count; i++) {
        Enemy *e = &state->enemies[i];
        double speed;

        if (!e->active) continue;

        speed = e->base_speed;
        if (e->slow_timer > 0) speed *= e->slow_factor;
        e->move_progress += speed;

        while (e->active && e->move_progress >= 1.0) {
            e->move_progress -= 1.0;
            e->path_index++;
            if (e->path_index >= state->path_len - 1) {
                e->path_index = state->path_len - 1;
                state->base_hp -= e->base_damage;
                if (state->base_hp < 0) state->base_hp = 0;
                e->active = 0;
            }
        }

        if (e->active && e->slow_timer > 0) {
            e->slow_timer--;
            if (e->slow_timer == 0) e->slow_factor = 1.0;
        }
    }
}

/* Deals damage. A kill gives gold, score and a kill to the tower. */
static void damage_enemy(GameState *state, Tower *t, Enemy *e, int dmg) {
    if (!e->active) return;
    e->hp -= dmg;
    if (e->hp <= 0) {
        e->hp = 0;
        e->active = 0;
        state->gold += e->reward;
        state->score += e->reward + 10;
        t->kills++;
    }
}

static void tower_fire(GameState *state, Tower *t, Enemy *target) {
    int i;

    switch (t->type) {
        case TOWER_CANNON: {
            Coord centre = enemy_cell(state, target);
            for (i = 0; i < state->enemy_count; i++) {
                Enemy *e = &state->enemies[i];
                Coord c;
                if (!e->active) continue;
                c = enemy_cell(state, e);
                if (calc_distance(centre.row, centre.col, c.row, c.col) <= t->effect.cannon.splash_radius)
                    damage_enemy(state, t, e, t->damage);
            }
            break;
        }
        case TOWER_FROST:
            target->slow_factor = t->effect.frost.slow_factor;
            target->slow_timer = t->effect.frost.slow_duration;
            damage_enemy(state, t, target, t->damage);
            break;
        default: { /* TOWER_ARROW: sometimes a double-damage critical hit */
            int dmg = t->damage;
            if (rng_range(state, 0, 9999) < (int)(t->effect.arrow.crit_chance * 10000.0)) dmg *= 2;
            damage_enemy(state, t, target, dmg);
            break;
        }
    }
}

/* Every tower that is ready shoots once. A tower with reload_time R shoots every R ticks. */
void towers_attack(GameState *state) {
    int i;
    for (i = 0; i < state->tower_count; i++) {
        Tower *t = &state->towers[i];
        Enemy *target;

        if (t->cooldown > 0) t->cooldown--;
        if (t->cooldown > 0) continue;

        target = select_target(state, t);
        if (!target) continue;

        tower_fire(state, t, target);
        t->cooldown = t->reload_time;
    }
}

/* Removes inactive (dead or arrived) enemies from the array. */
void compact_inactive_enemies(GameState *state) {
    int i, n = 0;
    for (i = 0; i < state->enemy_count; i++) {
        if (state->enemies[i].active) {
            if (i != n) state->enemies[n] = state->enemies[i];
            n++;
        }
    }
    state->enemy_count = n;
}

/* One simulation tick: move, attack, clean up, then spawn the next enemy. */
void combat_step(GameState *state) {
    enemies_move(state);
    towers_attack(state);
    compact_inactive_enemies(state);
    spawn_scheduled_enemy(state);
}

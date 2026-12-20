/* enemy.c - Member 2: enemy stats, random numbers and spawning */
#include "game.h"

/* ---------- names and map symbols ---------- */

const char *enemy_type_name(EnemyType type) {
    switch (type) {
        case ENEMY_RUNNER:  return "Runner";
        case ENEMY_SOLDIER: return "Soldier";
        case ENEMY_TANK:    return "Tank";
        case ENEMY_BOSS:    return "Boss";
        default:            return "Unknown";
    }
}

char enemy_type_symbol(EnemyType type) {
    switch (type) {
        case ENEMY_RUNNER:  return 'r';
        case ENEMY_SOLDIER: return 's';
        case ENEMY_TANK:    return 't';
        case ENEMY_BOSS:    return 'X';
        default:            return '?';
    }
}

/* ---------- stats ---------- */

/* Fills the type-specific fields of *e: HP, speed, reward, base damage. */
void enemy_stats(EnemyType type, Enemy *e) {
    e->type = type;
    switch (type) {
        case ENEMY_RUNNER:  e->max_hp = 20;  e->base_speed = 1.00; e->reward = 12;  e->base_damage = 1;  break;
        case ENEMY_SOLDIER: e->max_hp = 50;  e->base_speed = 0.50; e->reward = 18;  e->base_damage = 2;  break;
        case ENEMY_TANK:    e->max_hp = 150; e->base_speed = 0.25; e->reward = 32;  e->base_damage = 5;  break;
        case ENEMY_BOSS:    e->max_hp = 400; e->base_speed = 0.20; e->reward = 120; e->base_damage = 10; break;
        default:            e->max_hp = 1;   e->base_speed = 0.0;  e->reward = 0;   e->base_damage = 0;  break;
    }
    e->hp = e->max_hp;
}

/* ---------- random numbers (same seed = same game) ---------- */

void rng_seed(GameState *state, unsigned int seed) {
    state->rng_state = (seed != 0u) ? seed : 1u;
}

/* Returns a number from 0 to 32767. */
unsigned int rng_next(GameState *state) {
    state->rng_state = state->rng_state * 1664525u + 1013904223u;
    return (state->rng_state >> 16) & 0x7fffu;
}

/* Returns a number from lo to hi, both included. */
int rng_range(GameState *state, int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(rng_next(state) % (unsigned int)(hi - lo + 1));
}

/* ---------- spawning ---------- */

/* Enemy HP percentage for the difficulty. */
static int difficulty_hp_pct(Difficulty d) {
    switch (d) {
        case DIFF_EASY: return 80;
        case DIFF_HARD: return 130;
        default:        return 100;
    }
}

/* Adds one enemy at the start of the path. hp_pct 100 = normal HP.
   Returns 1 on success, 0 if there is no room or no path. */
int spawn_enemy_of_type(GameState *state, EnemyType type, int hp_pct) {
    Enemy *e;
    if (state->enemy_count >= MAX_ENEMIES || state->path_len < 2) return 0;

    e = &state->enemies[state->enemy_count];
    enemy_stats(type, e);
    e->id = state->next_enemy_id++;
    e->max_hp = e->max_hp * hp_pct / 100;
    if (e->max_hp < 1) e->max_hp = 1;
    e->hp = e->max_hp;
    e->path_index = 0;
    e->move_progress = 0.0;
    e->slow_factor = 1.0;
    e->slow_timer = 0;
    e->active = 1;
    state->enemy_count++;
    return 1;
}

/* Called every tick. Spawns the next enemy of the running wave when its time has come.
   Runners, soldiers and tanks come in random order, bosses always come last.
   Returns 1 if an enemy was spawned. */
int spawn_scheduled_enemy(GameState *state) {
    WaveRuntime *rt = &state->wave_rt;
    const Wave *w;
    int total, runners, soldiers, tanks, normal_left, pick, hp_pct;
    EnemyType type;

    if (!rt->wave_active) return 0;
    if (state->current_wave_idx < 0 || state->current_wave_idx >= MAX_WAVES) return 0;
    w = &state->waves[state->current_wave_idx];

    total = w->runner_count + w->soldier_count + w->tank_count + w->boss_count;
    if (rt->total_spawned >= total) return 0;
    if (rt->current_tick < rt->next_spawn_tick) return 0;

    runners  = w->runner_count  - rt->spawned_runners;
    soldiers = w->soldier_count - rt->spawned_soldiers;
    tanks    = w->tank_count    - rt->spawned_tanks;
    normal_left = runners + soldiers + tanks;

    if (normal_left > 0) {
        pick = rng_range(state, 0, normal_left - 1);
        if (pick < runners)                type = ENEMY_RUNNER;
        else if (pick < runners + soldiers) type = ENEMY_SOLDIER;
        else                               type = ENEMY_TANK;
    } else {
        type = ENEMY_BOSS;
    }

    hp_pct = (int)(w->hp_multiplier * 100.0 + 0.5) * difficulty_hp_pct(state->difficulty) / 100;
    if (!spawn_enemy_of_type(state, type, hp_pct)) return 0;

    switch (type) {
        case ENEMY_RUNNER:  rt->spawned_runners++;  break;
        case ENEMY_SOLDIER: rt->spawned_soldiers++; break;
        case ENEMY_TANK:    rt->spawned_tanks++;    break;
        default:            rt->spawned_bosses++;   break;
    }
    rt->total_spawned++;
    rt->next_spawn_tick = rt->current_tick + (w->spawn_interval > 0 ? w->spawn_interval : 1);
    return 1;
}

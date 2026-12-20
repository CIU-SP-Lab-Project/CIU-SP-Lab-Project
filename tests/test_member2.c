/* test_member2.c - tests for Member 2: enemies, targeting, movement, attacks, RNG */
#include "game.h"
#include <stdio.h>
#include <string.h>

static int checks = 0, failed = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failed++; printf("  FAIL line %d: %s\n", __LINE__, #cond); } \
} while (0)

/* Default map path: (1,0) (1,1) (1,2) (1,3) (2,3) (3,3) (4,3) ... ends at the base (8,9).
   Cell (2,2) is a build cell right next to the path. */

static void setup(GameState *s) {
    memset(s, 0, sizeof *s);
    map_init_default(s);
    s->gold = 1000;
    s->base_hp = 20;
    s->max_base_hp = 20;
    s->difficulty = DIFF_NORMAL;
    s->status = STATUS_RUNNING;
    s->total_waves = MAX_WAVES;
    rng_seed(s, 42u);
}

static Tower *put_tower(GameState *s, TowerType type, int row, int col, TargetingStrategy strat) {
    char msg[128];
    int ok = game_place_tower(s, type, row, col, strat, msg, sizeof msg);
    return ok ? game_find_tower_at(s, row, col) : NULL;
}

static void test_names_and_stats(void) {
    Enemy e;
    printf("[enemy] names, symbols and stats\n");
    CHECK(strcmp(enemy_type_name(ENEMY_RUNNER), "Runner") == 0);
    CHECK(strcmp(enemy_type_name(ENEMY_BOSS), "Boss") == 0);
    CHECK(enemy_type_symbol(ENEMY_RUNNER) == 'r' && enemy_type_symbol(ENEMY_SOLDIER) == 's');
    CHECK(enemy_type_symbol(ENEMY_TANK) == 't' && enemy_type_symbol(ENEMY_BOSS) == 'X');

    enemy_stats(ENEMY_RUNNER, &e);
    CHECK(e.max_hp == 20 && e.hp == 20 && e.reward == 12 && e.base_speed == 1.0);
    enemy_stats(ENEMY_SOLDIER, &e);
    CHECK(e.max_hp == 50 && e.reward == 18 && e.base_speed == 0.5);
    enemy_stats(ENEMY_TANK, &e);
    CHECK(e.max_hp == 150 && e.reward == 32 && e.base_speed == 0.25);
    enemy_stats(ENEMY_BOSS, &e);
    CHECK(e.max_hp == 400 && e.reward == 120);
}

static void test_rng(void) {
    GameState a, b;
    int i, same = 1, in_range = 1, seen[4] = {0, 0, 0, 0};
    printf("[rng] same seed gives same numbers, range is respected\n");
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    rng_seed(&a, 7u);
    rng_seed(&b, 7u);
    for (i = 0; i < 50; i++) if (rng_next(&a) != rng_next(&b)) same = 0;
    CHECK(same);
    for (i = 0; i < 200; i++) {
        int v = rng_range(&a, 0, 3);
        if (v < 0 || v > 3) in_range = 0; else seen[v]++;
    }
    CHECK(in_range);
    CHECK(seen[0] && seen[1] && seen[2] && seen[3]);
    CHECK(rng_range(&a, 5, 5) == 5);
}

static void test_spawn(void) {
    GameState s;
    int i;
    printf("[spawn] spawn_enemy_of_type\n");
    setup(&s);
    CHECK(spawn_enemy_of_type(&s, ENEMY_RUNNER, 100) == 1);
    CHECK(s.enemy_count == 1 && s.enemies[0].active == 1 && s.enemies[0].path_index == 0);
    CHECK(s.enemies[0].hp == 20 && s.enemies[0].id == 0);
    CHECK(spawn_enemy_of_type(&s, ENEMY_SOLDIER, 200) == 1);
    CHECK(s.enemies[1].max_hp == 100 && s.enemies[1].hp == 100 && s.enemies[1].id == 1);
    for (i = s.enemy_count; i < MAX_ENEMIES; i++) spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);
    CHECK(s.enemy_count == MAX_ENEMIES);
    CHECK(spawn_enemy_of_type(&s, ENEMY_RUNNER, 100) == 0);
}

static void test_scheduled_spawn(void) {
    GameState s;
    int tick, boss_pos = -1, order_ok = 1;
    int got[4] = {0, 0, 0, 0};
    printf("[spawn] spawn_scheduled_enemy: counts, interval, boss last\n");
    setup(&s);
    s.waves[0].wave_number = 1;
    s.waves[0].runner_count = 3;
    s.waves[0].soldier_count = 2;
    s.waves[0].tank_count = 1;
    s.waves[0].boss_count = 2;
    s.waves[0].spawn_interval = 2;
    s.waves[0].hp_multiplier = 1.0;
    s.current_wave_idx = 0;

    CHECK(spawn_scheduled_enemy(&s) == 0);            /* wave not active yet */
    s.wave_rt.wave_active = 1;

    for (tick = 0; tick < 30; tick++) {
        int before = s.enemy_count;
        s.wave_rt.current_tick = tick;
        spawn_scheduled_enemy(&s);
        if (s.enemy_count > before) {
            EnemyType t = s.enemies[s.enemy_count - 1].type;
            got[t]++;
            if (t == ENEMY_BOSS && boss_pos < 0) boss_pos = s.enemy_count - 1;
            if (t != ENEMY_BOSS && boss_pos >= 0) order_ok = 0;
            CHECK(tick % 2 == 0);                      /* only every 2nd tick */
        }
    }
    CHECK(s.wave_rt.total_spawned == 8 && s.enemy_count == 8);
    CHECK(got[ENEMY_RUNNER] == 3 && got[ENEMY_SOLDIER] == 2 && got[ENEMY_TANK] == 1 && got[ENEMY_BOSS] == 2);
    CHECK(order_ok && boss_pos == 6);
}

static void test_hp_scaling(void) {
    GameState s;
    printf("[spawn] wave HP multiplier and difficulty\n");
    setup(&s);
    s.waves[0].runner_count = 1;
    s.waves[0].spawn_interval = 1;
    s.waves[0].hp_multiplier = 2.0;
    s.wave_rt.wave_active = 1;
    spawn_scheduled_enemy(&s);
    CHECK(s.enemies[0].max_hp == 40);                  /* 20 x 2.0, Normal */

    setup(&s);
    s.difficulty = DIFF_HARD;
    s.waves[0].runner_count = 1;
    s.waves[0].spawn_interval = 1;
    s.waves[0].hp_multiplier = 1.0;
    s.wave_rt.wave_active = 1;
    spawn_scheduled_enemy(&s);
    CHECK(s.enemies[0].max_hp == 26);                  /* 20 x 1.3, Hard */
}

static void test_movement(void) {
    GameState s;
    int i;
    printf("[move] speed, slow and reaching the base\n");
    setup(&s);
    spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);
    spawn_enemy_of_type(&s, ENEMY_SOLDIER, 100);
    enemies_move(&s);
    CHECK(s.enemies[0].path_index == 1);               /* runner: 1 cell per tick */
    CHECK(s.enemies[1].path_index == 0);               /* soldier: 0.5 cell per tick */
    enemies_move(&s);
    CHECK(s.enemies[0].path_index == 2 && s.enemies[1].path_index == 1);

    setup(&s);
    spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);
    s.enemies[0].slow_factor = 0.5;
    s.enemies[0].slow_timer = 2;
    enemies_move(&s);
    enemies_move(&s);
    CHECK(s.enemies[0].path_index == 1);               /* 2 slowed ticks = 1 cell */
    CHECK(s.enemies[0].slow_timer == 0 && s.enemies[0].slow_factor == 1.0);
    enemies_move(&s);
    CHECK(s.enemies[0].path_index == 2);               /* normal speed again */

    setup(&s);
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);
    for (i = 0; i < 200 && s.enemies[0].active; i++) enemies_move(&s);
    CHECK(s.enemies[0].active == 0);
    CHECK(s.base_hp == 15);                            /* tank does 5 damage */
    CHECK(s.gold == 1000);                             /* no reward for reaching the base */
    compact_inactive_enemies(&s);
    CHECK(s.enemy_count == 0);
}

static void test_targeting(void) {
    GameState s;
    Tower *t;
    printf("[target] first, strongest, nearest, range\n");
    setup(&s);
    t = put_tower(&s, TOWER_ARROW, 2, 2, TARGET_FIRST);
    CHECK(t != NULL);

    CHECK(select_target(&s, t) == NULL);               /* no enemies */

    spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);        /* [0] */
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);          /* [1] */
    spawn_enemy_of_type(&s, ENEMY_SOLDIER, 100);       /* [2] */
    s.enemies[0].path_index = 1;                       /* (1,1) distance 1.41 */
    s.enemies[1].path_index = 3;                       /* (1,3) distance 1.41 */
    s.enemies[2].path_index = 5;                       /* (3,3) distance 1.41 */
    s.enemies[1].path_index = 2;                       /* (1,2) distance 1.0  */

    t->targeting = TARGET_FIRST;
    CHECK(select_target(&s, t) == &s.enemies[2]);      /* furthest along the path */
    t->targeting = TARGET_STRONGEST;
    CHECK(select_target(&s, t) == &s.enemies[1]);      /* tank has most HP */
    t->targeting = TARGET_NEAREST;
    CHECK(select_target(&s, t) == &s.enemies[1]);      /* distance 1.0 */

    s.enemies[1].active = 0;
    t->targeting = TARGET_STRONGEST;
    CHECK(select_target(&s, t) == &s.enemies[2]);      /* inactive enemies are ignored */

    s.enemies[0].path_index = 20;                      /* far away */
    s.enemies[2].path_index = 20;
    CHECK(select_target(&s, t) == NULL);               /* out of range */
}

static void test_arrow_and_kill(void) {
    GameState s;
    Tower *t;
    int i;
    printf("[attack] arrow damage, reload, kill reward\n");
    setup(&s);
    t = put_tower(&s, TOWER_ARROW, 2, 2, TARGET_FIRST);
    t->effect.arrow.crit_chance = 0.0;
    spawn_enemy_of_type(&s, ENEMY_SOLDIER, 100);
    s.enemies[0].path_index = 2;
    s.gold = 0;

    towers_attack(&s);
    CHECK(s.enemies[0].hp == 50 - t->damage);
    CHECK(t->cooldown == t->reload_time);

    t->reload_time = 3;
    t->cooldown = 3;
    towers_attack(&s);
    towers_attack(&s);
    CHECK(s.enemies[0].hp == 50 - t->damage);          /* still reloading */
    towers_attack(&s);
    CHECK(s.enemies[0].hp == 50 - 2 * t->damage);      /* fired on the 3rd tick */

    for (i = 0; i < 12 && s.enemies[0].active; i++) {
        t->cooldown = 0;
        towers_attack(&s);
    }
    CHECK(s.enemies[0].active == 0);
    CHECK(s.gold == 18);                               /* soldier reward */
    CHECK(s.score == 28);                              /* reward + 10 */
    CHECK(t->kills == 1);
}

static void test_cannon_and_frost(void) {
    GameState s;
    Tower *c, *f;
    printf("[attack] cannon splash and frost slow\n");
    setup(&s);
    c = put_tower(&s, TOWER_CANNON, 2, 2, TARGET_FIRST);
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);          /* [0] at (1,2) */
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);          /* [1] at (1,3), next to [0] */
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);          /* [2] at (1,0), in range but far from [1] */
    s.enemies[0].path_index = 2;
    s.enemies[1].path_index = 3;
    s.enemies[2].path_index = 0;
    towers_attack(&s);
    CHECK(s.enemies[1].hp == 150 - c->damage);         /* target: first on path */
    CHECK(s.enemies[0].hp == 150 - c->damage);         /* splash neighbour */
    CHECK(s.enemies[2].hp == 150);                     /* outside splash radius */

    setup(&s);
    f = put_tower(&s, TOWER_FROST, 2, 2, TARGET_FIRST);
    spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);
    s.enemies[0].path_index = 2;
    towers_attack(&s);
    CHECK(s.enemies[0].slow_timer == f->effect.frost.slow_duration);
    CHECK(s.enemies[0].slow_factor == f->effect.frost.slow_factor);
    CHECK(s.enemies[0].hp == 20 - f->damage);
}

static void test_compact(void) {
    GameState s;
    printf("[compact] compact_inactive_enemies\n");
    setup(&s);
    spawn_enemy_of_type(&s, ENEMY_RUNNER, 100);
    spawn_enemy_of_type(&s, ENEMY_SOLDIER, 100);
    spawn_enemy_of_type(&s, ENEMY_TANK, 100);
    s.enemies[0].active = 0;
    s.enemies[2].active = 0;
    compact_inactive_enemies(&s);
    CHECK(s.enemy_count == 1 && s.enemies[0].type == ENEMY_SOLDIER && s.enemies[0].active);
}

static void test_full_wave(void) {
    GameState s;
    int tick;
    printf("[combat] combat_step plays a whole wave\n");
    setup(&s);
    put_tower(&s, TOWER_ARROW, 2, 2, TARGET_FIRST);
    put_tower(&s, TOWER_ARROW, 3, 2, TARGET_FIRST);
    put_tower(&s, TOWER_CANNON, 5, 2, TARGET_FIRST);
    put_tower(&s, TOWER_FROST, 3, 4, TARGET_FIRST);
    s.gold = 0;

    s.waves[0].runner_count = 4;
    s.waves[0].soldier_count = 2;
    s.waves[0].spawn_interval = 2;
    s.waves[0].hp_multiplier = 1.0;
    s.current_wave_idx = 0;
    s.wave_rt.wave_active = 1;

    for (tick = 1; tick <= 100; tick++) {
        s.wave_rt.current_tick = tick;
        combat_step(&s);
        if (s.wave_rt.total_spawned == 6 && s.enemy_count == 0) break;
    }
    CHECK(s.wave_rt.total_spawned == 6);
    CHECK(s.enemy_count == 0);                         /* all dead or arrived */
    CHECK(s.base_hp <= 20 && s.base_hp >= 0);
    CHECK(s.gold > 0 && s.score > 0);                  /* towers killed something */
}

int main(void) {
    test_names_and_stats();
    test_rng();
    test_spawn();
    test_scheduled_spawn();
    test_hp_scaling();
    test_movement();
    test_targeting();
    test_arrow_and_kill();
    test_cannon_and_frost();
    test_compact();
    test_full_wave();
    printf("\n%d checks, %d failed\n", checks, failed);
    if (failed == 0) printf("All Member 2 tests passed!\n");
    return failed == 0 ? 0 : 1;
}

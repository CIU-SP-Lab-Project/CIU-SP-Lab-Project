/* test_member1.c - Member 1 tests: game map, tower placement, resource (gold) handling.
 * Needs only src/map.c + src/tower.c (+ tests/stub_enemy.c), so it runs
 * before Member 2 and Member 3 have merged their parts. */
#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RUN_TEST(fn) do { printf("Running %s... ", #fn); fn(); printf("PASS\n"); } while (0)

static void fresh_state(GameState *s, int gold) {
    memset(s, 0, sizeof(*s));
    s->gold = gold;
    s->next_tower_id = 1;
    map_init_default(s);
}

static void write_file(const char *path, const char *text) {
    FILE *fp = fopen(path, "w");
    assert(fp != NULL);
    fputs(text, fp);
    fclose(fp);
}

static void test_default_map(void) {
    GameState s;
    fresh_state(&s, 0);
    assert(s.path_len == 29);
    assert(s.grid[s.path[0].row][s.path[0].col] == CELL_ENTRY);
    assert(s.grid[s.path[s.path_len - 1].row][s.path[s.path_len - 1].col] == CELL_BASE);
    for (int i = 1; i < s.path_len; i++) {
        int dr = abs(s.path[i].row - s.path[i - 1].row);
        int dc = abs(s.path[i].col - s.path[i - 1].col);
        assert(dr + dc == 1);               /* path is continuous, no jumps */
    }
    assert(strcmp(s.map_name, "Default Valley") == 0);
}

static void test_cell_rules(void) {
    GameState s;
    fresh_state(&s, 0);
    assert(map_is_valid_cell(0, 0) == 1);
    assert(map_is_valid_cell(9, 9) == 1);
    assert(map_is_valid_cell(-1, 0) == 0);
    assert(map_is_valid_cell(0, 10) == 0);
    assert(map_can_build(&s, 0, 0) == 1);   /* grass */
    assert(map_can_build(&s, 1, 0) == 0);   /* entry */
    assert(map_can_build(&s, 1, 1) == 0);   /* path  */
    assert(map_can_build(&s, 8, 9) == 0);   /* base  */
    assert(map_can_build(&s, 10, 10) == 0); /* out of bounds */
    assert(map_can_build(NULL, 0, 0) == 0);
}

static void test_custom_maps(void) {
    GameState s;
    fresh_state(&s, 0);
    char err[128];

    assert(map_load_from_file(&s, "maps/serpent_map.txt", err, sizeof(err)) == 1);
    assert(s.grid[0][2] == CELL_BLOCKED);
    assert(map_can_build(&s, 0, 2) == 0);
    assert(strcmp(s.map_name, "serpent_map.txt") == 0);

    assert(map_load_from_file(&s, "maps/spiral_map.txt", err, sizeof(err)) == 1);
    assert(s.grid[4][4] == CELL_BASE);
    assert(s.path_len > 20);

    /* missing file */
    assert(map_load_from_file(&s, "maps/nonexistent.txt", err, sizeof(err)) == 0);
}

static void test_invalid_map_files(void) {
    GameState s;
    fresh_state(&s, 0);
    char err[128];
    const char *tmp = "tmp_bad_map.txt";

    /* row too short */
    write_file(tmp, "E===\n");
    assert(map_load_from_file(&s, tmp, err, sizeof(err)) == 0);

    /* 10 rows but no entry / base */
    write_file(tmp,
        "..........\n..........\n..........\n..........\n..........\n"
        "..........\n..........\n..........\n..........\n..........\n");
    assert(map_load_from_file(&s, tmp, err, sizeof(err)) == 0);

    /* illegal character */
    write_file(tmp,
        "E=======B?\n..........\n..........\n..........\n..........\n"
        "..........\n..........\n..........\n..........\n..........\n");
    assert(map_load_from_file(&s, tmp, err, sizeof(err)) == 0);

    /* a failed load must not corrupt the map already in memory */
    assert(s.path_len == 29);
    remove(tmp);
}

static void test_placement_rules_and_gold(void) {
    GameState s;
    fresh_state(&s, 180);
    char msg[160];

    /* illegal cells */
    assert(game_place_tower(&s, TOWER_ARROW, 1, 0, TARGET_FIRST, msg, sizeof(msg)) == 0);  /* entry */
    assert(game_place_tower(&s, TOWER_ARROW, 1, 1, TARGET_FIRST, msg, sizeof(msg)) == 0);  /* path  */
    assert(game_place_tower(&s, TOWER_ARROW, -1, 0, TARGET_FIRST, msg, sizeof(msg)) == 0); /* bounds */
    assert(s.gold == 180);                  /* failed placement costs nothing */

    /* costs */
    assert(tower_base_cost(TOWER_ARROW) == 50);
    assert(tower_base_cost(TOWER_CANNON) == 100);
    assert(tower_base_cost(TOWER_FROST) == 75);

    /* successful placement */
    assert(game_place_tower(&s, TOWER_ARROW, 0, 2, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(s.gold == 130);
    assert(s.grid[0][2] == CELL_TOWER);
    assert(s.tower_count == 1);
    assert(game_find_tower_at(&s, 0, 2) != NULL);
    assert(game_find_tower_at(&s, 0, 3) == NULL);

    /* occupied cell */
    assert(game_place_tower(&s, TOWER_ARROW, 0, 2, TARGET_FIRST, msg, sizeof(msg)) == 0);
    assert(s.gold == 130);

    /* not enough gold: Cannon (100) after spending down to 30 */
    assert(game_place_tower(&s, TOWER_CANNON, 0, 3, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(s.gold == 30);
    assert(game_place_tower(&s, TOWER_CANNON, 0, 4, TARGET_FIRST, msg, sizeof(msg)) == 0);
    assert(s.gold == 30);
    assert(s.tower_count == 2);
}

static void test_sell_and_refund(void) {
    GameState s;
    fresh_state(&s, 500);
    char msg[160];

    assert(game_place_tower(&s, TOWER_ARROW,  0, 0, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(game_place_tower(&s, TOWER_CANNON, 0, 1, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(game_place_tower(&s, TOWER_FROST,  0, 2, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(s.gold == 500 - 50 - 100 - 75);

    /* 70% refund: Cannon invested 100 -> 70 */
    int before = s.gold;
    assert(game_sell_tower(&s, 0, 1, msg, sizeof(msg)) == 1);
    assert(s.gold == before + 70);
    assert(s.grid[0][1] == CELL_EMPTY);
    assert(s.tower_count == 2);

    /* remaining towers still findable after the array shifted */
    assert(game_find_tower_at(&s, 0, 0)->type == TOWER_ARROW);
    assert(game_find_tower_at(&s, 0, 2)->type == TOWER_FROST);
    assert(game_find_tower_at(&s, 0, 1) == NULL);

    /* the freed cell can be built on again */
    assert(game_place_tower(&s, TOWER_ARROW, 0, 1, TARGET_FIRST, msg, sizeof(msg)) == 1);

    /* selling nothing fails and changes nothing */
    before = s.gold;
    assert(game_sell_tower(&s, 5, 5, msg, sizeof(msg)) == 0);
    assert(s.gold == before);
}

static void test_targeting_and_distance(void) {
    GameState s;
    fresh_state(&s, 200);
    char msg[160];

    assert(game_place_tower(&s, TOWER_ARROW, 0, 0, TARGET_FIRST, msg, sizeof(msg)) == 1);
    assert(game_set_tower_targeting(&s, 0, 0, TARGET_STRONGEST, msg, sizeof(msg)) == 1);
    assert(game_find_tower_at(&s, 0, 0)->targeting == TARGET_STRONGEST);
    assert(game_set_tower_targeting(&s, 9, 9, TARGET_NEAREST, msg, sizeof(msg)) == 0);

    assert(fabs(calc_distance(0, 0, 3, 4) - 5.0) < 1e-9);
    assert(fabs(calc_distance(2, 2, 2, 2)) < 1e-9);
}

int main(void) {
    RUN_TEST(test_default_map);
    RUN_TEST(test_cell_rules);
    RUN_TEST(test_custom_maps);
    RUN_TEST(test_invalid_map_files);
    RUN_TEST(test_placement_rules_and_gold);
    RUN_TEST(test_sell_and_refund);
    RUN_TEST(test_targeting_and_distance);
    printf("\nAll Member 1 tests passed!\n");
    return 0;
}

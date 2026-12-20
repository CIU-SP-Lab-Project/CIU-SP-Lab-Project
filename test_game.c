/* Full-game tests: init, waves, scoring, win/lose, storage, history, auto-play. */
#include <stdio.h>
#include <string.h>
#include "game.h"

static int tests_run = 0, tests_failed = 0;
#define CHECK(cond) do { tests_run++; if (!(cond)) { tests_failed++; \
    printf("  FAIL (line %d): %s\n", __LINE__, #cond); } } while (0)

#define TEST_SAVE "data/test_save.bin"
#define TEST_BAD  "data/test_bad.bin"
#define TEST_HIST "data/test_history.txt"

static void make_game(Game *g, Difficulty d) {
    char err[128] = "";
    int ok = game_init(g, d, NULL, 12345u, err, sizeof err);
    CHECK(ok);
}

static void suite_init(void) {
    Game g;
    char err[128] = "";
    int d;
    printf("[init] game_init and difficulty\n");
    for (d = 0; d < DIFF_COUNT; d++) {
        const DifficultySettings *ds = difficulty_settings((Difficulty)d);
        make_game(&g, (Difficulty)d);
        CHECK(g.gold == ds->start_gold && g.base_hp == ds->base_hp && g.max_base_hp == ds->base_hp);
        CHECK(g.state == STATE_PLAYING && g.waves_cleared == 0 && g.current_wave == 0);
    }
    CHECK(difficulty_settings(DIFF_EASY)->score_mult == 1);
    CHECK(difficulty_settings(DIFF_NORMAL)->score_mult == 2);
    CHECK(difficulty_settings(DIFF_HARD)->score_mult == 3);
    CHECK(!game_init(&g, (Difficulty)7, NULL, 1u, err, sizeof err));        /* invalid difficulty */
    CHECK(!game_init(&g, DIFF_NORMAL, "maps/nope.txt", 1u, err, sizeof err) && err[0] != '\0');
    CHECK(game_init(&g, DIFF_NORMAL, "maps/serpent_map.txt", 1u, err, sizeof err) && g.path_len == 29);
    CHECK(game_init(&g, DIFF_NORMAL, "maps/spiral_map.txt", 1u, err, sizeof err) && g.path_len == 58);
}

static void suite_waves(void) {
    Game g;
    int w, d, i, counts[ENEMY_TYPE_COUNT];
    printf("[waves] wave table, spawn queue, boss wave\n");

    CHECK(wave_def(0)->runners == 5 && wave_def(0)->soldiers == 2 && wave_def(0)->clear_bonus == 30);
    CHECK(wave_def(4)->spawn_interval == 1 && wave_def(4)->hp_pct == 175);
    CHECK(wave_def(5)->bosses == 2 && wave_def(5)->hp_pct == 200 && wave_def(5)->clear_bonus == 150);

    for (d = 0; d < DIFF_COUNT; d++) {
        make_game(&g, (Difficulty)d);
        for (w = 0; w < MAX_WAVES; w++) {
            const WaveDef *def = wave_def(w);
            g.current_wave = w;
            g.wave_active = 0;
            CHECK(wave_start(&g) == 1 && g.wave_active == 1);
            CHECK(wave_start(&g) == 0);                                      /* already running */
            memset(counts, 0, sizeof counts);
            for (i = 0; i < g.queue_len; i++) counts[g.spawn_queue[i]]++;
            CHECK(counts[ENEMY_RUNNER] == def->runners && counts[ENEMY_SOLDIER] == def->soldiers);
            CHECK(counts[ENEMY_TANK] == def->tanks && counts[ENEMY_BOSS] == def->bosses);
            CHECK(g.queue_len == def->runners + def->soldiers + def->tanks + def->bosses);
        }
        CHECK(counts[ENEMY_BOSS] == 2);                                      /* wave 6, every difficulty */
        CHECK(g.spawn_queue[g.queue_len - 1] == ENEMY_BOSS && g.spawn_queue[g.queue_len - 2] == ENEMY_BOSS);
    }

    make_game(&g, DIFF_NORMAL);
    g.current_wave = 1; wave_start(&g);
    CHECK(g.enemy_hp_pct == 115);
    make_game(&g, DIFF_HARD);
    g.current_wave = 5; wave_start(&g);
    CHECK(g.enemy_hp_pct == 250);                                           /* 2.00 x 1.25 */
    make_game(&g, DIFF_EASY);
    g.current_wave = MAX_WAVES; g.wave_active = 0;
    CHECK(wave_start(&g) == 0);                                              /* no wave 7 */
}

static void suite_scoring(void) {
    Game g;
    printf("[score] score formulas\n");
    make_game(&g, DIFF_NORMAL);
    g.kill_score = 500; g.wave_score = 2100; g.base_hp = 10; g.gold = 100; g.state = STATE_WON;
    game_finalize_score(&g);
    CHECK(g.victory_bonus == 10 * 50 + 100 * 2);                             /* HP x50 + gold x2 */
    CHECK(g.final_score == (500 + 2100 + 700) * 2);

    g.state = STATE_LOST;
    game_finalize_score(&g);
    CHECK(g.victory_bonus == 0 && g.final_score == (500 + 2100) * 2);        /* no victory bonus */

    make_game(&g, DIFF_HARD);
    g.kill_score = 100; g.wave_score = 100; g.state = STATE_LOST;
    game_finalize_score(&g);
    CHECK(g.final_score == 600);                                             /* x3 */
    make_game(&g, DIFF_EASY);
    g.kill_score = 100; g.wave_score = 100; g.state = STATE_LOST;
    game_finalize_score(&g);
    CHECK(g.final_score == 200);                                             /* x1 */

    /* kill score = reward + 10 : one Soldier = 18 + 10 */
    make_game(&g, DIFF_NORMAL);
    place_tower(&g, TOWER_ARROW, 4, 2);
    wave_start(&g);
    spawn_enemy_of_type(&g, ENEMY_SOLDIER, 100);
    g.enemies[0].path_index = 4; g.enemies[0].hp = 5;
    g.gold = 0;
    towers_attack(&g);
    CHECK(g.kill_score == 28 && g.gold == 18);
}

static void suite_wave_end(void) {
    Game g;
    TickResult r;
    printf("[waves] wave clear, win and loss conditions\n");

    /* wave counts as cleared only after ALL enemies are removed */
    make_game(&g, DIFF_NORMAL);
    wave_start(&g);
    g.queue_pos = g.queue_len;
    spawn_enemy_of_type(&g, ENEMY_TANK, 100);
    g.enemies[0].speed = 0; g.enemies[0].hp = 9999;
    r = wave_step_tick(&g);
    CHECK(r == TICK_RUNNING && g.waves_cleared == 0 && g.wave_active == 1);
    g.enemies[0].active = 0;
    g.gold = 0;
    r = wave_step_tick(&g);
    CHECK(r == TICK_WAVE_CLEARED && g.waves_cleared == 1 && g.current_wave == 1 && g.wave_active == 0);
    CHECK(g.gold == 30 && g.wave_score == 100);                              /* wave 1: 30g, 1 x 100 */
    CHECK(g.wave_log[0].done == 1 && g.wave_log[0].cleared == 1 && g.wave_log[0].gold == 30);
    CHECK(wave_step_tick(&g) == TICK_IDLE);                                  /* nothing running */

    /* second wave pays its own bonus */
    wave_start(&g);
    g.queue_pos = g.queue_len;
    g.gold = 0;
    wave_step_tick(&g);
    CHECK(g.waves_cleared == 2 && g.gold == 40 && g.wave_score == 100 + 200);

    /* loss: Base HP reaches zero */
    make_game(&g, DIFF_NORMAL);
    wave_start(&g);
    spawn_enemy_of_type(&g, ENEMY_RUNNER, 100);
    g.enemies[0].path_index = g.path_len - 2;
    g.base_hp = 1;
    r = wave_step_tick(&g);
    CHECK(r == TICK_GAME_LOST && g.state == STATE_LOST && g.base_hp == 0);
    CHECK(g.waves_cleared == 0 && g.wave_log[0].done == 1 && g.wave_log[0].cleared == 0);
    CHECK(wave_step_tick(&g) == TICK_GAME_LOST);

    /* win: all six waves cleared with Base HP > 0 */
    make_game(&g, DIFF_NORMAL);
    g.current_wave = 5; g.waves_cleared = 5; g.wave_score = 1500;
    wave_start(&g);
    g.queue_pos = g.queue_len;
    g.gold = 10;
    r = wave_step_tick(&g);
    CHECK(r == TICK_GAME_WON && g.state == STATE_WON && g.waves_cleared == 6);
    CHECK(g.gold == 160 && g.wave_score == 1500 + 600);
    CHECK(g.victory_bonus == g.base_hp * 50 + 160 * 2);
    CHECK(g.final_score == (g.kill_score + g.wave_score + g.victory_bonus) * 2);

    /* boundary: Base HP 1 left after the last wave is still a WIN */
    make_game(&g, DIFF_HARD);
    g.current_wave = 5; g.waves_cleared = 5; g.base_hp = 1;
    wave_start(&g);
    g.queue_pos = g.queue_len;
    CHECK(wave_step_tick(&g) == TICK_GAME_WON && g.base_hp == 1);
}

static int last_line_has(const char *path, const char *word) {
    FILE *fp = fopen(path, "r");
    char line[256], last[256] = "";
    if (!fp) return 0;
    while (fgets(line, sizeof line, fp)) strcpy(last, line);
    fclose(fp);
    return strstr(last, word) != NULL;
}

static void suite_storage(void) {
    Game g, g2;
    char err[128] = "";
    int i, before;
    FILE *fp;
    printf("[storage] save/load, corrupted files, history\n");
    storage_ensure_dir();
    remove(TEST_HIST);

    make_game(&g, DIFF_NORMAL);
    place_tower(&g, TOWER_ARROW, 4, 2);
    place_tower(&g, TOWER_FROST, 3, 2);
    wave_start(&g);
    for (i = 0; i < 8; i++) wave_step_tick(&g);
    CHECK(save_game_to(&g, TEST_SAVE));
    CHECK(load_game_from(&g2, TEST_SAVE, err, sizeof err));
    CHECK(g2.gold == g.gold && g2.base_hp == g.base_hp && g2.tick == g.tick);
    CHECK(g2.tower_count == g.tower_count && g2.enemy_count == g.enemy_count);
    CHECK(g2.wave_active == g.wave_active && g2.queue_pos == g.queue_pos && g2.path_len == g.path_len);
    CHECK(strcmp(g2.map_name, g.map_name) == 0);
    CHECK(memcmp(g.towers, g2.towers, sizeof(Tower) * (size_t)g.tower_count) == 0);
    CHECK(memcmp(g.enemies, g2.enemies, sizeof(Enemy) * (size_t)g.enemy_count) == 0);
    for (i = 0; i < 20; i++) { wave_step_tick(&g); wave_step_tick(&g2); }    /* same future after loading */
    CHECK(g.gold == g2.gold && g.kill_score == g2.kill_score && g.enemy_count == g2.enemy_count);

    CHECK(!load_game_from(&g2, "data/no_such_file.bin", err, sizeof err) && err[0] != '\0');
    fp = fopen(TEST_BAD, "wb"); fputs("this is not a save file at all, just text", fp); fclose(fp);
    CHECK(!load_game_from(&g2, TEST_BAD, err, sizeof err));
    save_game_to(&g, TEST_SAVE);                                              /* truncated save */
    fp = fopen(TEST_SAVE, "rb");
    { unsigned char buf[64]; size_t n = fread(buf, 1, sizeof buf, fp); fclose(fp);
      fp = fopen(TEST_BAD, "wb"); fwrite(buf, 1, n, fp); fclose(fp); }
    CHECK(!load_game_from(&g2, TEST_BAD, err, sizeof err));
    g2 = g; g2.tower_count = MAX_TOWERS + 5;                                  /* tampered values */
    save_game_to(&g2, TEST_BAD);
    CHECK(!load_game_from(&g2, TEST_BAD, err, sizeof err));
    g2 = g; g2.difficulty = (Difficulty)9;
    save_game_to(&g2, TEST_BAD);
    CHECK(!load_game_from(&g2, TEST_BAD, err, sizeof err));
    remove(TEST_BAD); remove(TEST_SAVE);

    /* history: only finished games are appended */
    make_game(&g, DIFF_NORMAL);
    before = history_count_lines(TEST_HIST);
    CHECK(history_append_to(&g, TEST_HIST) == 0);                             /* still playing */
    CHECK(history_count_lines(TEST_HIST) == before);
    g.state = STATE_WON; game_finalize_score(&g);
    CHECK(history_append_to(&g, TEST_HIST) == 1);
    CHECK(history_count_lines(TEST_HIST) == before + 1 && last_line_has(TEST_HIST, "WIN"));
    g.state = STATE_LOST; game_finalize_score(&g);
    CHECK(history_append_to(&g, TEST_HIST) == 1);
    CHECK(history_count_lines(TEST_HIST) == before + 2 && last_line_has(TEST_HIST, "LOSS"));
    remove(TEST_HIST);
}

/* ---- scripted player used by the integration tests ---- */
typedef struct { int r, c; TowerType t; } Spot;
static const Spot SPOTS[] = {
    {7,2,TOWER_ARROW},  {7,7,TOWER_ARROW},  {4,2,TOWER_ARROW},  {4,7,TOWER_ARROW},
    {6,3,TOWER_CANNON}, {6,6,TOWER_CANNON}, {2,7,TOWER_ARROW},  {2,2,TOWER_ARROW},
    {5,2,TOWER_FROST},  {5,7,TOWER_FROST},  {7,4,TOWER_ARROW},  {7,5,TOWER_ARROW},
    {3,7,TOWER_CANNON}, {3,2,TOWER_CANNON}, {6,2,TOWER_ARROW},  {6,7,TOWER_ARROW}
};

static void invest(Game *g) {
    size_t i;
    int pass, k;
    for (pass = 0; pass < 3; pass++) {
        for (k = 0; k < g->tower_count; k++) upgrade_tower(g, g->towers[k].row, g->towers[k].col);
        for (i = 0; i < sizeof SPOTS / sizeof SPOTS[0]; i++)
            place_tower(g, SPOTS[i].t, SPOTS[i].r, SPOTS[i].c);
    }
}

static GameState play_all(Game *g, int build) {
    int guard = 0;
    while (g->state == STATE_PLAYING && guard++ < 20) {
        if (build) invest(g);
        wave_start(g);
        wave_run_to_end(g, 3000);
    }
    return g->state;
}

static void suite_autoplay(void) {
    Game g;
    printf("[integration] full games\n");

    make_game(&g, DIFF_NORMAL);                          /* no towers: must lose */
    CHECK(play_all(&g, 0) == STATE_LOST && g.base_hp == 0 && g.final_score >= 0);

    make_game(&g, DIFF_NORMAL);                          /* sensible strategy: must win */
    CHECK(play_all(&g, 1) == STATE_WON);
    CHECK(g.waves_cleared == MAX_WAVES && g.base_hp > 0 && g.kills > 0 && g.final_score > 0);
    printf("   Normal auto-play: WIN, base HP %d, gold %d, final score %d\n", g.base_hp, g.gold, g.final_score);

    make_game(&g, DIFF_EASY);
    CHECK(play_all(&g, 1) == STATE_WON);
    printf("   Easy   auto-play: WIN, base HP %d, gold %d, final score %d\n", g.base_hp, g.gold, g.final_score);

    make_game(&g, DIFF_HARD);
    play_all(&g, 1);
    CHECK(g.state != STATE_PLAYING);
    printf("   Hard   auto-play: %s, waves %d/%d, base HP %d, final score %d\n",
           g.state == STATE_WON ? "WIN" : "LOSS", g.waves_cleared, MAX_WAVES, g.base_hp, g.final_score);
}

int main(void) {
    suite_init();
    suite_waves();
    suite_scoring();
    suite_wave_end();
    suite_storage();
    suite_autoplay();
    printf("\n%d checks, %d failed\n", tests_run, tests_failed);
    if (tests_failed == 0) { printf("All test suites passed!\n"); return 0; }
    return 1;
}

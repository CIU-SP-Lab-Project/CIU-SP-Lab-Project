/*
 * waves.c - MEMBER 3: wave table, game start, wave progression,
 * clear bonus and score calculation.
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "game.h"

/*                          run sol tnk boss intv  hp%  bonusGold */
static const WaveDef WAVE_TABLE[MAX_WAVES] = {
    { 5, 2, 0, 0, 2, 100,  30 },
    { 5, 5, 0, 0, 2, 115,  40 },
    { 4, 6, 2, 0, 2, 130,  50 },
    { 6, 7, 4, 0, 2, 150,  65 },
    { 8, 8, 6, 0, 1, 175,  80 },
    { 6, 6, 4, 2, 2, 200, 150 }      /* wave 6: boss wave (2 bosses, every difficulty) */
};

const WaveDef *wave_def(int index) {
    if (index < 0) index = 0;
    if (index >= MAX_WAVES) index = MAX_WAVES - 1;
    return &WAVE_TABLE[index];
}

void waves_init(Game *g) {
    memset(g->wave_log, 0, sizeof g->wave_log);
    g->current_wave = 0;
    g->waves_cleared = 0;
    g->wave_active = 0;
    g->tick = 0;
    g->wave_tick = 0;
    g->queue_len = 0;
    g->queue_pos = 0;
    g->enemy_count = 0;
    g->kills = 0;
    g->kill_score = 0;
    g->wave_score = 0;
    g->victory_bonus = 0;
    g->final_score = 0;
    g->state = STATE_PLAYING;
}

/* Start a new game. map_file == NULL or "" selects the built-in valley map.
   seed == 0 uses the clock. On failure the Game is zeroed and err is filled. */
int game_init(Game *g, Difficulty d, const char *map_file, unsigned int seed,
              char *err, size_t err_size) {
    const DifficultySettings *ds;

    if (!difficulty_valid((int)d)) {
        if (err && err_size) snprintf(err, err_size, "invalid difficulty");
        return 0;
    }
    memset(g, 0, sizeof *g);
    if (map_file != NULL && map_file[0] != '\0') {
        if (!map_load_file(g, map_file, err, err_size)) {
            memset(g, 0, sizeof *g);
            return 0;
        }
    } else {
        map_init_default(g);
    }
    ds = difficulty_settings(d);
    g->difficulty = d;
    g->gold = ds->start_gold;
    g->base_hp = ds->base_hp;
    g->max_base_hp = ds->base_hp;
    g->target_mode = TARGET_FIRST;
    waves_init(g);
    rng_seed(g, seed != 0u ? seed : (unsigned int)time(NULL));
    return 1;
}

/* Build the spawn queue for the current wave: runners, soldiers and tanks
   in random order, then the bosses last. */
int wave_start(Game *g) {
    const WaveDef *d;
    int n = 0, i, j;

    if (g->state != STATE_PLAYING || g->wave_active || g->current_wave >= MAX_WAVES) return 0;
    d = wave_def(g->current_wave);

    for (i = 0; i < d->runners;  i++) g->spawn_queue[n++] = ENEMY_RUNNER;
    for (i = 0; i < d->soldiers; i++) g->spawn_queue[n++] = ENEMY_SOLDIER;
    for (i = 0; i < d->tanks;    i++) g->spawn_queue[n++] = ENEMY_TANK;
    for (i = n - 1; i > 0; i--) {                    /* Fisher-Yates shuffle */
        EnemyType tmp;
        j = rng_range(g, 0, i);
        tmp = g->spawn_queue[i];
        g->spawn_queue[i] = g->spawn_queue[j];
        g->spawn_queue[j] = tmp;
    }
    for (i = 0; i < d->bosses; i++) g->spawn_queue[n++] = ENEMY_BOSS;

    g->queue_len = n;
    g->queue_pos = 0;
    g->wave_tick = 0;
    g->spawn_interval = d->spawn_interval;
    g->enemy_hp_pct = d->hp_pct * difficulty_settings(g->difficulty)->enemy_hp_pct / 100;
    g->wave_active = 1;
    return 1;
}

static void record_wave(Game *g, int index, int cleared) {
    WaveRecord *r = &g->wave_log[index];
    r->done = 1;
    r->cleared = cleared;
    r->base_hp = g->base_hp;
    r->gold = g->gold;
    r->score = g->kill_score + g->wave_score;
}

/* One simulation tick. Combat is done by Member 2's combat_step();
   this function adds the wave-end, bonus and win/lose logic. */
TickResult wave_step_tick(Game *g) {
    if (g->state == STATE_WON)  return TICK_GAME_WON;
    if (g->state == STATE_LOST) return TICK_GAME_LOST;
    if (!g->wave_active)        return TICK_IDLE;

    g->tick++;
    g->wave_tick++;
    combat_step(g);

    if (g->base_hp <= 0) {                               /* LOSS: immediately */
        g->base_hp = 0;
        g->wave_active = 0;
        g->state = STATE_LOST;
        if (g->current_wave < MAX_WAVES) record_wave(g, g->current_wave, 0);
        game_finalize_score(g);
        return TICK_GAME_LOST;
    }

    /* the wave ends only when everything is spawned AND all enemies are gone */
    if (g->queue_pos >= g->queue_len && g->enemy_count == 0) {
        int idx = g->current_wave;
        gold_add(g, wave_def(idx)->clear_bonus);
        g->wave_score += (idx + 1) * 100;                /* wave number x 100 */
        g->waves_cleared++;
        g->current_wave++;
        g->wave_active = 0;
        record_wave(g, idx, 1);
        if (g->waves_cleared >= MAX_WAVES) {             /* WIN: all six waves */
            g->state = STATE_WON;
            game_finalize_score(g);
            return TICK_GAME_WON;
        }
        return TICK_WAVE_CLEARED;
    }
    return TICK_RUNNING;
}

/* Run ticks until the wave ends, the game ends or max_ticks is reached. */
TickResult wave_run_to_end(Game *g, int max_ticks) {
    TickResult r = TICK_IDLE;
    int i;
    for (i = 0; i < max_ticks; i++) {
        r = wave_step_tick(g);
        if (r != TICK_RUNNING) break;
    }
    return r;
}

/* Final score = (kill score + wave-clear score + victory bonuses) x difficulty.
   Victory bonuses (only on a WIN): Base HP x 50 and remaining gold x 2. */
void game_finalize_score(Game *g) {
    int raw = g->kill_score + g->wave_score;
    g->victory_bonus = 0;
    if (g->state == STATE_WON) g->victory_bonus = g->base_hp * 50 + g->gold * 2;
    g->final_score = (raw + g->victory_bonus) * difficulty_settings(g->difficulty)->score_mult;
}

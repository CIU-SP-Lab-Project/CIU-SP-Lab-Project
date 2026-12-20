/*
 * storage.c - MEMBER 3: save/load (binary), history file, progress report.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "game.h"

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#include <sys/types.h>
#define MAKE_DIR(p) mkdir((p), 0755)
#endif

typedef struct { char magic[4]; unsigned int version; unsigned int game_size; } SaveHeader;
#define SAVE_VERSION 1u

static void set_err(char *err, size_t n, const char *msg) {
    if (err != NULL && n > 0) snprintf(err, n, "%s", msg);
}

int storage_ensure_dir(void) {
    MAKE_DIR(DATA_DIR);          /* fails harmlessly when it already exists */
    return 1;
}

/* ---------------- save / load ---------------- */
int save_game_to(const Game *g, const char *path) {
    FILE *fp;
    SaveHeader h;
    size_t ok;

    storage_ensure_dir();
    fp = fopen(path, "wb");
    if (fp == NULL) return 0;
    memcpy(h.magic, "TDG1", 4);
    h.version = SAVE_VERSION;
    h.game_size = (unsigned int)sizeof(Game);
    ok = fwrite(&h, sizeof h, 1, fp);
    if (ok == 1) ok = fwrite(g, sizeof *g, 1, fp);
    if (fclose(fp) != 0) ok = 0;
    return ok == 1;
}

/* Reject files whose values could crash the game (indexes, counts, enums). */
static int validate_game(const Game *g) {
    int i;
    if (!difficulty_valid((int)g->difficulty)) return 0;
    if ((int)g->target_mode < 0 || (int)g->target_mode > (int)TARGET_NEAREST) return 0;
    if ((int)g->state < 0 || (int)g->state > (int)STATE_LOST) return 0;
    if (g->path_len < 2 || g->path_len > MAX_PATH) return 0;
    for (i = 0; i < g->path_len; i++)
        if (!map_in_bounds(g->path[i].row, g->path[i].col)) return 0;
    if (g->tower_count < 0 || g->tower_count > MAX_TOWERS) return 0;
    for (i = 0; i < g->tower_count; i++) {
        const Tower *t = &g->towers[i];
        if ((int)t->type < 0 || (int)t->type >= TOWER_TYPE_COUNT) return 0;
        if (!map_in_bounds(t->row, t->col)) return 0;
        if (t->level < 1 || t->level > MAX_LEVEL) return 0;
    }
    if (g->enemy_count < 0 || g->enemy_count > MAX_ENEMIES) return 0;
    for (i = 0; i < g->enemy_count; i++) {
        const Enemy *e = &g->enemies[i];
        if ((int)e->type < 0 || (int)e->type >= ENEMY_TYPE_COUNT) return 0;
        if (e->path_index < 0 || e->path_index >= g->path_len) return 0;
    }
    if (g->current_wave < 0 || g->current_wave > MAX_WAVES) return 0;
    if (g->waves_cleared < 0 || g->waves_cleared > MAX_WAVES) return 0;
    if (g->queue_len < 0 || g->queue_len > MAX_WAVE_ENEMIES) return 0;
    if (g->queue_pos < 0 || g->queue_pos > g->queue_len) return 0;
    for (i = 0; i < g->queue_len; i++)
        if ((int)g->spawn_queue[i] < 0 || (int)g->spawn_queue[i] >= ENEMY_TYPE_COUNT) return 0;
    if (g->gold < 0 || g->base_hp < 0) return 0;
    return 1;
}

int load_game_from(Game *g, const char *path, char *err, size_t err_size) {
    FILE *fp = fopen(path, "rb");
    SaveHeader h;
    Game tmp;

    if (fp == NULL) { set_err(err, err_size, "no save file found"); return 0; }
    if (fread(&h, sizeof h, 1, fp) != 1 || memcmp(h.magic, "TDG1", 4) != 0 ||
        h.version != SAVE_VERSION || h.game_size != (unsigned int)sizeof(Game)) {
        fclose(fp);
        set_err(err, err_size, "save file is damaged or from another version");
        return 0;
    }
    if (fread(&tmp, sizeof tmp, 1, fp) != 1) {
        fclose(fp);
        set_err(err, err_size, "save file is incomplete");
        return 0;
    }
    fclose(fp);
    if (!validate_game(&tmp)) { set_err(err, err_size, "save file contains invalid data"); return 0; }
    *g = tmp;
    return 1;
}

int save_game(const Game *g)                          { return save_game_to(g, SAVE_FILE); }
int load_game(Game *g, char *err, size_t err_size)    { return load_game_from(g, SAVE_FILE, err, err_size); }

/* ---------------- history ---------------- */
int history_append_to(const Game *g, const char *path) {
    FILE *fp;
    char stamp[32];
    time_t now = time(NULL);
    struct tm *lt;

    if (g->state == STATE_PLAYING) return 0;          /* only finished games */
    storage_ensure_dir();
    fp = fopen(path, "a");
    if (fp == NULL) return 0;
    lt = localtime(&now);
    if (lt == NULL || strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M", lt) == 0)
        snprintf(stamp, sizeof stamp, "unknown-time");
    fprintf(fp, "%s | %s | %s | %d/%d | HP %d | gold %d | score %d | %s\n",
            stamp, g->map_name, difficulty_name(g->difficulty), g->waves_cleared, MAX_WAVES,
            g->base_hp, g->gold, g->final_score, g->state == STATE_WON ? "WIN" : "LOSS");
    return fclose(fp) == 0;
}

int history_append(const Game *g) { return history_append_to(g, HISTORY_FILE); }

int history_count_lines(const char *path) {
    FILE *fp = fopen(path, "r");
    int ch, n = 0;
    if (fp == NULL) return 0;
    while ((ch = fgetc(fp)) != EOF) if (ch == '\n') n++;
    fclose(fp);
    return n;
}

void history_show(FILE *out, const char *path) {
    FILE *fp = fopen(path, "r");
    char line[256];
    int n = 0;
    if (fp == NULL) { fprintf(out, "No games in history yet.\n"); return; }
    fprintf(out, "\nGame history (date | map | difficulty | waves | base HP | gold | score | result)\n");
    while (fgets(line, sizeof line, fp) != NULL) fprintf(out, "%2d. %s", ++n, line);
    fclose(fp);
    if (n == 0) fprintf(out, "No games in history yet.\n");
}

/* ---------------- progress report (matches the report template) ---------------- */
void report_print(const Game *g, FILE *out) {
    int i;
    fprintf(out, "\nTower Defense progress report\n");
    fprintf(out, "Map: %s | Difficulty: %s\n\n", g->map_name, difficulty_name(g->difficulty));
    fprintf(out, "Wave | Run Sol Tnk Bos | HP mult | Base HP | Gold | Score | Result\n");
    for (i = 0; i < MAX_WAVES; i++) {
        const WaveDef *d = wave_def(i);
        const WaveRecord *r = &g->wave_log[i];
        fprintf(out, "%4d | %3d %3d %3d %3d | %d.%02dx   | ", i + 1, d->runners, d->soldiers,
                d->tanks, d->bosses, d->hp_pct / 100, d->hp_pct % 100);
        if (r->done) fprintf(out, "%7d | %4d | %5d | %s\n", r->base_hp, r->gold, r->score,
                             r->cleared ? "Cleared" : "Failed");
        else         fprintf(out, "%7s | %4s | %5s | %s\n", "-", "-", "-", "not played");
    }
    fprintf(out, "\nKills: %d | Kill score: %d | Wave-clear score: %d | Victory bonus: %d\n",
            g->kills, g->kill_score, g->wave_score, g->victory_bonus);
    fprintf(out, "Waves cleared: %d/%d | Base HP: %d | Gold: %d | Final score: %d\n",
            g->waves_cleared, MAX_WAVES, g->base_hp, g->gold, g->final_score);
    fprintf(out, "Overall result: %s\n",
            g->state == STATE_WON ? "WIN" : g->state == STATE_LOST ? "LOSS" : "INCOMPLETE");
}

int report_save(const Game *g) {
    FILE *fp;
    storage_ensure_dir();
    fp = fopen(REPORT_FILE, "w");
    if (fp == NULL) return 0;
    report_print(g, fp);
    return fclose(fp) == 0;
}

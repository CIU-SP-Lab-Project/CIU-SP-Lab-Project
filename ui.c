/*
 * ui.c - SHARED: menus, prompts and screens (no game logic here).
 */
#include <stdio.h>
#include <string.h>
#include "game.h"

int ui_read_line(char *buf, size_t n) {
    size_t len;
    if (fgets(buf, (int)n, stdin) == NULL) return 0;
    if (strchr(buf, '\n') == NULL) {                 /* line longer than buffer: drop the rest */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) { }
    }
    len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) buf[--len] = '\0';
    return 1;
}

void ui_print_banner(void) {
    printf("\n=====================================\n");
    printf("   TOWER DEFENSE STRATEGY GAME (C)\n");
    printf("   CSE 0613 111L - CIU\n");
    printf("=====================================\n");
}

void ui_print_help(void) {
    printf("\nCommands:\n");
    printf("  place <A|C|F> <row> <col>   build Arrow / Cannon / Frost tower\n");
    printf("  upgrade <row> <col>         upgrade a tower (level 1 to 3)\n");
    printf("  sell <row> <col>            sell a tower (%d%% refund)\n", SELL_REFUND_PCT);
    printf("  target <first|strong|near>  tower targeting strategy\n");
    printf("  start                       start the next wave\n");
    printf("  next [n]                    run n ticks (default 1; starts a wave if needed)\n");
    printf("  run                         run the current wave to its end\n");
    printf("  towers | wave | status | map | report | history\n");
    printf("  save | help | quit\n");
}

void ui_print_tower_table(void) {
    int i;
    printf("\nTower    Cost  Damage  Range  Reload  Special\n");
    for (i = 0; i < TOWER_TYPE_COUNT; i++) {
        const TowerStats *s = tower_stats((TowerType)i);
        const char *special = (i == TOWER_CANNON) ? "area damage" :
                              (i == TOWER_FROST)  ? "slows enemies" : "-";
        printf("%c %-7s %4d  %6d  %5d  %6d  %s\n", s->symbol, s->name, s->cost,
               s->damage, s->range, s->reload, special);
    }
}

const char *ui_target_name(TargetMode m) {
    switch (m) {
        case TARGET_FIRST:     return "first";
        case TARGET_STRONGEST: return "strongest";
        case TARGET_NEAREST:   return "nearest";
    }
    return "first";
}

void ui_print_status(const Game *g) {
    printf("Gold: %d | Base HP: %d/%d | Waves cleared: %d/%d | Score: %d | %s | Target: %s | Towers: %d\n",
           g->gold, g->base_hp, g->max_base_hp, g->waves_cleared, MAX_WAVES,
           g->kill_score + g->wave_score, difficulty_name(g->difficulty),
           ui_target_name(g->target_mode), g->tower_count);
}

void ui_print_wave_preview(const Game *g) {
    const WaveDef *d;
    if (g->current_wave >= MAX_WAVES) { printf("All waves are finished.\n"); return; }
    d = wave_def(g->current_wave);
    printf("Wave %d%s: %d runners, %d soldiers, %d tanks, %d bosses | HP x%d.%02d | clear bonus %dg\n",
           g->current_wave + 1, g->wave_active ? " (running)" : " (next)", d->runners, d->soldiers,
           d->tanks, d->bosses, d->hp_pct / 100, d->hp_pct % 100, d->clear_bonus);
}

void ui_print_game_over(const Game *g) {
    printf("\n=========== GAME OVER: YOU %s ===========\n", g->state == STATE_WON ? "WIN" : "LOSE");
    printf("Waves cleared    : %d/%d\n", g->waves_cleared, MAX_WAVES);
    printf("Kills            : %d (kill score %d)\n", g->kills, g->kill_score);
    printf("Wave-clear score : %d\n", g->wave_score);
    printf("Victory bonus    : %d (Base HP x50 + gold x2, only on a win)\n", g->victory_bonus);
    printf("Difficulty       : %s (x%d)\n", difficulty_name(g->difficulty),
           difficulty_settings(g->difficulty)->score_mult);
    printf("FINAL SCORE      : %d\n", g->final_score);
}

int ui_choose_difficulty(Difficulty *out) {
    char line[64];
    int v = 0;
    for (;;) {
        printf("Difficulty (1=Easy 2=Normal 3=Hard): ");
        if (!ui_read_line(line, sizeof line)) return 0;
        if (sscanf(line, "%d", &v) == 1 && v >= 1 && v <= 3) { *out = (Difficulty)(v - 1); return 1; }
        printf("Invalid choice. Enter 1, 2 or 3.\n");
    }
}

/* out = "" selects the built-in valley map, otherwise a map file path */
int ui_choose_map(char *out, size_t n) {
    char line[128];
    int v = 0;
    for (;;) {
        printf("Map (1=Valley 2=Serpent 3=Spiral 4=Custom file): ");
        if (!ui_read_line(line, sizeof line)) return 0;
        if (sscanf(line, "%d", &v) != 1 || v < 1 || v > 4) { printf("Invalid choice. Enter 1-4.\n"); continue; }
        if (v == 1) { out[0] = '\0'; return 1; }
        if (v == 2) { snprintf(out, n, "maps/serpent_map.txt"); return 1; }
        if (v == 3) { snprintf(out, n, "maps/spiral_map.txt");  return 1; }
        printf("Map file path: ");
        if (!ui_read_line(line, sizeof line)) return 0;
        snprintf(out, n, "%s", line);
        return 1;
    }
}

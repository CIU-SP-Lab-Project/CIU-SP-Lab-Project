/*
 * main.c - SHARED: main menu and in-game command loop.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "game.h"

static void show_all(const Game *g) { map_print(g); ui_print_status(g); }

static void cmd_place(Game *g, const char *line) {
    char t;
    int r, c;
    TowerType type;
    PlaceResult res;

    if (sscanf(line, "%*s %c %d %d", &t, &r, &c) != 3) { printf("Usage: place <A|C|F> <row> <col>\n"); return; }
    if (!tower_type_from_char(t, &type)) { printf("Unknown tower type '%c' (use A, C or F).\n", t); return; }
    res = place_tower(g, type, r, c);
    if (res == PLACE_OK) {
        printf("Placed %s tower at (%d,%d). Gold left: %d\n", tower_name(type), r, c, g->gold);
        map_print(g);
    } else if (res == PLACE_NO_GOLD) {
        printf("Cannot place: not enough gold (need %d, have %d).\n", tower_stats(type)->cost, g->gold);
    } else {
        printf("Cannot place: %s.\n", place_result_text(res));
    }
}

static void cmd_upgrade(Game *g, const char *line) {
    int r, c, idx, cost;
    UpgradeResult res;
    if (sscanf(line, "%*s %d %d", &r, &c) != 2) { printf("Usage: upgrade <row> <col>\n"); return; }
    idx = tower_index_at(g, r, c);
    cost = (idx >= 0) ? upgrade_cost(&g->towers[idx]) : -1;
    res = upgrade_tower(g, r, c);
    if (res == UPG_OK) {
        const Tower *t = &g->towers[idx];
        printf("Upgraded to level %d (damage %d, range %d). Gold left: %d\n", t->level, t->damage, t->range, g->gold);
    } else if (res == UPG_NO_GOLD) {
        printf("Cannot upgrade: not enough gold (need %d, have %d).\n", cost, g->gold);
    } else {
        printf("Cannot upgrade: %s.\n", upgrade_result_text(res));
    }
}

static void cmd_sell(Game *g, const char *line) {
    int r, c, refund;
    if (sscanf(line, "%*s %d %d", &r, &c) != 2) { printf("Usage: sell <row> <col>\n"); return; }
    refund = sell_tower(g, r, c);
    if (refund < 0) printf("There is no tower at (%d,%d).\n", r, c);
    else printf("Tower sold for %d gold. Gold now: %d\n", refund, g->gold);
}

static void cmd_target(Game *g, const char *line) {
    char word[24];
    if (sscanf(line, "%*s %23s", word) != 1) { printf("Usage: target <first|strong|near>\n"); return; }
    if (strncmp(word, "first", 5) == 0)        g->target_mode = TARGET_FIRST;
    else if (strncmp(word, "strong", 6) == 0)  g->target_mode = TARGET_STRONGEST;
    else if (strncmp(word, "near", 4) == 0)    g->target_mode = TARGET_NEAREST;
    else { printf("Unknown mode. Use first, strong or near.\n"); return; }
    printf("Targeting: %s\n", ui_target_name(g->target_mode));
}

static int begin_wave_if_needed(Game *g) {
    if (g->wave_active) return 1;
    if (!wave_start(g)) { printf("No more waves to start.\n"); return 0; }
    printf("\n--- Wave %d starting ---\n", g->current_wave + 1);
    ui_print_wave_preview(g);
    return 1;
}

static void report_tick(const Game *g, TickResult r) {
    if (r == TICK_WAVE_CLEARED) {
        printf("*** Wave %d cleared! Bonus gold +%d, wave score +%d ***\n", g->waves_cleared,
               wave_def(g->waves_cleared - 1)->clear_bonus, g->waves_cleared * 100);
    }
}

static void cmd_next(Game *g, const char *line) {
    int n = 1, i;
    TickResult r = TICK_IDLE;
    if (sscanf(line, "%*s %d", &n) != 1) n = 1;
    if (n < 1) n = 1;
    if (n > 500) n = 500;
    if (!begin_wave_if_needed(g)) return;
    for (i = 0; i < n; i++) {
        r = wave_step_tick(g);
        if (r != TICK_RUNNING) break;
    }
    report_tick(g, r);
    show_all(g);
}

static void cmd_run(Game *g) {
    TickResult r;
    if (!begin_wave_if_needed(g)) return;
    r = wave_run_to_end(g, 5000);
    report_tick(g, r);
    show_all(g);
}

static void play_game(Game *g) {
    char line[128], cmd[24];
    int quit = 0, i;

    ui_print_help();
    ui_print_tower_table();
    show_all(g);
    ui_print_wave_preview(g);

    while (!quit && g->state == STATE_PLAYING) {
        printf("\n> ");
        if (!ui_read_line(line, sizeof line)) break;
        if (sscanf(line, "%23s", cmd) != 1) continue;
        for (i = 0; cmd[i]; i++) cmd[i] = (char)tolower((unsigned char)cmd[i]);

        if      (strcmp(cmd, "place") == 0)   cmd_place(g, line);
        else if (strcmp(cmd, "upgrade") == 0) cmd_upgrade(g, line);
        else if (strcmp(cmd, "sell") == 0)    cmd_sell(g, line);
        else if (strcmp(cmd, "target") == 0)  cmd_target(g, line);
        else if (strcmp(cmd, "start") == 0)   { if (g->wave_active) printf("A wave is already running.\n"); else begin_wave_if_needed(g); }
        else if (strcmp(cmd, "next") == 0)    cmd_next(g, line);
        else if (strcmp(cmd, "run") == 0)     cmd_run(g);
        else if (strcmp(cmd, "towers") == 0)  ui_print_tower_table();
        else if (strcmp(cmd, "wave") == 0)    ui_print_wave_preview(g);
        else if (strcmp(cmd, "status") == 0)  ui_print_status(g);
        else if (strcmp(cmd, "map") == 0)     map_print(g);
        else if (strcmp(cmd, "history") == 0) history_show(stdout, HISTORY_FILE);
        else if (strcmp(cmd, "report") == 0)  { report_print(g, stdout); printf("%s\n", report_save(g) ? "(saved to " REPORT_FILE ")" : "(could not save report)"); }
        else if (strcmp(cmd, "save") == 0)    printf("%s\n", save_game(g) ? "Game saved to " SAVE_FILE : "Could not save the game.");
        else if (strcmp(cmd, "help") == 0)    ui_print_help();
        else if (strcmp(cmd, "quit") == 0) {
            printf("Save before quitting? (y/n): ");
            if (ui_read_line(line, sizeof line) && (line[0] == 'y' || line[0] == 'Y'))
                printf("%s\n", save_game(g) ? "Game saved." : "Could not save the game.");
            quit = 1;
        }
        else printf("Invalid command '%s'. Type 'help'.\n", cmd);
    }

    if (g->state != STATE_PLAYING) {
        ui_print_game_over(g);
        if (history_append(g)) printf("Result saved to %s\n", HISTORY_FILE);
        else printf("Could not write %s\n", HISTORY_FILE);
        report_save(g);
    }
}

int main(void) {
    char line[64], err[128], map_path[128];
    Difficulty d;
    Game game;
    int choice;

    ui_print_banner();
    for (;;) {
        printf("\n1) New game  2) Load game  3) History  4) Quit\nChoice: ");
        if (!ui_read_line(line, sizeof line)) break;
        if (sscanf(line, "%d", &choice) != 1) { printf("Please enter 1-4.\n"); continue; }

        if (choice == 1) {
            if (!ui_choose_difficulty(&d) || !ui_choose_map(map_path, sizeof map_path)) break;
            if (!game_init(&game, d, map_path, 0u, err, sizeof err)) { printf("Could not start: %s\n", err); continue; }
            play_game(&game);
        } else if (choice == 2) {
            if (!load_game(&game, err, sizeof err)) { printf("Could not load: %s\n", err); continue; }
            printf("Game loaded.\n");
            play_game(&game);
        } else if (choice == 3) {
            history_show(stdout, HISTORY_FILE);
        } else if (choice == 4) {
            break;
        } else {
            printf("Please enter 1-4.\n");
        }
    }
    printf("Goodbye!\n");
    return 0;
}

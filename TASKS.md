# Task distribution (Tower Defense, CSE 0613 111L)

## Member 1: map, tower placement, resources (branch feature/map-towers-resources)
map_init_default, map_load_file, build_path, map_print, map_is_path,
place_tower, sell_tower, gold_can_afford, gold_spend, gold_add, tower_in_range

## Member 2: enemies, movement, attacks (branch feature/enemies-combat)
enemy_stats, rng_seed, rng_next, rng_range, spawn_enemy_of_type, spawn_scheduled_enemy,
select_target, enemies_move, towers_attack, compact_inactive_enemies, combat_step

## Member 3: waves, score, upgrades, files (branch feature/waves-score-files)
upgrade_tower, upgrade_cost, difficulty_settings, game_init, wave_start, wave_step_tick,
wave_run_to_end, game_finalize_score, save_game, load_game, history_append, report_print

## Shared (final integration PR, Member 3)
ui.c, main.c, tests/test_game.c, README.md

## Everyone
Integration, testing, debugging, report, demo. Each member must be able to explain the whole project in the viva.

# Member3: waves, score, upgrades, files

Folder branch_1_feature-waves-score-files/ = your own PR.
Folder branch_2_integration/ = the last integration PR (after Member 1 and 2 are merged).
These files  need game.h, map.c, tower.c (Member 1) and enemy.c, combat.c (Member 2).

## PR 1: feature/waves-score-files
Wait until Member 1's PR #1 is merged. Then:

    git checkout main
    git pull origin main
    git checkout -b feature/waves-score-files

Copy upgrade.c, difficulty.c, waves.c, storage.c into the repo's src/ folder.
Quick compile check of your files (works before Member 2 merges):

    mkdir build
    gcc -Wall -Wextra -std=c99 -Iinclude -c src/upgrade.c -o build/upgrade.o
    gcc -Wall -Wextra -std=c99 -Iinclude -c src/difficulty.c -o build/difficulty.o
    gcc -Wall -Wextra -std=c99 -Iinclude -c src/waves.c -o build/waves.o
    gcc -Wall -Wextra -std=c99 -Iinclude -c src/storage.c -o build/storage.o

Commit by file name (never git add .):

    git add src/upgrade.c src/difficulty.c
    git commit -m "Add tower upgrade costs and difficulty names"
    git add src/storage.c
    git commit -m "Add save/load game and history file handling"
    git add src/waves.c
    git commit -m "Add wave progression, clear bonus and score calculation"
    git push -u origin feature/waves-score-files

Open the Pull Request (base: main), choose both teammates as reviewers.

## PR 2: integration (after Member 1 and Member 2 are merged)

    git checkout main
    git pull origin main
    git checkout -b feature/integration-ui-main

Copy src/ui.c, src/main.c, tests/test_game.c, README.md, TASKS.md from branch_2_integration/.
Fill in the names and rolls in README.md and TASKS.md. Then:

    build.bat                      (or: make)
    build\test_game.exe            (expect: All test suites passed!)
    build\tower_defense.exe        (play a wave, place, upgrade, sell, save, load)

    git add src/ui.c
    git commit -m "Add menus, prompts and game screens"
    git add src/main.c
    git commit -m "Add main menu and in-game command loop"
    git add tests/test_game.c
    git commit -m "Add full-game tests: waves, scoring, save/load, history"
    git add README.md TASKS.md
    git commit -m "Add README and task distribution"
    git push -u origin feature/integration-ui-main

## What each function does (know this for the viva)
| File | Function | Purpose |
|---|---|---|
| upgrade.c | upgrade_cost | half of the tower price x current level; -1 at level 3 |
| upgrade.c | upgrade_tower | checks tower exists, not max level, enough gold; then +50% damage, level 3 gives +1 range |
| difficulty.c | difficulty_settings | table of start gold, base HP, enemy HP %, score multiplier |
| waves.c | wave_def | the 6-wave table (counts, spawn interval, HP multiplier, clear bonus) |
| waves.c | game_init | resets Game, loads map, applies difficulty, seeds the random generator |
| waves.c | wave_start | builds the spawn queue: shuffle (Fisher-Yates), bosses last |
| waves.c | wave_step_tick | one tick: combat_step, then loss check, then wave-clear check |
| waves.c | game_finalize_score | (kills + wave-clear + victory bonus) x difficulty |
| storage.c | save_game_to / load_game_from | binary header + whole Game struct; validate_game rejects bad data |
| storage.c | history_append_to | appends one line per finished game (file mode "a") |
| storage.c | report_print | prints the wave progress table for the report |

## Likely viva questions
1. Why is Base HP checked before the wave-clear check? A loss happens immediately when Base HP reaches 0, even if the last enemy dies in the same tick.
2. When is a wave cleared? When every enemy in the queue has spawned (queue_pos >= queue_len) AND no enemy is alive (enemy_count == 0).
3. How is the final score calculated? Kill = reward + 10, wave clear = wave number x 100, win only: Base HP x 50 + gold x 2; the sum times Easy 1 / Normal 2 / Hard 3.
4. Why can the whole Game struct be written with fwrite? It has no pointers, only arrays and numbers.
5. Why validate_game after loading? A damaged or edited file could hold a bad index or count and crash the game.
6. Why a seed for rand? Same seed gives the same game, so tests are repeatable.
7. Why history file mode "a"? Append keeps old games and adds the new one at the end.
8. Why is the spawn queue shuffled? To mix enemy types; bosses are added after the shuffle so they always come last.

## Honest note
Read every function before you commit it. The instructor can ask you to change a function in the viva, and the Git marks (5) are for work you can explain.

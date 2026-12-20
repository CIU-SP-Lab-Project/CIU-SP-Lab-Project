# Tower Defense Strategy Game (C)

CSE 0613 111L - Structured Programming Lab, CIU, Autumn'26
Project 2: Tower Defense Strategy Game. Console / ASCII, written in C99.

Repository: https://github.com/CIU-SP-Lab-Project/CIU-SP-Lab-Project

## Team
| Member | Name | Roll | Files |
|---|---|---|---|
| 1 | Suravi Barua | 26202002 | include/game.h, src/map.c, src/tower.c, maps/, tests/test_member1.c, tests/stub_enemy.c, build scripts |
| 2 | | | src/enemy.c, src/combat.c, tests/test_member2.c |
| 3 | | | src/upgrade.c, src/difficulty.c, src/waves.c, src/storage.c |
| Shared | | | src/ui.c, src/main.c, tests/test_game.c, README.md |

## Build and run
Linux / macOS / Git Bash with make:
```
make            (builds build/tower_defense)
make run
make test       (runs all three test programs)
```
Windows (MinGW-w64 gcc):
```
build.bat
build\tower_defense.exe
build\test_game.exe
test_m1.bat     (Member 1 tests)
test_m2.bat     (Member 2 tests)
```
Run the program from the repository root, because maps are read from `maps/` and data is written to `data/`.

## Game rules
- 10 x 10 grid, an enemy path from entry `S` to base `B`. Towers go on `.` cells only.
- Towers: Arrow (cheap, fast), Cannon (area damage, slow reload), Frost (slows enemies). Upgrade to level 3, sell for 70%.
- Six waves, wave 6 is the boss wave (2 bosses on every difficulty).
- WIN: all six waves cleared and Base HP above zero. LOSS: Base HP reaches zero.

| Wave | Runners | Soldiers | Tanks | Bosses | Spawn interval | HP | Clear bonus |
|---|---|---|---|---|---|---|---|
| 1 | 5 | 2 | 0 | 0 | 2 ticks | 1.00x | 30g |
| 2 | 5 | 5 | 0 | 0 | 2 ticks | 1.15x | 40g |
| 3 | 4 | 6 | 2 | 0 | 2 ticks | 1.30x | 50g |
| 4 | 6 | 7 | 4 | 0 | 2 ticks | 1.50x | 65g |
| 5 | 8 | 8 | 6 | 0 | 1 tick | 1.75x | 80g |
| 6 | 6 | 6 | 4 | 2 | 2 ticks | 2.00x | 150g |

Kill rewards (gold): Runner 12, Soldier 18, Tank 32, Boss 120.

## Scoring
- Each kill: enemy reward + 10 score.
- Each cleared wave: wave number x 100.
- On a win only: Base HP x 50 and remaining gold x 2.
- Final score = (kills + wave-clear + victory bonuses) x difficulty (Easy 1x, Normal 2x, Hard 3x).

## Commands
```
place <A|C|F> <row> <col>    upgrade <row> <col>    sell <row> <col>
target <first|strong|near>   start   next [n]   run
towers  wave  status  map  report  history  save  help  quit
```
`next [n]` runs n ticks (starts a wave if none is running). `run` plays the whole wave.
`report` prints the wave progress table (same columns as the progress report) and writes `data/report.txt`.

## Files written at run time (data/, not committed)
- `data/savegame.bin`: binary save (header + full game state, validated on load)
- `data/history.txt`: one line per finished game
- `data/report.txt`: wave progress report

## Custom maps
`maps/*.txt`: exactly 10 lines of 10 characters. `.` build, `#` path, one `S`, one `B`.
The path must be one unbranching line from S to B, with a gap between path parts.
Included: `serpent_map.txt`, `spiral_map.txt`. The built-in default map is "valley".

## Tests
- `test_member1`: map, map files, placement, selling, gold, range
- `test_member2`: spawning, movement, targeting, attacks, kills, random helpers
- `test_game`: init, waves, scoring, win/loss, save/load, history, full auto-played games

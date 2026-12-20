#ifndef GAME_H
#define GAME_H

#include <stddef.h>

#define GRID_SIZE 10
#define MAX_PATH_LEN 100
#define MAX_TOWERS 100
#define MAX_ENEMIES 128
#define MAX_WAVES 6
#define MAX_HISTORY 100
#define MAX_NAME_LEN 64

#define HISTORY_FILE "data/history.txt"
#define SAVE_FILE "data/savegame.bin"
#define DEFAULT_CUSTOM_MAP "maps/serpent_map.txt"

typedef enum {
    CELL_EMPTY = 0,
    CELL_PATH,
    CELL_ENTRY,
    CELL_BASE,
    CELL_TOWER,
    CELL_BLOCKED
} CellType;

typedef enum {
    TOWER_ARROW = 0,
    TOWER_CANNON,
    TOWER_FROST
} TowerType;

typedef enum {
    TARGET_FIRST = 0,
    TARGET_STRONGEST,
    TARGET_NEAREST
} TargetingStrategy;

typedef enum {
    ENEMY_RUNNER = 0,
    ENEMY_SOLDIER,
    ENEMY_TANK,
    ENEMY_BOSS
} EnemyType;

typedef enum {
    DIFF_EASY = 0,
    DIFF_NORMAL,
    DIFF_HARD
} Difficulty;

typedef enum {
    STATUS_RUNNING = 0,
    STATUS_WON,
    STATUS_LOST
} GameStatus;

typedef struct {
    int row;
    int col;
} Coord;

/* Union holding tower-specific effect parameters */
typedef union {
    struct {
        double crit_chance;     /* Probability [0.0, 1.0] for 2x critical hit */
    } arrow;
    struct {
        double splash_radius;   /* Radius around target for area damage */
    } cannon;
    struct {
        double slow_factor;     /* Speed multiplier applied to enemies (e.g. 0.5) */
        int slow_duration;      /* Number of ticks slow remains active */
    } frost;
} TowerEffect;

typedef struct {
    int id;
    TowerType type;
    int row;
    int col;
    int level;                  /* 1 to 3 */
    int cost;                   /* Base purchase cost */
    int total_invested;         /* Total gold spent including upgrades */
    double range;
    int damage;
    int reload_time;            /* Ticks between shots */
    int cooldown;               /* Ticks remaining until next shot */
    TargetingStrategy targeting;
    TowerEffect effect;
    int kills;
} Tower;

typedef struct {
    int id;
    EnemyType type;
    int max_hp;
    int hp;
    double base_speed;          /* Cells moved per tick */
    int reward;                 /* Gold awarded on defeat */
    int base_damage;            /* Damage dealt if reaching base */
    int path_index;             /* Current coordinate index on path */
    double move_progress;       /* Accumulated fractional movement */
    double slow_factor;         /* Active slow multiplier (1.0 = normal) */
    int slow_timer;             /* Ticks remaining for slow */
    int active;                 /* 1 if alive on map, 0 if inactive */
} Enemy;

typedef struct {
    int wave_number;            /* 1-based wave index */
    int runner_count;
    int soldier_count;
    int tank_count;
    int boss_count;
    int spawn_interval;         /* Ticks between enemy spawns */
    double hp_multiplier;
    int clear_bonus;
    int is_boss_wave;
} Wave;

typedef struct {
    int wave_active;            /* 1 if wave is currently in progress */
    int current_tick;           /* Tick counter within current wave */
    int spawned_runners;
    int spawned_soldiers;
    int spawned_tanks;
    int spawned_bosses;
    int total_spawned;
    int next_spawn_tick;
} WaveRuntime;

typedef struct {
    CellType grid[GRID_SIZE][GRID_SIZE];
    Coord path[MAX_PATH_LEN];
    int path_len;
    char map_name[MAX_NAME_LEN];

    Difficulty difficulty;
    GameStatus status;

    int gold;
    int base_hp;
    int max_base_hp;
    int score;
    int waves_cleared;
    int total_waves;
    int current_wave_idx;       /* 0-based index into waves[] */

    Tower towers[MAX_TOWERS];
    int tower_count;
    int next_tower_id;

    Enemy enemies[MAX_ENEMIES];
    int enemy_count;
    int next_enemy_id;

    Wave waves[MAX_WAVES];
    WaveRuntime wave_rt;

    unsigned int rng_state;     /* Deterministic PRNG for crit rolls */
} GameState;

typedef struct {
    int game_id;
    char difficulty[16];
    int score;
    int waves_cleared;
    int total_waves;
    char result[16];
    char map_name[MAX_NAME_LEN];
} HistoryEntry;

/* --- map.c --- */
void map_init_default(GameState *state);
int map_load_from_file(GameState *state, const char *filepath, char *err_buf, size_t err_size);
void map_print_grid(const GameState *state);
int map_is_valid_cell(int row, int col);
int map_can_build(const GameState *state, int row, int col);

/* --- entities.c --- */
double calc_distance(int r1, int c1, int r2, int c2);
const char *tower_type_name(TowerType type);
char tower_type_symbol(TowerType type);
const char *targeting_name(TargetingStrategy strat);
const char *enemy_type_name(EnemyType type);
char enemy_type_symbol(EnemyType type);
const char *difficulty_name(Difficulty diff);

int tower_base_cost(TowerType type);
int tower_upgrade_cost(const Tower *t);
int tower_sell_value(const Tower *t);

int game_place_tower(GameState *state, TowerType type, int row, int col,
                     TargetingStrategy strat, char *msg, size_t msg_size);
int game_upgrade_tower(GameState *state, int row, int col, char *msg, size_t msg_size);
int game_sell_tower(GameState *state, int row, int col, char *msg, size_t msg_size);
int game_set_tower_targeting(GameState *state, int row, int col,
                             TargetingStrategy strat, char *msg, size_t msg_size);
Tower *game_find_tower_at(GameState *state, int row, int col);

/* --- simulation.c --- */
void game_init(GameState *state, Difficulty diff, const char *custom_map_path);
void waves_init(GameState *state);
int wave_start(GameState *state, char *msg, size_t msg_size);
int wave_step_tick(GameState *state, int verbose);
int wave_run_to_end(GameState *state, int verbose);
void game_finalize_score(GameState *state);

/* --- enemy.c (Member 2) --- */
void enemy_stats(EnemyType type, Enemy *e);
void rng_seed(GameState *state, unsigned int seed);
unsigned int rng_next(GameState *state);
int rng_range(GameState *state, int lo, int hi);          /* lo..hi, both included */
int spawn_enemy_of_type(GameState *state, EnemyType type, int hp_pct);
int spawn_scheduled_enemy(GameState *state);

/* --- combat.c (Member 2) --- */
Enemy *select_target(GameState *state, const Tower *t);
void enemies_move(GameState *state);
void towers_attack(GameState *state);
void compact_inactive_enemies(GameState *state);
void combat_step(GameState *state);

/* --- storage.c --- */
int storage_ensure_dirs(void);
int storage_append_history(const GameState *state);
int storage_load_history(HistoryEntry *entries, int max_entries);
void storage_print_history(void);
int storage_save_game(const GameState *state, const char *filepath);
int storage_load_game(GameState *state, const char *filepath);

/* --- ui.c --- */
void ui_run(void);

#endif /* GAME_H */

#include "game.h"
#include <stdio.h>
#include <string.h>

int map_is_valid_cell(int row, int col) {
    return row >= 0 && row < GRID_SIZE && col >= 0 && col < GRID_SIZE;
}

int map_can_build(const GameState *state, int row, int col) {
    if (!state || !map_is_valid_cell(row, col)) {
        return 0;
    }
    return state->grid[row][col] == CELL_EMPTY;
}

void map_init_default(GameState *state) {
    static const Coord default_path[] = {
        {1, 0}, {1, 1}, {1, 2}, {1, 3},
        {2, 3}, {3, 3}, {4, 3},
        {4, 2}, {4, 1}, {5, 1}, {6, 1},
        {6, 2}, {6, 3}, {6, 4}, {6, 5}, {6, 6},
        {5, 6}, {4, 6}, {3, 6}, {2, 6},
        {2, 7}, {2, 8}, {3, 8}, {4, 8}, {5, 8}, {6, 8}, {7, 8}, {8, 8},
        {8, 9}
    };
    int len = (int)(sizeof(default_path) / sizeof(default_path[0]));

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            state->grid[r][c] = CELL_EMPTY;
        }
    }

    state->path_len = len;
    for (int i = 0; i < len; i++) {
        state->path[i] = default_path[i];
        int r = default_path[i].row;
        int c = default_path[i].col;
        if (i == 0) {
            state->grid[r][c] = CELL_ENTRY;
        } else if (i == len - 1) {
            state->grid[r][c] = CELL_BASE;
        } else {
            state->grid[r][c] = CELL_PATH;
        }
    }

    snprintf(state->map_name, sizeof(state->map_name), "Default Valley");
}

static int is_path_char(char ch) {
    return ch == '#' || ch == '=' || ch == 'E' || ch == 'B';
}

int map_load_from_file(GameState *state, const char *filepath, char *err_buf, size_t err_size) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        if (err_buf) {
            snprintf(err_buf, err_size, "Could not open map file: %s", filepath);
        }
        return 0;
    }

    char lines[GRID_SIZE][128];
    int row_count = 0;
    char line[256];

    while (fgets(line, sizeof(line), fp) != NULL) {
        /* Strip trailing newline / carriage return / spaces */
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' ||
                           line[len - 1] == ' ' || line[len - 1] == '\t')) {
            line[--len] = '\0';
        }
        if (len == 0 || line[0] == ';') {
            continue;
        }
        /* Allow '#' only as comment if line is not a 10-char map row */
        if (line[0] == '/' && len >= 2 && line[1] == '/') {
            continue;
        }
        if (row_count >= GRID_SIZE) {
            fclose(fp);
            if (err_buf) {
                snprintf(err_buf, err_size, "Map has more than %d rows.", GRID_SIZE);
            }
            return 0;
        }
        if (len != GRID_SIZE) {
            fclose(fp);
            if (err_buf) {
                snprintf(err_buf, err_size, "Row %d must have exactly %d characters (found %zu).",
                         row_count, GRID_SIZE, len);
            }
            return 0;
        }
        memcpy(lines[row_count], line, GRID_SIZE + 1);
        row_count++;
    }
    fclose(fp);

    if (row_count != GRID_SIZE) {
        if (err_buf) {
            snprintf(err_buf, err_size, "Map must have %d rows (found %d).", GRID_SIZE, row_count);
        }
        return 0;
    }

    CellType temp_grid[GRID_SIZE][GRID_SIZE];
    int entry_count = 0, base_count = 0, total_path_cells = 0;
    Coord entry = {0, 0};

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            char ch = lines[r][c];
            if (ch == '.') {
                temp_grid[r][c] = CELL_EMPTY;
            } else if (ch == '^' || ch == 'O') {
                temp_grid[r][c] = CELL_BLOCKED;
            } else if (ch == '#' || ch == '=') {
                temp_grid[r][c] = CELL_PATH;
                total_path_cells++;
            } else if (ch == 'E') {
                temp_grid[r][c] = CELL_ENTRY;
                entry.row = r;
                entry.col = c;
                entry_count++;
                total_path_cells++;
            } else if (ch == 'B') {
                temp_grid[r][c] = CELL_BASE;
                base_count++;
                total_path_cells++;
            } else {
                if (err_buf) {
                    snprintf(err_buf, err_size, "Invalid character '%c' at (%d,%d).", ch, r, c);
                }
                return 0;
            }
        }
    }

    if (entry_count != 1 || base_count != 1) {
        if (err_buf) {
            snprintf(err_buf, err_size, "Map must contain exactly one 'E' and one 'B'.");
        }
        return 0;
    }

    /* Trace connected unbranched path from E to B */
    int visited[GRID_SIZE][GRID_SIZE];
    memset(visited, 0, sizeof(visited));

    Coord traced[MAX_PATH_LEN];
    int path_len = 0;
    Coord cur = entry;

    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};

    while (1) {
        if (path_len >= MAX_PATH_LEN) {
            if (err_buf) {
                snprintf(err_buf, err_size, "Path exceeds maximum length %d.", MAX_PATH_LEN);
            }
            return 0;
        }
        traced[path_len++] = cur;
        visited[cur.row][cur.col] = 1;

        if (temp_grid[cur.row][cur.col] == CELL_BASE) {
            break;
        }

        int next_count = 0;
        Coord next_cell = {0, 0};
        for (int d = 0; d < 4; d++) {
            int nr = cur.row + dr[d];
            int nc = cur.col + dc[d];
            if (map_is_valid_cell(nr, nc) && !visited[nr][nc] &&
                is_path_char(lines[nr][nc])) {
                next_cell.row = nr;
                next_cell.col = nc;
                next_count++;
            }
        }

        if (next_count == 0) {
            if (err_buf) {
                snprintf(err_buf, err_size, "Broken path near (%d,%d); cannot reach 'B'.",
                         cur.row, cur.col);
            }
            return 0;
        }
        if (next_count > 1) {
            if (err_buf) {
                snprintf(err_buf, err_size, "Ambiguous branching path near (%d,%d).",
                         cur.row, cur.col);
            }
            return 0;
        }
        cur = next_cell;
    }

    if (path_len != total_path_cells) {
        if (err_buf) {
            snprintf(err_buf, err_size,
                     "Disconnected path cells detected (traced %d of %d).",
                     path_len, total_path_cells);
        }
        return 0;
    }

    /* Commit validated map into state */
    memcpy(state->grid, temp_grid, sizeof(temp_grid));
    memcpy(state->path, traced, sizeof(Coord) * (size_t)path_len);
    state->path_len = path_len;

    const char *slash = strrchr(filepath, '/');
    const char *bslash = strrchr(filepath, '\\');
    const char *fname = filepath;
    if (slash && (!bslash || slash > bslash)) {
        fname = slash + 1;
    } else if (bslash) {
        fname = bslash + 1;
    }
    snprintf(state->map_name, sizeof(state->map_name), "%s", fname);
    return 1;
}

void map_print_grid(const GameState *state) {
    printf("\n    ");
    for (int c = 0; c < GRID_SIZE; c++) {
        printf(" %d ", c);
    }
    printf("\n    ");
    for (int c = 0; c < GRID_SIZE; c++) {
        printf("---");
    }
    printf("\n");

    for (int r = 0; r < GRID_SIZE; r++) {
        printf(" %d |", r);
        for (int c = 0; c < GRID_SIZE; c++) {
            char display = '.';
            int enemy_on_cell = 0;
            EnemyType strongest_type = ENEMY_RUNNER;

            /* Check if any active enemy stands at (r, c) */
            for (int i = 0; i < state->enemy_count; i++) {
                const Enemy *e = &state->enemies[i];
                if (!e->active) {
                    continue;
                }
                Coord pos = state->path[e->path_index];
                if (pos.row == r && pos.col == c) {
                    if (!enemy_on_cell || (int)e->type > (int)strongest_type) {
                        strongest_type = e->type;
                    }
                    enemy_on_cell++;
                }
            }

            if (enemy_on_cell > 0) {
                display = enemy_type_symbol(strongest_type);
            } else {
                switch (state->grid[r][c]) {
                    case CELL_EMPTY:   display = '.'; break;
                    case CELL_PATH:    display = '='; break;
                    case CELL_ENTRY:   display = 'E'; break;
                    case CELL_BASE:    display = 'B'; break;
                    case CELL_BLOCKED: display = '^'; break;
                    case CELL_TOWER: {
                        display = 'T';
                        for (int t = 0; t < state->tower_count; t++) {
                            if (state->towers[t].row == r && state->towers[t].col == c) {
                                display = tower_type_symbol(state->towers[t].type);
                                break;
                            }
                        }
                        break;
                    }
                }
            }
            printf(" %c ", display);
        }
        printf("|\n");
    }

    printf("    ");
    for (int c = 0; c < GRID_SIZE; c++) {
        printf("---");
    }
    printf("\n");
    printf("  Legend: [.] Build  [=] Path  [E] Entry  [B] Base  [^] Rock\n");
    printf("  Towers: [A] Arrow  [C] Cannon  [F] Frost\n");
    printf("  Enemies:[r] Runner [s] Soldier [t] Tank [X] Boss\n");
}

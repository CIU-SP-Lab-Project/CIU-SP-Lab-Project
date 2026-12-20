/*
 * difficulty.c - MEMBER 3: difficulty settings.
 * Score multiplier: Easy 1x, Normal 2x, Hard 3x.
 */
#include "game.h"

/*                                 name      gold  baseHP  enemyHP%  scoreX */
static const DifficultySettings DIFF_TABLE[DIFF_COUNT] = {
    { "Easy",   350, 30,  85, 1 },
    { "Normal", 250, 20, 100, 2 },
    { "Hard",   180, 15, 125, 3 }
};

int difficulty_valid(int value) { return value >= 0 && value < DIFF_COUNT; }

const DifficultySettings *difficulty_settings(Difficulty d) {
    if (!difficulty_valid((int)d)) d = DIFF_NORMAL;
    return &DIFF_TABLE[d];
}

const char *difficulty_name(Difficulty d) { return difficulty_settings(d)->name; }

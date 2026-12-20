/* stub_enemy.c - ONLY used by `make test-m1` so Member 1 can test before
 * Member 2's enemy.c exists. map_print_grid() needs enemy_type_symbol(). */
#include "game.h"

char enemy_type_symbol(EnemyType type) {
    (void)type;
    return '?';
}

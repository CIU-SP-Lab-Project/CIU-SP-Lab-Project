CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -Iinclude
LDFLAGS = -lm

# Every src/*.c except main.c and ui.c is "core" (so new files from teammates are picked up automatically)
CORE_SRCS = $(filter-out src/main.c src/ui.c,$(wildcard src/*.c))
GAME_SRCS = src/main.c src/ui.c $(CORE_SRCS)
TEST_SRCS = tests/test_game.c $(CORE_SRCS)

# Member 1 only: map + tower placement + gold, no dependency on teammates' code
M1_SRCS = tests/test_member1.c tests/stub_enemy.c src/map.c src/tower.c

# Member 2 only: enemies and combat, uses Member 1's map and tower code
M2_SRCS = tests/test_member2.c src/map.c src/tower.c src/enemy.c src/combat.c

all: build/tower_defense build/test_game

build:
	mkdir -p build

build/tower_defense: $(GAME_SRCS) include/game.h | build
	$(CC) $(CFLAGS) $(GAME_SRCS) $(LDFLAGS) -o $@

build/test_game: $(TEST_SRCS) include/game.h | build
	$(CC) $(CFLAGS) $(TEST_SRCS) $(LDFLAGS) -o $@

build/test_member1: $(M1_SRCS) include/game.h | build
	$(CC) $(CFLAGS) $(M1_SRCS) $(LDFLAGS) -o $@

build/test_member2: $(M2_SRCS) include/game.h | build
	$(CC) $(CFLAGS) $(M2_SRCS) $(LDFLAGS) -o $@

test-m2: build/test_member2
	./build/test_member2

test-m1: build/test_member1
	./build/test_member1

test: build/test_game
	./build/test_game

clean:
	rm -rf build

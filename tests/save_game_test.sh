#!/bin/sh
set -eu
mkdir -p build
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource source/save_game.c source/movers.c source/scene.c source/player.c tests/save_game_test.c -lm -o build/save_game_test
unset UDS_TEST_DIR
build/save_game_test ram
UDS_TEST_DIR=$(mktemp -d)
export UDS_TEST_DIR
trap 'rm -rf "$UDS_TEST_DIR"' EXIT
build/save_game_test write
build/save_game_test read
truncate -s 64 "$UDS_TEST_DIR/game1.b"
printf 'BAD' | dd of="$UDS_TEST_DIR/settings.b" bs=1 seek=41 conv=notrunc status=none
build/save_game_test recover

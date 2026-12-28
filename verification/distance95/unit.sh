set -eu
bash tests/save_game_test.sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource source/save_game.c source/movers.c source/scene.c source/player.c tests/view_range_test.c -lm -o build/view_range_test
UDS_TEST_DIR=$(mktemp -d)
export UDS_TEST_DIR
trap 'rm -rf "$UDS_TEST_DIR"' EXIT
build/view_range_test

set -eu
bash tests/save_game_test.sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource source/save_game.c source/movers.c source/scene.c source/player.c tests/view_range_test.c -lm -o build/view_range_test
UDS_TEST_DIR=$(mktemp -d)
export UDS_TEST_DIR
trap 'rm -rf "$UDS_TEST_DIR"' EXIT
build/view_range_test
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource source/scene.c source/player.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c source/movers.c tests/vortex_events.c -lm -o build/vortex_events
./build/vortex_events

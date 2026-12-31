#!/bin/sh
set -eu
cc -std=c11 -O1 -Wall -Wextra -Werror -Isource source/map_file.c source/scene.c source/player.c source/movers.c source/combat.c source/dispersion.c source/campaign.c source/save_game.c tests/physics106.c -lm -o build/physics106
unset UDS_TEST_DIR
build/physics106

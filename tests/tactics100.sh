#!/bin/sh
set -eu
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource source/map_file.c source/scene.c source/player.c source/movers.c source/combat.c source/dispersion.c source/campaign.c source/save_game.c tests/tactics100.c -lm -o build/tactics100
unset UDS_TEST_DIR
build/tactics100

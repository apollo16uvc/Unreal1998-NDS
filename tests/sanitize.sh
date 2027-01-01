#!/bin/sh
# Run the host binaries with leak checks enabled, including map teardown.
set -eu
unset UDS_TEST_DIR
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
CC=${CC:-cc}
flags="-std=c11 -O1 -g -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -Isource"
# Avoid conflicts between the ASan shadow range and randomized PIE addresses.
if [ "$(uname -s)" = Linux ]; then link=-no-pie; else link=; fi
work=$(mktemp -d build/san.XXXXXX)
trap 'rm -rf "$work"' EXIT
objects=
for unit in map_file scene player movers combat dispersion campaign save_game; do
    obj=$work/$unit.o
    $CC $flags -c source/$unit.c -o "$obj"
    objects="$objects $obj"
done

run() {
    name=$1
    shift
    echo "Testing $name"
    $CC $flags $link "$@" -lm -o "$work/test"
    "$work/test"
}

for name in map_file_test portal_test model_visibility_test campaign_test \
    vortex_logic_test vortex_events loot97 nyleve86_test nyleve87_test \
    awareness98 brute99 brute133 tactics100 creatures101 nali102 skaarj103 wildlife104 \
    physics106 physics131 events132 encounters107 navigation126 combat127 tentacle134 rabbit135 behavior130 gameplay113 lighting_test flash_lighting glow_trace_test weapon_lighting; do
    run "$name" "tests/$name.c" $objects
done

run object_lighting tests/object_lighting.c $work/map_file.o $work/scene.o $work/player.o $work/combat.o $work/dispersion.o $work/save_game.o
run render121 tests/render121.c
run texture124 tests/texture124.c
run ambient_test tests/ambient_test.c
run world_test source/world.c tests/world_test.c
run package_test -Ibuild source/package.c tests/package_test.c
run scene_test $work/scene.o tests/scene_test.c
for mode in off on; do
    cull=0
    if [ "$mode" = on ]; then cull=1; fi
    run "render_options_$mode" -DRENDER_CPU_CULL="$cull" source/scene.c tests/render_options_test.c
done
run mirror_test $work/scene.o source/mirror.c tests/mirror_test.c
run combat_test $work/scene.o $work/combat.o tests/combat_test.c
run dispersion_test $work/dispersion.o tests/dispersion_test.c
run prop_detail_test tests/prop_detail_test.c
run player_test $work/scene.o $work/player.o tests/player_test.c
run movers_test $work/scene.o $work/player.o $work/movers.o tests/movers_test.c
run quad_scene_test $work/scene.o tests/quad_scene_test.c
run scene_integration -Ibuild $work/scene.o tests/scene_integration.c
run asset_budget -Ibuild tests/asset_budget.c

export UDS_TEST_DIR="$work/saves"
mkdir "$UDS_TEST_DIR"
run view_range_test tests/view_range_test.c $objects

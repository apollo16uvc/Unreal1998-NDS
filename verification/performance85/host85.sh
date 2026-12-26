set -eu
for test in player_test movers_test scene_test culling85_test world_occlusion_test portal_test model_visibility_test visibility_budget_test campaign_test vortex_logic_test vortex_events; do
 echo "$test"
 set -- source/scene.c
 case $test in
  player_test|movers_test) set -- "$@" source/player.c source/movers.c;;
  culling85_test|portal_test|model_visibility_test) set -- "$@" source/map_file.c;;
  campaign_test|vortex*) set -- "$@" source/player.c source/movers.c source/map_file.c source/combat.c source/dispersion.c source/campaign.c;;
 esac
 cc -std=c11 -O2 -Wall -Wextra -Werror -Isource "$@" tests/$test.c -lm -o build/host85
 ./build/host85
done
bash tests/save_game_test.sh

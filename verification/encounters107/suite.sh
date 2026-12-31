set -eu
unset UDS_TEST_DIR
mkdir -p build/host106
flags="-std=c11 -O1 -Wall -Wextra -Werror -Isource"
for f in map_file scene player movers combat dispersion campaign save_game;do
 cc $flags -c source/$f.c -o build/host106/$f.o
done
for test in loot97 nyleve86_test nyleve87_test vortex_logic_test vortex_events awareness98 brute99 tactics100 creatures101 nali102 skaarj103 wildlife104 physics106 encounters107;do
 cc $flags tests/$test.c build/host106/*.o -lm -o build/host106/$test
 build/host106/$test
done
bash tests/save_game_test.sh
cc $flags tests/view_range_test.c build/host106/*.o -lm -o build/host106/range
UDS_TEST_DIR=$(mktemp -d) build/host106/range

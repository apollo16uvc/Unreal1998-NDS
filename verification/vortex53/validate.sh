set -eu
d=verification/vortex53
gcc -O2 -Isource -Ibuild source/{scene,map_file}.c "$d"/validate.c -lm -o build/validate53
python3 - <<'PY' | build/validate53 >"$d"/strips.csv
import gzip,json
for r in json.load(gzip.open('verification/vortex53/views.json.gz')):
 print(r['view'],len(r['sorted']),*r['sorted'])
PY

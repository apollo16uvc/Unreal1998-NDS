"""Check the offline RGB555 transfer function and optional PC map rebuild."""
import gzip
import hashlib
from math import isclose
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from bake_lighting import expose, bake, SHADOW, EXPOSURE, KNEE

# Equal increments in weak illumination should produce equal changes in
# surface shading. Preserve highlights without flattening the shadows.
for ambient in (SHADOW,16,30):
    last = -1
    for i in range(1501):
        peak = i/1000
        rgb = (peak,peak*.5,peak*.25)
        plain = expose(ambient,rgb,{})[0]
        assert last < plain[0] <= 31
        last = plain[0]
        if ambient==SHADOW and peak*EXPOSURE<=KNEE:
            assert isclose(plain[0],ambient+peak*EXPOSURE)
        assert isclose(plain[1]-ambient,(plain[0]-ambient)*.5)
        assert isclose(plain[2]-ambient,(plain[0]-ambient)*.25)
        # It must not matter how the same peak is divided among lights.
        split = expose(ambient,[v*.5 for v in rgb],
                       {1:[v*.25 for v in rgb],2:[v*.25 for v in rgb]})
        for k in range(3):
            assert isclose(sum(v[k] for v in split.values()),plain[k])
    assert expose(ambient,(0,0,0),{})[0]==(ambient,)*3

if len(sys.argv)>1:
    world = Path('build/nitrofs/maps/vortex.uds')
    expected = gzip.decompress(Path('prebuilt/vortex.lit.gz').read_bytes())
    assert hashlib.sha256(world.read_bytes()).digest()==expected[:32]
    assert bake(Path(sys.argv[1]),world)==expected[32:]
    assert world.with_suffix('.lit').read_bytes()==expected[32:]
    print('PC map bake matches the staged lighting and the source kit')
print('PASS exposure, highlight response, hue and additive lights')

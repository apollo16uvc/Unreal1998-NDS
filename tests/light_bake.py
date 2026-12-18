"""Check the UE1 cylinder coordinates and PC shadow kernel independently."""
import sys
from pathlib import Path
from math import isclose

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from bake_lighting import attenuation, shadow_sampler, unpack_model

for z in (-1000,0,1000):
    for normal in ((0,0,1),(0,1,0)):
        assert attenuation(17,(0,0,z),normal,10)==1
        assert attenuation(17,(3,4,z),normal,10)==.75
        assert attenuation(17,(6,8,z),normal,10)==0
        assert attenuation(17,(7,8,z),normal,10)==0
assert attenuation(0,(0,0,5),(0,0,1),10)==.5
assert attenuation(0,(0,0,5),(0,1,0),10)==0
# A single lit texel at (1,1) and a second fully lit mask with no
# padding bits set. The x=2 samples must clamp instead of reading x=3.
mask=shadow_sampler(bytes([0,2,0,7,7,7]))
for y in range(3):
    for x in range(3):
        weight=64 if x==y==1 else 40 if x==1 or y==1 else 24
        assert mask(0,3,3,x,y)==weight/320
        assert mask(3,3,3,x,y)==1
assert isclose(mask(0,3,3,.5,1),52/320)
if len(sys.argv)>1:
    *_,lights,actors=unpack_model(Path(sys.argv[1]))
    cylinders={i for i,a in actors.items() if a[-1]==17}
    assert len(cylinders)==21 and cylinders.issubset(lights)
print('PASS cylindrical falloff, shadow filter, interpolation and padded edges')

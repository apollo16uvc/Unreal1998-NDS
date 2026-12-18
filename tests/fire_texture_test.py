"""Exercise authored rising steam, animation, and shared DS alpha encoding."""
import pathlib,struct,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from fire_texture import bake_steam
from asset_config import TEXTURE_TEXELS
from ds_texture import translucent_set

class Sparks:
    def __init__(self,kind=5):self.kind=kind
    def index(self):return 2
    def read(self,n):
        assert n==8
        return bytes([self.kind,200,60,120,0,0,0,0])

palette=bytes(v for i in range(256) for v in (i,i,i,0))
props={'bRising':b'\1','RenderHeat':bytes([190]),'SparksLimit':struct.pack('<i',1024)}
texture=bake_steam(props,Sparks(),128,128,palette)
frames=texture['animation_pixels']
assert len(frames)==16 and all(len(f)==TEXTURE_TEXELS for f in frames)
assert len(set(frames))>1 and max(map(max,frames))>0
assert frames==bake_steam(props,Sparks(),128,128,palette)['animation_pixels']
encoded,colors=translucent_set([dict(pixels=f,palette=texture['palette']) for f in frames])
assert len(colors)==8
for source,result in zip(frames,encoded):
    assert all((b>>3)==0 for a,b in zip(source,result) if a==0)
assert any(0<(b>>3)<31 for frame in encoded for b in frame)
try:bake_steam(props,Sparks(99),128,128,palette)
except ValueError:pass
else:raise AssertionError('Unsupported spark type silently accepted')
print('PASS: deterministic animated steam, transparent black, shared alpha palette, unsupported family rejection')

# These emitters formerly produced a single placeholder in Vortex.
from vortex_materials import fire_frames, masked_pixels
for spark in ((1,250,2,2,24,24,0,0),(23,200,2,2,24,20,0,0)):
    frames=fire_frames([spark],{},32,32,16)
    assert len(set(frames))==8
    assert frames==fire_frames([spark],{},32,32,16)

# One source hole in each 4x4 cell vanishes under nearest sampling.
size=16
raw=bytes(0 if x%4==0 and y%4==0 else 1 for y in range(64) for x in range(64))
skin=masked_pixels(raw,64,64,size,bytes([1])*256,[(0,0,0),(12,12,12)])
assert skin.count(0)==16 and skin.count(1)==240
print('PASS: eight distinct static and electrical frames and preserved skin mask coverage')

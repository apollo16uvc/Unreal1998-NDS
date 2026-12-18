"""Regression: black at any palette index must not hide the background."""
import pathlib,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from ds_texture import translucent_set
# Includes black at multiple nonzero indices, dark edges, and colored light.
palette=[0,0,1,31,31<<5,31<<10,32767,0]+[0]*248
texture=dict(pixels=bytes([0,1,7,2,3,4,5,6]),palette=palette)
frames,colors=translucent_set([texture]);pixels=frames[0]
assert all(pixels[i]>>3==0 for i in [0,1,2])
assert pixels[3]>>3==1
assert all(pixels[i]>>3==31 for i in range(4,8))
assert len(colors)==8 and all(p&7<8 for p in pixels)
# Per-pixel alpha zero must preserve every possible background channel exactly.
for background in range(32):
 for pixel in pixels[:3]:
  alpha=pixel>>3;foreground=colors[pixel&7]&31
  assert (foreground*alpha+background*(31-alpha))//31==background
print('PASS: nonzero black palette indices are transparent; dark edges retain alpha; background survives')

"""Retain authored mirror flags and opaque base data for the reflection shader."""
import re
import pathlib
import struct
import sys

sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from export_bsp import render_poly_flags
from mover_assets import pack_movers

# Real Vortex mirror flags, and unchanged ordinary alpha/masked materials.
assert render_poly_flags(0x08000004)&4==0
assert render_poly_flags(0x08000024)&4==0
for flags in (0,1,2,4,0x100,0x104):
    assert render_poly_flags(flags)==flags

# Moving reflective brushes use the same material key and opaque wire flags.
texture=dict(width=16,height=16)
tri=dict(texture=7,flags=0x08000004,points=[(0,0,0),(16,0,0),(0,0,16)],uv=[(0,0),(16,0),(0,16)])
_,packed=pack_movers([], [tri], b'', [(7,False)], [texture])
assert packed[-2:]==bytes([0,64])

root=pathlib.Path(__file__).resolve().parents[1]
raw=(root/'build/nitrofs/maps/vortex.uds').read_bytes()
words=struct.unpack_from('<32I',raw)
chunks={}
for i in range(words[3]):
    kind,offset,count,stride=struct.unpack_from('<4I',raw,128+i*16)
    chunks[kind]=(offset,count,stride)
material_offset,n,_=chunks[6];flags_offset,_,_=chunks[7]
# The four authored Vortex mirrors share material 10. Cross-check
# the packed flags against the separate texture table staged for the ROM.
textures=(root/'build/textures.h').read_text()
alpha=[int(x) for x in re.search(r'game_texture_alpha\[.*?\]\s*=\s*\{([^}]+)',textures)[1].strip(', \n').split(',')]
mirrors={raw[material_offset+i] for i in range(n) if raw[flags_offset+i]&64}
assert mirrors=={10} and not alpha[10]
seen=0
source_mirrors=0
for i in range(n):
    assert bool(raw[flags_offset+i]&8)==bool(alpha[raw[material_offset+i]])
    if raw[flags_offset+i]&64:source_mirrors+=2 if raw[flags_offset+i]&16 else 1
    if raw[material_offset+i] in mirrors:
        assert not raw[flags_offset+i]&8,'Mirror still uses A5 alpha texels'
        seen+=1
assert seen>0
assert source_mirrors==104,'Authored mirror surface flags were lost during packing'
assert any(alpha),'Ordinary translucent glass/effects lost alpha'
print('PASS: 104 source mirror triangles retain reflection flags and opaque base textures; glass alpha and moving-brush flags retained')

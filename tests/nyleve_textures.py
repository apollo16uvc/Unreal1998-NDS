"""Verify actual indexed texture data included in the DS map packs."""
from pathlib import Path
import gzip
import hashlib
import re
import struct

base = Path('build/nitrofs/maps')
world = (base/'nyleve.uds').read_bytes()
chunks = {kind: (offset, count, stride)
          for kind, offset, count, stride in struct.iter_unpack(
              '<4I', world[128:128+16*struct.unpack_from('<I', world, 12)[0]])}
offset, count, stride = chunks[10]
texels = 64 * 64
palette = 256 * 2
# The source geometry keeps its legacy fallback. The renderer overlays the R88 pack.
assert count == 91 and stride == 1024
assert offset + count * stride <= len(world)

for name in ['nyleve.models', 'nyleve.fx', 'nyleve.sky']:
    with gzip.open('prebuilt/' + name + '.gz') as f:
        assert f.read(32) == hashlib.sha256(world).digest()
        assert (base/name).read_bytes() == f.read()
models, skins, commands, poses = map(int, re.findall(
    r'NY_\w+=(\d+)', Path('prebuilt/nyleve_models.h').read_text()))
assert skins == 41
assert (base/'nyleve.models').stat().st_size == (
    models*24 + commands + poses + skins*(texels//2 + 32))
art = (base/'nyleve.fx').read_bytes()
size = palette + 8*texels
assert len(art) == 6*size + count*(texels//2 + 32)
for i in range(6):
    start = i*size + palette
    span = texels//2 if i in (0, 2) else texels
    frames = [art[j:j+span] for j in range(start, start+8*texels, texels)]
    assert len(set(frames)) == 8
# SkyZoneInfo0 has eleven 128x128 layers with per-layer palettes.
sky = (base/'nyleve.sky').read_bytes()
offset = 0
for material in (36,37,38,40,41,42,43,44,45,46,47):
    colors = 8 if material in (38,41,47) else 16 if material == 40 else 4
    offset += colors*2
    size = 128*128 // {8:1, 16:2, 4:4}[colors]
    pixels = sky[offset:offset+size]
    assert len(pixels) == size and any(pixels), material
    offset += size
assert offset == len(sky) == 86152
print('PASS 11 sky layers at 128x128, A5I3 and 4/16-colour palettes')
weapons = (base.parent/'weapons/weapon64.bin').read_bytes()
assert weapons == Path('prebuilt/weapon64.bin').read_bytes()
assert len(weapons) == 13*texels
print(f'PASS 64x64 packs, {count} materials including animations, {skins} skins, 6 x 8 phases and 13 weapon tiles')

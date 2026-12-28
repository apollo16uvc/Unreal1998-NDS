"""melonDS DS libretro input replay and telemetry. Run from the source root."""
import csv, gzip, math, sys
from pathlib import Path
src=Path(__file__).parent
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w

out=w.args.out
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
sym=w.symbols
phases=[set() for _ in range(9)]
try:
    for frame in range(705):
        c.pointer=(110,14) if 150<=frame<156 else (110,65) if 186<=frame<192 else None
        s.step()
        if frame<515:continue
        for j,seen in enumerate(phases):
            dst,size,rate,count,phase,ptr=s.read(sym['vx_stream']+24*j,'6I')
            assert ptr and size in (2048,4096) and 0x06800000<=dst<0x06880000
            seen.add(phase)
    widths=s.read(sym['world_texture_sizes'],'100B')
    print('Map sizes', {x:widths.count(x) for x in set(widths)})
    assert set(widths)=={0,64}
    for key in ('textures_ready','effect_texture_ready','texture_vram_bytes','detail_uploads','vram_registry_failures','vram_address_errors'):
        print(key,s.read(sym[key],'I')[0])
    counts=[len(x) for x in phases]
    print('Animation phases',counts)
    assert counts==[8,8,16,8,8,8,16,8,8]
finally:
    s.close()

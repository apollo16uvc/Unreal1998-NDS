"""Static camera audit via the ROM's optional renderer probe. No FPS benchmark."""
import csv, ctypes, struct, sys
from pathlib import Path
src=Path(__file__).parent
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
trim=None
for switch in ['--trim-off','--trim-on']:
    if switch in sys.argv:
        trim=int(switch=='--trim-on')
        sys.argv.remove(switch)
import vortex_walkthrough as w
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
out=w.args.out
with (src/('cameras.csv' if trim is None else 'creatures.csv')).open() as f:
    views=list(csv.reader(f))[1:]
try:
    for frame in range(552):
        c.pointer=(110,14) if 150<=frame<156 else (110,65) if 186<=frame<192 else (237,181) if 342<=frame<348 else None
        c.keys={2,3} if 410<=frame<419 else set()
        if frame%50==0:print(frame,flush=True)
        s.step()
    assert s.read(w.symbols['current_map'],'I')[0]==1
    for k,f in [("ny_ready","I"),("textures_ready","I"),("world_texture_sizes","91B"),("ny_phase","6B"),("texture_vram_bytes","I"),("effect_texture_ready","I")]: print(k,s.read(w.symbols[k],f),flush=True)
    address=s.ram+w.symbols['renderer_probe']-0x02000000
    for i,view in enumerate(views):
        if trim is not None:
            ctypes.memmove(s.ram+w.symbols['backface_enabled']-0x02000000,struct.pack('<i',trim),4)
        ctypes.memmove(address,struct.pack('<8i',0x4d495252,*map(int,view),0,i+1),32)
        for _ in range(16 if trim is None else 12):s.step()
        if trim is not None:
            assert s.read(w.symbols['backface_enabled'],'I')[0]==trim
            print(i,s.read(w.symbols['prop_polygons'],'I')[0])
        print(s.read(w.symbols["ny_phase"],"6B"),flush=True)
        s.latest.save(out/f'camera{i}.png')
finally:
    s.close()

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
        c.pointer=None
        c.keys={2,3} if 410<=frame<419 else {3} if 180<=frame<190 else set()
        s.step()
    assert s.read(w.symbols['current_map'],'I')[0]==1
    # Give the player the Automag before pausing for the camera sweep.
    combat=s.ram+w.symbols['combat']-0x02000000
    for _ in range(24):
        ctypes.memmove(combat+88,struct.pack('<I',3),4)
        ctypes.memmove(combat,struct.pack('<i',1),4)
        s.step()
    assert s.read(w.symbols['combat'],'i')[0]==1
    address=s.ram+w.symbols['renderer_probe']-0x02000000
    for i,view in enumerate(views):
        if trim is not None:
            ctypes.memmove(s.ram+w.symbols['backface_enabled']-0x02000000,struct.pack('<i',trim),4)
        ctypes.memmove(address,struct.pack('<8i',0x4d495252,*map(int,view),0,i+1),32)
        for _ in range(16 if trim is None else 12):s.step()
        if trim is not None:
            assert s.read(w.symbols['backface_enabled'],'I')[0]==trim
            print(i,s.read(w.symbols['prop_polygons'],'I')[0])
        row=s.read(w.symbols['renderer_probe']+32,'32I')
        print(i,*row[2:5],*row[17:23],*(s.read(w.symbols[k],'I')[0] for k in ['protected_faces','diagnostic_hw_polygons','diagnostic_hw_vertices','diagnostic_overflows','diagnostic_underflows']),s.read(w.symbols['grid']+36,'I')[0],flush=True)
        s.latest.save(out/f'camera{i}.png')
finally:
    s.close()

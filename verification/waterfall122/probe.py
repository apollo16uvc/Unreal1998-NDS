"""Fixed-camera NyLeve waterfall sweep in the melonDS DS libretro core."""
from pathlib import Path
import ctypes,sys,struct
src=Path(__file__).resolve().parent
solid='--solid' in sys.argv
if solid:
    sys.argv.remove('--solid')
sys.path.insert(0,str(src.parent/'render121'))
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src.parent/'render121/route.csv'),'--rooms',str(src.parent/'render121/required-rooms.json')])
import vortex_walkthrough as w
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
out=w.args.out
print('ROM',w.rom_hash,flush=True)
def step(n=1,keys=()):
    c.pointer=None;c.keys=set(keys)
    for _ in range(n):s.step()
def read(k,fmt='I',off=0):return s.read(w.symbols[k]+off,fmt)
def pose(name,p,yaw,pitch):
    seq=s.frame
    ang=lambda x:round(x*32768/360)
    data=struct.pack('<8i',0x4d495252,*p,ang(yaw),ang(pitch),0,seq)
    ctypes.memmove(s.ram+w.symbols['renderer_probe']-0x02000000,data,len(data))
    step(18)
    res=read('renderer_probe','32I',32)
    assert res[0]==seq
    ids=read('visible_triangles',str(res[2])+'H')
    falls=[i for i in ids if i in (5898,5900)]
    assert sorted(falls)==[5898,5900], (name,falls)
    polys=read('diagnostic_hw_polygons')[0]
    verts=read('diagnostic_hw_vertices')[0]
    assert 0<polys<=2048 and 0<verts<=6144, (name,polys,verts)
    print(name,*p,yaw,pitch,falls,res[2],polys,verts,flush=True)
    for k in ['diagnostic_overflows','diagnostic_underflows','vram_registry_failures','vram_address_errors']:
        assert not read(k)[0],k
    s.latest.save(out/(name+'.png'))
    if solid:
        # Measure the diagnostic cyan panels in the 3D viewport only.
        pixels=s.latest.load()
        rows=[]
        area=0
        for y in range(160):
            width=0
            for x in range(256):
                r,g,b=pixels[x,y]
                if g-r>100 and b-r>100:
                    width+=1
            if width:
                rows.append(y)
                area+=width
        print('coverage',name,len(rows),'rows',area,'pixels',flush=True)
        if area<(2200 if name=="pool" else 700) or len(rows)<76 or len(rows)!=rows[-1]-rows[0]+1:
            gaps.append(name)

gaps=[]
try:
    step(190)
    step(6,[3]);step(240)
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1
    if solid:
        # Replace the eight A5I3 frames in emulated RAM only.
        addr=read('ny_stream','6I')[3]
        assert 0x02000000<addr<0x023f8000
        ctypes.memmove(s.ram+addr-0x2000000,bytes([30*8+5])*32768,32768)
        step(16)
    # HUD position plus the eye offset in scene units.
    ledge=(-1254,163,-485)
    for i,(y,p) in enumerate([(179.7,-2.7),(192.8,-20.7),(157.3,-5.3),(184,-17),(170,-18),(201,-15)]):
        pose('ledge'+str(i),ledge,y,p)
    pose('pool',(732,-3702,3772),220.5,12.6)
    pose('side',(-2000,-3700,5100),170,24)
    pose('base',(-1350,-3670,5540),202,34)
    assert not gaps, ('waterfall coverage failed',gaps)
finally:
    s.close()

"""Use the melonDS DS libretro core with the matching build/symbols.txt."""
from pathlib import Path
import ctypes, os, struct, sys

src=Path(__file__).resolve().parent.parent/'render121'
sys.path[:0]=[str(src),'tools']
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w

mode=int(os.environ.get('MODE',2))
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
out=w.args.out
print('ROM',w.rom_hash,'distance',mode,flush=True)
def step(n=1,keys=()):
    c.pointer=None
    c.keys=set(keys)
    for _ in range(n):s.step()
def read(k,fmt='I',off=0):return s.read(w.symbols[k]+off,fmt)
def write(addr,fmt,*args):
    data=struct.pack('<'+fmt,*args)
    assert 0x02000000<=addr and addr+len(data)<=0x02400000
    ctypes.memmove(s.ram+addr-0x02000000,data,len(data))
def pose(name,v,frames=18):
    seq=s.frame
    req=w.symbols['renderer_probe']
    write(req,'8i',0x4d495252,*v,0,seq)
    for i in range(frames):
        write(w.symbols['combat']+88,'I',3)
        write(w.symbols['combat'],'4i',1,0,0,0)
        step()
    assert read('renderer_probe','I',32)[0]==seq,name
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'):
        assert not read(k)[0],k
    polys=read('diagnostic_hw_polygons')[0]
    vertices=read('diagnostic_hw_vertices')[0]
    assert 0<polys<=2048 and 0<vertices<=6144
    banks=read('vram_texture_live','4I')
    assert max(banks)<=131072 and sum(banks)==read('texture_vram_bytes')[0],banks
    assert read('textures_ready')[0]
    info=read('mip_stats','5I') if 'mip_stats' in w.symbols else ()
    if info:
        assert info[:2]==(24,15360) and sum(banks)<=512*1024-1024,info
    assert read('weapon_texture_sizes','4I')==(64,64,64,64)
    print(name,polys,vertices,sum(banks),banks,info,read('weapon_texture_sizes','4I'),flush=True)
    s.latest.save(out/(name+'.png'))
    write(req,'8i',*([0]*8))

def pan(name,v):
    for i in range(10):
        pose(name+str(i),(*v[:3],v[3]+i*16,v[4]),18 if i else 34)

def move(name,v):
    for i in range(10):
        pose(name+str(i),(v[0],v[1],v[2]+i*3,*v[3:]),14 if i else 24)

try:
    step(185)
    for key in [4,8,5,5,(6 if mode==1 else 7 if mode!=2 else -1),7 if mode==0 else -1]:
        step(3,[key]);step(5)
    assert read('flight_range','i')[0]==mode
    step(3,[0]);step(5)
    step(3,[2]);step(60)
    s.latest.save(out/'castle.png')
    step(6,[3]);step(225)
    assert read('current_map')[0]==0
    pose('door',(5440,-2770,965,8347,637))
    pan('corridor',(5440,-2770,965,8347,637))
    move('hall',(3723,-3947,3468,8192,0))
    step(6,[2,3]);step(226)
    assert read('current_map')[0]==1
    pose('ridge',(11200,2850,9900,28700,-540))
    pan('mountain',(11200,2850,9900,28700,-540))
    move('valley',(2542,207,326,17686,1400))
    pose('falls',(-1254,143,-485,17550,-1960))
    pose('pool',(6932,-57,-783,0,0))
    pose('cave',(2500,-3690,2830,12800,-400))
    step(6,[2,3]);step(226)
    assert not read('current_map')[0]
    pose('return',(5440,-2770,965,8347,637))
finally:
    s.close()

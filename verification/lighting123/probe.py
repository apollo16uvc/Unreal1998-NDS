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
def pose(name,v,actors=(),flash=0):
    states=read('campaign','I',4)[0]
    seq=s.frame
    req=w.symbols['renderer_probe']
    write(req,'8i',0x4d495252,*v,0,seq)
    wet=[]
    for i in range(28):
        for slot,x,y,z in actors:
            write(states+44*slot,'11i',0,0,1,0,0,0,150,8192,x,y,z)
        write(w.symbols['combat']+88,'I',3)
        write(w.symbols['combat'],'4i',1,0,0,flash)
        step()
        if not w.rom_hash.startswith('96ef9d5b') and read('current_map')[0]:
            wet.append(read('fog_density')[0])
    assert read('renderer_probe','I',32)[0]==seq
    assert read('fog_range','i')[0]==mode
    if name=='shot' and not w.rom_hash.startswith('96ef9d5b'):
        assert read('flashes','I',324)[0]>0
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'):
        assert not read(k)[0],k
    polys=read('diagnostic_hw_polygons')[0]
    vertices=read('diagnostic_hw_vertices')[0]
    assert 0<polys<=2048 and 0<vertices<=6144
    if wet and name=='pool':
        assert wet[-1]==12 and any(0<x<12 for x in wet),wet
    if wet and name=='surface':
        assert wet[-1]==0 and any(0<x<12 for x in wet),wet
    print(name,'zone',read('fog_zone')[0],'polys',polys,'verts',vertices,'lights',read('flashes','I',324)[0],'immersion',wet,flush=True)
    s.latest.save(out/(name+'.png'))
    write(req,'8i',*([0]*8))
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
    pair=[(573,4040,-3950,3318),(586,4040,-3950,3618)]
    pose('actors',(3723,-3947,3468,8192,0),pair)
    pose('shot',(3723,-3947,3468,8192,0),pair,3)
    step(6,[2,3]);step(226)
    assert read('current_map')[0]==1
    pose('ridge',(11200,2850,9900,28700,-540))
    pose('valley',(2542,207,326,17686,1400))
    pose('pool',(6932,-57,-783,0,0))
    pose('surface',(2542,207,326,17686,1400))
    pose('cave',(2500,-3690,2830,12800,-400))
finally:
    s.close()

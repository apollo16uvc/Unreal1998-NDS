"""Stage all nine variants at fixed poses, then check ceramic and legacy IDs."""
from pathlib import Path
import ctypes, struct, sys

src = Path(__file__).resolve().parent.parent/'render121'
sys.path[:0]=[str(src),'tools']
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w

c = w.Controller()
s = w.Session(w.args.core,w.args.rom,c.input)
out = w.args.out
print('ROM',w.rom_hash,flush=True)

def step(n=1,keys=()):
    c.pointer=None
    c.keys=set(keys)
    for _ in range(n):
        s.step()

def read(k,fmt='I',off=0):
    return s.read(w.symbols[k]+off,fmt)

def write(addr,fmt,*args):
    data=struct.pack('<'+fmt,*args)
    assert 0x02000000<=addr and addr+len(data)<=0x02400000
    ctypes.memmove(s.ram+addr-0x02000000,data,len(data))

# ARM9 offsetof(Campaign,debris) and sizeof(CampaignDebris).
pool=w.symbols['campaign']+3892
def capture(name,owner,variants):
    seq=s.frame
    write(w.symbols['renderer_probe'],'8i',0x4d495252,3000,1098,-8927,16384,0,0,seq)
    for _ in range(14):
        for i,mesh in enumerate(variants):
            x,y,z=3000+58*(i%3-1),1098+45*(1-i//3),-8806
            write(pool+60*i,'15i',x*65536,y*65536,z*65536,0,0,0,70,7,owner,mesh,0,330,0,3250+i*3200,2400+i*1720)
        step()
    assert read('renderer_probe','I',32)[0]==seq
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'):
        assert not read(k)[0],k
    p,v=read('diagnostic_hw_polygons')[0],read('diagnostic_hw_vertices')[0]
    print(name,'hardware',p,v,'debris',read('debris_count')[0],read('debris_drawn')[0],flush=True)
    s.latest.save(out/f'{name}.png')
    assert p<=2048 and v<=6144 and read('debris_count')[0]>=len(variants)
try:
    step(190)
    step(6,[3]);step(240)
    assert read('current_map')[0]==0
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1 and read('ny_ready')[0]
    capture('wood',717,range(1,10))
    capture('ceramic',659,range(1,10))
    capture('legacy',717,range(3,12))
finally:
    s.close()

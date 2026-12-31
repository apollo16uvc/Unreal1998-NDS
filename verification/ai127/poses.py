"""melonDS visual regression. Stage actors and clip times through the
renderer probe. Gameplay timing is checked independently in combat127.c."""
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

def poses(name,slot,phase,ages,xyz,yaw,camera):
    states=read('campaign','I',4)[0]
    req=w.symbols['renderer_probe']
    seq=s.frame
    write(req,'8i',0x4d495252,*camera,0,seq)
    stamp=1200+seq
    frames=set()
    for age in ages:
        for _ in range(10):
            write(w.symbols['campaign']+2060,'I',stamp+age)
            write(states+44*slot,'11i',0,0,1,stamp,-2,phase,150,yaw,*xyz)
            step()
        res=read('renderer_probe','32I',32)
        assert res[0]==seq and res[30]>0 and res[31]==0,(name,res)
        for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'):
            assert not read(k)[0],k
        p,v=read('diagnostic_hw_polygons')[0],read('diagnostic_hw_vertices')[0]
        assert p<=2048 and v<=6144
        print(name,slot,'age',age,'hardware',p,v,'enemies',res[30:32],flush=True)
        s.latest.save(out/f'{name}-{age:02}.png')
        frames.add(s.latest.crop((0,0,256,156)).tobytes())
    assert len(frames)>=2,name
    write(states+44*slot,'11i',*([0]*11))
    write(req,'8i',*([0]*8))

try:
    step(190)
    step(6,[3]);step(240)
    assert read('current_map')[0]==0
    for name,phase,ages in [('claw',6,[0,11,34]),('spin',7,[0,20,27]),('fire',9,[0,8,24])]:
        poses(name,573,phase,ages,(4110,-3950,3468),24576,(3723,-3947,3468,8192,0))
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1
    for name,slot,phase,ages in [
        ('gut',714,17,[0,21,41]),('punch',714,19,[0,29,44]),('walk',714,36,[0,13,47]),
        ('spit',690,3,[0,24,51]),('smack',690,9,[0,36,55]),
        ('sting',880,26,[0,18,40]),('whip',880,27,[0,18,40])]:
        poses(name,slot,phase,ages,(3000,1095,-8755),0,(3000,1098,-8927,16384,0))
    step(6,[2,3]);step(225)
    assert read('current_map')[0]==0
    print('PASS 30 staged views and Vortex to NyLeve to Vortex reload',flush=True)
finally:
    s.close()

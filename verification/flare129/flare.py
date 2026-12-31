"""Hold a lit flare still and advance only the game clock in melonDS."""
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

def capture(name,camera,pos):
    base=w.symbols['campaign']
    seq=s.frame
    write(w.symbols['renderer_probe'],'8i',0x4d495252,*camera,0,seq)
    frames=[]
    old=w.rom_hash.startswith('caa91a540862') and name=='nyleve'
    for phase in range(9):
        for _ in range(10):
            write(base+2060,'I',1200+5*phase)
            write(base+3892,'15i',*(x<<16 for x in pos),0,0,0,480,5,0,14,0,256,4,0,0)
            step()
        assert read('renderer_probe','I',32)[0]==seq
        # Slot seven is FireEffect8 in props64. The fixed camera looks
        # along +X, leaving the body on the left of the flame.
        dst,size,rate,count,index,pixels=read('vx_stream','6I',24*7)
        assert read('debris_drawn')[0]==36
        if not old:
            assert dst and pixels and (size,rate,count,index)==(4096,12,8,phase%8)
        for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'):
            assert not read(k)[0],k
        frames.append(s.latest.crop((150,76,185,90)).tobytes())
        if phase in (0,3,6) or (name=="nyleve" and not old and phase<8):
            s.latest.save(out/f'{name}-{phase}.png')
    unique=len(set(frames))
    print(name,unique,'distinct flame crops, loop closed',frames[0]==frames[-1],flush=True)
    assert unique==(1 if old else 8) and frames[0]==frames[-1]
    write(base+3892,'15i',*([0]*15))
    write(w.symbols['renderer_probe'],'8i',*([0]*8))

try:
    step(190)
    step(6,[3]);step(240)
    assert read('current_map')[0]==0
    capture('vortex',(3723,-3947,3468,8192,0),(3883,-3947,3468))
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1
    capture('nyleve',(3283,-3492,4165,8192,0),(3320,-3492,4165))
    step(6,[2,3]);step(225)
    assert read('current_map')[0]==0
    capture('return',(3723,-3947,3468,8192,0),(3883,-3947,3468))
finally:
    s.close()

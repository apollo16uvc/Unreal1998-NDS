"""Place the player in front of WoodenBox10, equip the Automag and fire via L.
Leave the map actor, weapon simulation and all spawned debris untouched."""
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

try:
    step(190)
    step(6,[3]);step(240)
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1 and read('ny_ready')[0]
    box=read('campaign','I',4)[0]+44*801
    for _ in range(10):
        write(w.symbols['campaign_player'],'6i',3283<<16,-3510<<16,4165<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',0,-1250,0)
        assert s.read(box,"11i")[8:]==(3283,-3522,4039)
        write(w.symbols['combat'],'44I',1,0,0,0,0,0,0,50,0,*([0]*13),2,*([0]*18),0,0,0)
        step()
    peak_p=peak_v=0
    for i in range(121):
        peak_p=max(peak_p,read('diagnostic_hw_polygons')[0])
        peak_v=max(peak_v,read('diagnostic_hw_vertices')[0])
        if i in (0,12,24,32,40,55,90,120):
            print(i,read('retail_camera','6i'),s.read(box,'11i')[5:],read('combat','9i')[7:],read('debris_count')[0],read('debris_drawn')[0],flush=True)
            s.latest.save(out/f'shot{i}.png')
        step(1,[10] if i<32 else [])
        if i==40:
            assert read('combat','9i')[7:]==(48,2)
            assert s.read(box,'11i')[5]==100 and read('debris_count')[0]==12
            assert read('debris_omitted')[0]==0
            if 'wood_cmd1' in w.symbols:
                assert read('debris_drawn')[0]>12*4
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    assert peak_p<=2048 and peak_v<=6144
    print('PASS audio load errors',read('audio_load_errors')[0])
    print('PASS two shots, 12 fragments, clip released, peaks',peak_p,peak_v)
finally:
    s.close()

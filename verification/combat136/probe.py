"""Exercise the NyLeve Tentacle on the R99 walkway with a stationary player."""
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
    write(w.symbols['menu_settings']+52,'i',1)  # mute music for SFX comparison
    s.pcm.clear()
    # Isolate the encounter from NyLeve's existing patrols.
    for brute in (696,714,719,739,772,778,785,791,792):
        write(read('campaign','I',4)[0]+44*brute+8,'I',0)
    slot=594
    actor=read('campaign','I',4)[0]+44*slot
    x,y,z=2860,1180,-8765
    write(actor,'11i',0,0,1,0,-1,0,50,8192,x,y,z)
    write(w.symbols['campaign_player']+32,'2i',100,0)
    shots=[]
    phases=set()
    for frame in range(236):
        write(w.symbols['campaign_player'],'6i',(x+230)<<16,1110<<16,z<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',24576,850,0)
        step()
        hp=read('campaign_player','i',32)[0]
        state=s.read(actor,'11i')
        phases.add(state[5])
        if frame%30==0:print(frame,state[5:],hp,flush=True)
        for j in range(6,12):
            life,damage,flags=read('campaign','3I',3428+36*j+24)
            if life>415 and flags==1<<29 and (not shots or frame-shots[-1]>10):
                shots.append(frame)
                print('launch',frame,life,damage,state[5:],flush=True)
                assert damage==12
        if frame in (2,56,110,135,139,150,202):s.latest.save(out/f'tentacle{frame}.png')
    print('shots',shots,'HP',hp,'phases',sorted(phases),flush=True)
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    print('spike mesh submissions',read('sting_drawn')[0],'misses',read('sting_missed')[0],flush=True)
    assert len(shots)>=2 and read('sting_drawn')[0]>8 and read('sting_missed')[0]==0
    write(actor+8,'I',0)
    step(110)
    # The alarm guard has the fastest NyLeve refire settings. Test its
    # ordinary fight after the scripted encounter, without other Brutes.
    for slot in (778,714):
        actor=read('campaign','I',4)[0]+44*slot
        y=1110
        write(actor,'11i',0,0,1,0,-2,1,180,8192,x,y,z)
        write(w.symbols['campaign_player']+32,'2i',100,0)
        shots=[]
        for frame in range(195):
            write(w.symbols['campaign_player'],'6i',(x+450)<<16,y<<16,z<<16,0,0,0)
            write(w.symbols['retail_camera']+12,'3i',24576,-260,0)
            step()
            for j in range(6,12):
                life,damage,flags=read('campaign','3I',3428+36*j+24)
                if life>415 and flags==(1<<30)|((slot+1)<<12) and (not shots or frame-shots[-1]>10):
                    shots.append(frame)
                    assert damage==21
        print('Brute',slot,'launches',shots,flush=True)
        assert len(shots)>=3 and 18<=shots[1]-shots[0]<=22 and shots[2]-shots[1]>=60
        write(actor+8,'I',0)
        step(100)
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    print('PASS spike mesh, Brute volley spacing, audio and GPU diagnostics')
finally:
    s.close()

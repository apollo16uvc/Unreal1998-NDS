"""Exercise NyLeve horseflies and fish in melonDS with controlled player positions."""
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
    rom=Path(w.args.rom).read_bytes()
    fat,size=struct.unpack_from('<II',rom,72)
    bank,= [rom[a:b] for a,b in struct.iter_unpack('<II',rom[fat:fat+size]) if rom[a+4:a+12]==b'*maxmod*']
    offset=struct.unpack_from('<I',bank,12+4*259)[0]
    start,length,fmt,loop,freq=struct.unpack_from('<IIBBH',bank,offset+8)
    print('FlyBuzz sample',start,length,fmt,loop,freq)
    assert (start,length,fmt,loop,freq)==(1,3360,0,1,172)
    step(190)
    step(6,[3]);step(240)
    step(6,[2,3]);step(220)
    print("ready",read("ny_ready"),read("texture_vram_bytes"),read("vram_registry_failures"),read("vram_address_errors"),flush=True)
    assert read('current_map')[0]==1 and read('ny_ready')[0]
    write(w.symbols['menu_settings']+52,'i',1)  # mute music for SFX comparison
    s.pcm.clear()
    # Isolate the encounter from NyLeve's existing patrols.
    for brute in (696,714,719,739,772,778,785,791,792):
        write(read('campaign','I',4)[0]+44*brute+8,'I',0)
    import numpy as np
    import wave
    rate=s.av.timing.sample_rate
    def match(low,high):
        pcm=np.frombuffer(s.pcm,dtype='<i2').reshape(-1,2).mean(axis=1)
        pcm-=pcm.mean()
        n=round(rate*.4)
        fft=1<<(len(pcm)+n-1).bit_length()
        spec=np.fft.rfft(pcm,fft)
        energy=np.cumsum(np.r_[0,pcm**2])
        norm=np.sqrt(np.maximum(1,energy[n:]-energy[:-n]))
        path='wildlife137/flybuzz.wav'
        with wave.open('prebuilt/'+path) as sound:
            sample=np.frombuffer(sound.readframes(sound.getnframes()),dtype='u1').astype(float)-128
            speed=sound.getframerate()
        best=(0,0)
        for scale in np.arange(.997,1.0031,.0005):
            ref=np.interp(np.arange(n)*speed*scale/rate,np.arange(len(sample)),sample)
            ref-=ref.mean()
            score=np.fft.irfft(spec*np.fft.rfft(ref[::-1],fft),fft)[n-1:len(pcm)]/(np.linalg.norm(ref)*norm)
            lo,hi=int(low*rate),int(high*rate)
            window=score[lo:hi]
            best=max(best,(float(window.max()),float(lo+window.argmax())/rate))
        print('flybuzz peak %.3f at %.3f s'%best)
        return best[0]
    states=read('campaign','I',4)[0]
    def state(i):
        return s.read(states+44*i,'11i')
    def buzz():
        return read('buzz_loop','H')[0]
    def stand(x,y,z,yaw=24576):
        write(w.symbols['campaign_player'],'6i',x<<16,y<<16,z<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',yaw,-100,0)
        step()
    write(w.symbols['campaign_player']+32,'2i',100,0)
    count=946
    for slot,base,number,name in ((631,0,6,'flies'),(841,33,7,'fish')):
        x,y,z=state(slot)[8:]
        print(slot,x,y,z,flush=True)
        s.pcm.clear()
        hits=set()
        members=set()
        for frame in range(208):
            stand(x+(90 if frame<60 else 0),y,z)
            active=sum(state(count+base+j)[2] for j in range(number))
            members.add(active)
            hits.add(buzz())
            if frame in (24,52,124):
                print(frame,active,buzz(),state(count+base)[8:],read('campaign_player','i',32),flush=True)
                s.latest.save(out/f'{name}{frame}.png')
        print(name,'peak members',max(members),'buzz handles',sorted(hits),flush=True)
        assert max(members)==number
        if slot==631:
            assert max(hits)>0
            assert match(0,0.5)>0.12
            assert match(2.44,2.54)>0.08
        else:
            assert not buzz() and read('campaign_player','i',32)[0]<100
        # Follow a member from nearby to inspect the resident poses and skin.
        for frame in range(45):
            x,y,z=state(count+base)[8:]
            if slot==841 and frame>=30:
                stand(x,y-23,z+38,0)
            else:
                stand(x+(29 if slot==631 else 37),y-23,z)
            if frame in (8,18,30,34,38,44):s.latest.save(out/f"{name}_close{frame}.png")
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    print('PASS fly activation, buzz on/off, fish activation, health decrease, audio and GPU diagnostics')
finally:
    s.close()

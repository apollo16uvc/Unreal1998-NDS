"""Exercise the NyLeve Nali Rabbit on the R99 walkway with a stationary player."""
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
    slot=865
    actor=read('campaign','I',4)[0]+44*slot
    x,y,z=2860,1076,-8765
    def watch(distance=135,pitch=-1900,yaw=24576):
        write(w.symbols['campaign_player'],'6i',(x+distance)<<16,1099<<16,z<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',yaw,pitch,0)
        step()
        return s.read(actor,'11i')
    print('original placement',s.read(actor,'11i'),flush=True)
    write(actor,'11i',0,0,1,0,-1,0,0,8192,x,y,z)
    seen=set()
    for frame in range(160):
        state=watch()
        if state[5] not in seen:
            print('wander',frame,state,flush=True)
            seen.add(state[5])
        if frame in (8,20,45):s.latest.save(out/f'wander{frame}.png')
    assert 1 in seen and seen.intersection({44,45,46})
    # Trigger animation decisions without waiting for several minutes of grazing.
    s.pcm.clear()
    clips=set()
    for trial in range(24):
        write(actor,'11i',1000000,0,1,0,1,44,0,11500,x,y,z)
        for _ in range(4):state=watch()
        phase=state[5]
        if phase not in clips:
            print('graze',phase,'duration',state[4],flush=True)
            clips.add(phase)
            for _ in range(26):watch()
            s.latest.save(out/f'graze{phase}.png')
        if clips=={44,45,46}:break
    for _ in range(40):watch()
    assert clips=={44,45,46}
    # Match the first 300 ms of each sample against the mixed PCM. Search
    # a narrow pitch range for the DS hardware's quantized sample clock.
    import numpy as np
    import wave
    rate=s.av.timing.sample_rate
    def match(name,low=0,high=10):
        pcm=np.frombuffer(s.pcm,dtype='<i2').reshape(-1,2).mean(axis=1)
        pcm-=pcm.mean()
        n=round(rate*.3)
        fft=1<<(len(pcm)+n-1).bit_length()
        spec=np.fft.rfft(pcm,fft)
        energy=np.cumsum(np.r_[0,pcm**2])
        norm=np.sqrt(np.maximum(1,energy[n:]-energy[:-n]))
        path='rabbit135/'+name+'.wav'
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
        print(name,'peak %.3f at %.3f s'%best)
        return best[0]

    print('output Hz',rate,'frames',len(s.pcm)//4)
    call=match('rabbit_call')
    print('call score',call,flush=True)
    write(actor,'11i',0,0,1,0,-1,0,0,8192,x,y,z)
    phases=set()
    maximum=y
    for frame in range(112):
        state=watch(19 if frame<5 else 160,-450,27100)
        maximum=max(maximum,state[9])
        if state[5] not in phases:
            print('bump',frame,state,flush=True)
            phases.add(state[5])
        if frame in (14,26,54,76):s.latest.save(out/f'jump{frame}.png')
    print('max rise',maximum-y,'phases',sorted(phases),flush=True)
    assert 30 in phases and 47 in phases and maximum>y+40
    assert call>.4
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    print('PASS grazing, CallBn in mixed audio, contact, airborne jump, landing and diagnostics')
finally:
    s.close()

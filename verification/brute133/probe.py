"""Exercise the NyLeve Brute on the R99 walkway with a stationary player."""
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
    slot=714
    actor=read('campaign','I',4)[0]+44*slot
    x,y,z=2860,1110,-8765
    write(actor,'11i',0,0,1,0,-2,1,180,8192,x,y,z)
    write(w.symbols['campaign_player']+32,'2i',100,0)
    shots=[]
    hum=flight=stopped=False
    for frame in range(140):
        write(w.symbols['campaign_player'],'6i',(x+350)<<16,y<<16,z<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',24576,-260,0)
        step()
        hp=read('campaign_player','i',32)[0]
        ambient,rocket=read('brute_loop','2H')
        hum |= bool(ambient)
        flight |= bool(rocket)
        stopped |= flight and not rocket
        if frame%20==0:print(frame,s.read(actor,'11i')[5:],hp,ambient,rocket,flush=True)
        for j in range(6,12):
            life,damage,flags=read('campaign','3I',3428+36*j+24)
            if life>415 and flags==(1<<30)|((slot+1)<<12) and (not shots or frame-shots[-1]>10):
                shots.append(frame)
                print('launch',frame,life,damage,s.read(actor,'11i')[5:],flush=True)
                assert damage==21
        if frame in (10,24,46,74):s.latest.save(out/f'brute{frame}.png')
    print('shots',shots,'HP',hp,'hum',hum,'flight',flight,'ended',stopped,flush=True)
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    assert len(shots)>=2 and hp<100 and hum and flight and stopped
    # Match the first 150 ms of each sample against the mixed PCM. Search
    # a narrow pitch range for the DS hardware's quantized sample clock.
    import numpy as np
    import wave
    rate=s.av.timing.sample_rate
    def match(name,low=0,high=10):
        pcm=np.frombuffer(s.pcm,dtype='<i2').reshape(-1,2).mean(axis=1)
        pcm-=pcm.mean()
        n=round(rate*.15)
        fft=1<<(len(pcm)+n-1).bit_length()
        spec=np.fft.rfft(pcm,fft)
        energy=np.cumsum(np.r_[0,pcm**2])
        norm=np.sqrt(np.maximum(1,energy[n:]-energy[:-n]))
        path='nyleve/ny_brute3.wav' if name=='whip' else 'brute133/'+name+'.wav'
        with wave.open('prebuilt/'+path) as sound:
            sample=np.frombuffer(sound.readframes(sound.getnframes()),dtype='u1').astype(float)-128
            speed=sound.getframerate()*(73/64 if name=='br_fly' else 1)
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
    scores={name:match(name) for name in ['br_ignite','br_blast','br_fly','br_hum','br_walk1','br_walk2','whip']}
    assert min(scores['br_ignite'],scores['br_blast'],scores['br_fly'])>.5
    assert scores['whip']<.35
    print('PASS NyLeve volley, damage, moving audio handles and runtime diagnostics')
    for evade in (False,True):
        # Wait for the previous voices and projectiles to finish.
        write(actor+8,'I',0)
        step(130)
        write(actor,'11i',0,0,1,0,-2,1,180,8192,x,y,z)
        write(w.symbols['campaign_player']+32,'2i',100,0)
        s.pcm.clear()
        for frame in range(55):
            d=350 if evade and frame>=12 else 86
            write(w.symbols['campaign_player'],'6i',(x+d)<<16,y<<16,z<<16,0,0,0)
            write(w.symbols['retail_camera']+12,'3i',24576,-260,0)
            if frame==36:write(actor+8,'I',0)
            step()
            if frame==19 and not evade:s.latest.save(out/'melee.png')
        hp=read('campaign_player','i',32)[0]
        print('evade',evade,'HP',hp,flush=True)
        swing=match('whip',0,.23)
        contact=match('whip',.32,.68)
        assert swing>.4
        if evade:assert hp==100 and contact<.35
        else:assert hp<100 and contact>.4
    assert not read('audio_load_errors')[0]
    print('PASS melee swing, hit and evasion in rendered audio')
finally:
    s.close()

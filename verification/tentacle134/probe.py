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
        if frame in (2,56,110,135,150,202):s.latest.save(out/f'tentacle{frame}.png')
    print('shots',shots,'HP',hp,'phases',sorted(phases),flush=True)
    for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows','audio_load_errors'):
        assert not read(k)[0],k
    # Match the first 150 ms of each sample against the mixed PCM. Search
    # a narrow pitch range for the DS hardware's quantized sample clock.
    import numpy as np
    import wave
    rate=s.av.timing.sample_rate
    def match(name,low=0,high=10):
        pcm=np.frombuffer(s.pcm,dtype='<i2').reshape(-1,2).mean(axis=1)
        pcm-=pcm.mean()
        n=round(rate*(.78 if name=="tn_whip" else .31 if name=="tn_curl" else .15))
        fft=1<<(len(pcm)+n-1).bit_length()
        spec=np.fft.rfft(pcm,fft)
        energy=np.cumsum(np.r_[0,pcm**2])
        norm=np.sqrt(np.maximum(1,energy[n:]-energy[:-n]))
        path=('nyleve/' if name.startswith('ny_') else 'tentacle134/')+name+'.wav'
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
    scores={name:match(name) for name in ['ny_tentacle0','tn_curl','ny_tentacle3','tn_whip']}
    assert len(shots)>=2 and hp<100
    assert scores['ny_tentacle3']>.4
    assert scores['tn_whip']<.35
    print('PASS NyLeve dry Tentacle, repeated spikes, damage, mixed audio and runtime diagnostics')
    # Mebax is quiet under Yell1. Isolate the same cue on the return to hiding.
    write(actor+8,'I',0)
    step(140)
    s.pcm.clear()
    listener=read('campaign','48H',12664).index(slot)
    write(w.symbols['campaign']+12760+28*listener+12,'I',0)
    write(actor,'11i',0,0,1,0,-2,1,50,8192,x,1180,z)
    for frame in range(65):
        write(w.symbols['campaign_player'],'6i',(x+875)<<16,1110<<16,z<<16,0,0,0)
        step()
    print('lost sight',s.read(actor,'11i')[5:],flush=True)
    assert s.read(actor,'11i')[5]==41
    curl=match('tn_curl',0,.19)
    # Force the water flag at the same spot for an isolated Smack notify.
    for evade in (False,True):
        write(actor+8,'I',0)
        step(130)
        write(w.symbols['campaign']+11992,'Q',2**64-1)
        write(actor,'11i',0,0,1,0,-2,1,50,8192,x,1110,z)
        write(w.symbols['campaign_player']+32,'2i',100,0)
        s.pcm.clear()
        for frame in range(55):
            d=320 if evade and frame>=12 else 86
            write(w.symbols['campaign_player'],'6i',(x+d)<<16,1110<<16,z<<16,0,0,0)
            write(w.symbols['retail_camera']+12,'3i',24576,-260,0)
            step()
            if frame==24 and not evade:s.latest.save(out/'melee.png')
        hp=read('campaign_player','i',32)[0]
        print('evade',evade,'HP',hp,flush=True)
        swing=match('tn_whip',0,.23)
        contact=match('tn_hit',.48,.78)
        assert swing>.4
        if evade:assert hp==100 and contact<.35
        else:assert hp<100 and contact>.4
    assert not read('audio_load_errors')[0]
    print('PASS underwater swing, hit and evasion in rendered audio')
    write(w.symbols['campaign']+11992,'Q',0)
    tick=read('campaign','I',2060)[0]
    write(actor,'11i',0,0,1,tick,-2,2,0,8192,x,y,z)
    for frame in range(210):
        write(w.symbols['campaign_player'],'6i',(x+230)<<16,1110<<16,z<<16,0,0,0)
        write(w.symbols['retail_camera']+12,'3i',24576,-100,0)
        step()
        if frame in (94,130,150,200):
            state=s.read(actor,'11i')
            print('death',frame,state[5:],flush=True)
            if frame<135:assert state[9]==y
            s.latest.save(out/f'death{frame}.png')
    assert state[5]==14 and state[9]<y
    print('PASS delayed drop and landing')
finally:
    s.close()

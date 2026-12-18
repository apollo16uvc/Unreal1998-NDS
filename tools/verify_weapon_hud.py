"""DeSmuME fixture: move to real pickups, then use pad and touch controls."""
import argparse
import ctypes
import json
import lzma
import pathlib
import struct
import subprocess
from PIL import Image, ImageDraw
from libretro_session import Session

args=argparse.ArgumentParser()
args.add_argument('--out',type=pathlib.Path,default=pathlib.Path('build/status-demo'))
root=args.parse_args().out
root.mkdir(exist_ok=True)
symbols = {q[3]:int(q[0],16) for line in pathlib.Path('build/symbols.txt').read_text().splitlines()
           if len(q:=line.split())==4}
keys=set()
pointer=None
def controls(t, port, device, index, button):
    if port:return 0
    if device==1:return int(button in keys)
    if device==6 and pointer:
        x,y=pointer
        return {0:int((x+.5)/256*65536-32768),1:int((y+192.5)/384*65536-32768),2:1}.get(button,0)
    return 0
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls)
def read(name,fmt='I',offset=0):
    return s.read(symbols[name]+offset,fmt)
def write(name,fmt,offset,*values):
    data=struct.pack('<'+fmt,*values)
    ctypes.memmove(s.ram+symbols[name]+offset-0x02000000,data,len(data))
def pickup(map_name,cls):
    raw=pathlib.Path(f'build/nitrofs/maps/{map_name}.uds').read_bytes()
    chunks=struct.iter_unpack('<4I',raw[128:128+struct.unpack_from('<I',raw,12)[0]*16])
    _,offset,count,stride=next(q for q in chunks if q[0]==12)
    path=pathlib.Path(f'build/campaign/{map_name}/actors.json')
    catalog=json.loads(path.read_bytes() if path.exists() else lzma.decompress(path.with_suffix('.json.xz').read_bytes()))
    ids={a['export_index'] for a in catalog['actors'] if a['class_name']==cls}
    actor=next(a for n in range(count) if (a:=struct.unpack_from('<4H3h3H16i',raw,offset+stride*n))[9] in ids)
    write('campaign_player','3i',0,*(v*65536 for v in actor[4:7]))
    write('campaign_player','3i',12,0,0,0)
    write('retail_camera','2i',12,8192,0)

encoder=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24',
    '-s','512x212','-r','15','-i','-','-an','-c:v','libx264','-preset','veryfast','-crf','22',
    '-pix_fmt','yuv420p',str(root/'silent.mp4')],stdin=subprocess.PIPE)
audio=bytearray()
poses=set()
mag_states=set()
def step(frames,label=None):
    for _ in range(frames):
        s.pcm.clear()
        s.step()
        if label:
            audio.extend(s.pcm)
            if s.frame%4==0:
                shot=Image.new('RGB',(512,212))
                shot.paste(s.latest.crop((0,0,256,192)),(0,20))
                shot.paste(s.latest.crop((0,192,256,384)),(256,20))
                ImageDraw.Draw(shot).text((5,3),label,fill='white')
                encoder.stdin.write(shot.tobytes())
        if read('combat','i')[0]==1:
            mag_states.add(read('combat',offset=160)[0])
        if label=='Dispersion Pistol / stationary idle':
            poses.add(hash(read('last_pose','585h')))
def tap(x,y,label=None):
    global pointer
    pointer=x,y;step(9,label);pointer=None;step(9,label)
try:
    step(220)
    assert read('hud_ready')==(1,) and read('console_open')==(1,) and read('shown')==(0,)
    tap(240,180)
    assert read('console_open')==(0,) and read('shown')==(1,)
    streams=read('weapon_streams','2I')
    assert streams[0] and not streams[1] and read('mag_model')==(0,)
    assert read('weapon_texture_sizes','4I')==(32,32,0,0)
    assert read('mag_sounds','2i')==(0,0)
    assert read('vram_palette_live','3I')[2]==0
    assert sum(read('vram_palette_live','3I'))==read('palette_vram_bytes')[0]
    def screens(title):
        both=Image.new('RGB',(512,192))
        both.paste(s.latest.crop((0,0,256,192)))
        both.paste(s.latest.crop((0,192,256,384)),(256,0))
        both.save(root/title)
    screens('spawn.png')
    rack=s.latest.crop((192,160,256,192))
    assert len({rack.crop((2+i*6,0,8+i*6,32)).tobytes() for i in range(10)})==10
    strip=s.latest.crop((0,160,256,192)).tobytes()
    right=s.latest.crop((64,160,256,192)).tobytes()
    scene=s.latest.crop((0,136,256,160)).tobytes()
    pointer=(24,40);step(8);pointer=(90,40);step(8);pointer=None;step(8)
    assert s.latest.crop((0,160,256,192)).tobytes()==strip
    assert s.latest.crop((0,136,256,160)).tobytes()!=scene
    base_slot=s.latest.crop((201,160,206,192)).tobytes()
    # The Vortex clips provide ammo for later. Their unowned column stays blank.
    pickup('vortex','Clip');step(15)
    assert read('combat',offset=28)[0]>0
    assert s.latest.crop((201,160,206,192)).tobytes()==base_slot
    assert s.latest.crop((0,160,256,192)).tobytes()==strip
    tap(48,132)
    assert read('combat','i')==(-1,)
    before_translator=s.latest.crop((0,160,256,192)).tobytes()
    pickup('vortex','Translator');step(15)
    assert s.latest.crop((0,160,256,192)).tobytes()==before_translator
    assert read('campaign',offset=2072)==(1,)
    pickup('vortex','KevlarSuit');step(15)
    assert read('campaign_player','i',36)==(100,)
    armor_icon=s.latest.crop((0,160,64,192)).tobytes()
    assert armor_icon!=s.latest.crop((64,160,128,192)).tobytes()
    assert s.latest.crop((64,160,256,192)).tobytes()==right
    pickup('vortex','DispersionPistol');step(75,'Dispersion Pistol / pickup and draw')
    assert read('combat','i')==(0,)
    step(128,'Dispersion Pistol / stationary idle')
    vortex=s.latest.copy()
    # The world must occupy the top scanlines. GFX_VIEWPORT and BG maps have
    # opposite Y origins, so checking the overlay alone misses a misplaced view.
    assert len(set(vortex.crop((0,0,256,8)).get_flattened_data()))>8
    assert vortex.crop((0,160,64,192)).tobytes()==armor_icon
    assert len(set(vortex.crop((128,160,152,192)).get_flattened_data()))>16
    def digit_color(x):
        pixels=list(s.latest.crop((x+24,163,x+64,189)).get_flattened_data())
        green=sum(g>r+45 and g>b+45 for r,g,b in pixels)
        red=sum(r>g+45 and r>b+45 for r,g,b in pixels)
        return 'red' if red>green and red>30 else 'green' if green>30 else 'none'
    assert digit_color(0)=='green' and digit_color(64)=='red' and digit_color(128)=='green'
    # Pause regeneration; check every native bar height, the stable weapon
    # shortcut and the separate exact count on the ammo icon.
    keys.add(3);step(8);keys.clear();step(8)
    initial_health=read('campaign_player','i',32)[0]
    for hp in [25,100,199,24,initial_health]:
        write('campaign_player','i',32,hp);step(10)
        assert digit_color(64)==('red' if hp<25 else 'green')
        if hp==100:screens('health-100.png')
    tiles=[]
    shortcut=vortex.crop((195,164,200,171)).tobytes()
    for h in range(17):
        ammo=(50*h+15)//16
        write('combat','I',24,ammo);step(8)
        assert digit_color(128)==("red" if ammo<10 else "green")
        tiles.append(s.latest.crop((195,174,199,190)).tobytes())
        assert s.latest.crop((195,164,200,171)).tobytes()==shortcut
        assert s.latest.crop((201,160,206,192)).tobytes()==base_slot
    assert len(set(tiles))==17
    keys.add(3);step(8);keys.clear();step(8)
    both=Image.new('RGB',(512,192))
    both.paste(vortex.crop((0,0,256,192)));both.paste(vortex.crop((0,192,256,384)),(256,0))
    both.save(root/'vortex.png')
    assert len(poses)>8, 'Idle frames did not reach the rendered mesh'
    keys.add(8);step(8,'Primary fire');keys.clear();step(40,'Primary fire')
    keys.add(1);step(72,'Secondary fire / hold to charge');keys.clear();step(35,'Secondary fire / release')
    pickup('vortex','TranslatorEvent');step(15)
    assert read('campaign',offset=2076)==(1,), 'Retail translator message missing'
    keys.add(9);step(8);keys.clear();step(8)
    tap(112,132,'Translator / tap to open')
    assert read('campaign',offset=2076)==(1,) and read('shown')==(0,)
    step(55,'Translator / tap to open');tap(150,181,'Translator / tap to close')
    assert read('campaign',offset=2076)==(0,) and read('shown')==(1,)
    inventory=s.latest.crop((0,192,256,384)).tobytes()
    assert len(set(s.latest.crop((0,312,32,336)).get_flattened_data()))>24
    for visible in (1,0):
        tap(240,180)
        assert read('console_open')==(visible,) and read('shown')==(1-visible,)
    assert s.latest.crop((0,192,256,384)).tobytes()==inventory
    for muted in (1,0):
        keys.update((9,11));step(8);keys.clear();step(8)
        assert read('music_muted')==(muted,) and read('campaign',offset=2076)==(0,)
    # Start on an empty inventory slot, then drag onto an owned one.
    saved_yaw=read('retail_camera','i',12)[0]
    pointer=(249,157);step(8);pointer=(17,133);step(8);pointer=None;step(8)
    assert read('retail_camera','i',12)[0]!=saved_yaw and read('combat','i')==(0,)
    keys.update((2,3));step(15);keys.clear();step(90)
    assert read('current_map')==(1,) and read('mag_model')==(0,)
    # Locate the inventory by its first live item, allowing for trailing padding.
    campaign_size=next(int(q[1],16) for line in pathlib.Path('build/symbols.txt').read_text().splitlines()
                       if len(q:=line.split())==4 and q[3]=='campaign')
    pickup('nyleve','Flare');step(15)
    target=(0,1)+(0,)*11
    amount_offset=next(i for i in range(campaign_size-48,campaign_size-39,2)
                       if read('campaign','13H',i)==target)
    before_items=s.latest.crop((0,160,128,192)).tobytes()
    def meter(item):
        cell=(3,4,5,6,7,12,13,14,15,19,20,21,22)[item]
        row,col=divmod(cell,8)
        left=32*col
        y=192+120+24*row+15
        return sum(min(s.latest.getpixel((left+x,y))[:3])>=248 for x in range(1,31))
    assert meter(1)==3 and meter(0)==0
    # Synthetic later-map inventory, shown separately from the retail run.
    # Touch actions, drain, icon bars and the top readouts use the normal ROM.
    for item,amount in [(1,4),(2,401),(5,300),(12,50)]:
        write('campaign','H',amount_offset+2*item,amount)

    step(12)
    assert s.latest.crop((0,160,128,192)).tobytes()==before_items
    assert [meter(i) for i in (0,1,2,5,12)]==[0,12,15,7,30]
    fixture=Image.new('RGB',(512,192))
    fixture.paste(s.latest.crop((0,0,256,192)));fixture.paste(s.latest.crop((0,192,256,384)),(256,0))
    fixture.save(root/'charge-fixture.png')
    tap(176,132);step(60)
    assert read('campaign','H',amount_offset+4)[0]<400 and meter(2)<15
    tap(176,132)
    for item in (2,5,12):write('campaign','H',amount_offset+2*item,0)
    write('campaign','H',amount_offset+2,1);step(12)

    pickup('nyleve','AutoMag');step(78,'AutoMag / pickup and draw')
    assert read('combat','i')==(1,) and read('mag_model')[0] and all(read('weapon_streams','2I'))
    assert read('weapon_texture_sizes','4I')==(32,32,32,32)
    assert s.latest.crop((201,160,206,192)).tobytes()!=base_slot
    with_flare=s.latest.crop((0,160,96,192)).tobytes()
    loaded=Image.new('RGB',(512,192))
    loaded.paste(s.latest.crop((0,0,256,192)));loaded.paste(s.latest.crop((0,192,256,384)),(256,0))
    loaded.save(root/'nyleve.png')
    # Full-campaign layout fixture. All twenty-three buttons share their
    # gameplay hit boxes, including the ASMD directly below the Razor.
    assert read('combat','I',88)==(3,)
    saved_amounts=read('campaign','13H',amount_offset)
    write('combat','I',88,1023)
    write('campaign','13H',amount_offset,0,4,400,20000,2,300,3,100,150,500,130,50,25)
    step(8)
    full=Image.new('RGB',(512,192))
    full.paste(s.latest.crop((0,0,256,192)));full.paste(s.latest.crop((0,192,256,384)),(256,0))
    full.save(root/'full-inventory.png')
    assert all(meter(i)>0 for i in range(1,13))
    write('combat','I',88,3)
    write('campaign','13H',amount_offset,*saved_amounts)
    step(8)
    before=s.latest.crop((128,312,160,336)).tobytes()
    tap(144,132,'Flare / tap to throw')
    assert s.latest.crop((128,312,160,336)).tobytes()!=before
    assert s.latest.crop((0,160,96,192)).tobytes()==with_flare
    saved_yaw=read('retail_camera','i',12)[0]
    pointer=(24,80);step(8);pointer=(90,140);step(8);pointer=None;step(8)
    assert read('retail_camera','i',12)[0]!=saved_yaw and read('combat','i')==(1,)
    tap(16,132,'Tap Dispersion Pistol');step(78,'Dispersion Pistol / equip')
    assert read('combat','i')==(0,)
    tap(48,132,'Tap AutoMag');step(80,'AutoMag / equip')
    assert read('combat','i')==(1,)
    for _ in range(90*45):
        if read('combat',offset=160)==(1,):break
        step(1)
    assert read('combat',offset=160)==(1,), 'AutoMag never entered Twiddle'
    step(46,'AutoMag / random idle twiddle')
    shot=Image.new('RGB',(512,192))
    shot.paste(s.latest.crop((0,0,256,192)));shot.paste(s.latest.crop((0,192,256,384)),(256,0))
    shot.save(root/'hud.png')
    step(70,'AutoMag / random idle twiddle')
    keys.add(8);step(32,'AutoMag / primary fire');keys.clear();step(35,'AutoMag / primary fire')
    keys.add(1);step(80,'AutoMag / alternate fire');keys.clear();step(40,'AutoMag / alternate fire')
    assert {0,1,2,3,4,5,7,8,9,10,11} <= mag_states
    assert read('diagnostic_overflows')==(0,)
    assert read('mag_sounds','2i')==(1,1)
    assert not any(read(k)[0] for k in ('vram_address_errors','vram_registry_failures','vram_palette_spills','vram_texture_spills'))
    keys.update((2,10,11));step(15);keys.clear();step(15)
    assert read('combat','i')==(-1,) and not read('mag_model')[0]
    assert not read('weapon_streams','2I')[1] and read('mag_sounds','2i')==(0,0)
    assert read('weapon_texture_sizes','4I')==(32,32,0,0)
    pickup('nyleve','AutoMag');step(50)
    assert read('combat','i')==(1,) and read('mag_model')[0] and read('mag_sounds','2i')==(1,1)
    print('PASS',len(poses),'stationary Dispersion mesh poses, AutoMag states',sorted(mag_states),flush=True)
finally:
    encoder.stdin.close();encoder.wait()
    s.close()
subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(root/'silent.mp4'),'-f','s16le','-ar',
    str(round(s.av.timing.sample_rate)),'-ac','2','-i','pipe:0','-c:v','copy','-c:a','aac',
    '-b:a','48k','-shortest','-movflags','+faststart',str(root/'weapons.mp4')],input=audio,check=True)
(root/'silent.mp4').unlink()

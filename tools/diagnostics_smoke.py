"""One-minute controller-only check of the hardware panel, inventory and travel."""
import array
import json
from pathlib import Path
from PIL import Image
from libretro_session import Session

symbols = {p[3]:int(p[0],16) for line in Path('build/symbols.txt').read_text().splitlines()
           if len(p:=line.split())==4}
def controls(t,port,device,index,b):
    keys=set()
    if not port and device==6 and any(x<=t<x+.15 for x in (4,8,12,16)):
        return {0:28800,1:30805,2:1}.get(b,0)  # Touch (240,180) on the lower screen.
    if any(x<=t<x+.15 for x in (20,30,40,50)):keys.update((2,3))
    return int(port==0 and device==1 and b in keys)

s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls)
rows=[]
def read(name,fmt='I'):
    return s.read(symbols[name],fmt)

try:
    for frame in range(round(60*s.av.timing.fps)):
        s.step()
        if frame not in (170,410,650,880,1110,1400,2000,2600,3200):continue
        row={k:read(k)[0] for k in (
            'console_open','shown','diagnostic_hw_polygons','diagnostic_hw_vertices',
            'peak_polygons','peak_vertices','min_free','low_fps','total_scene_polygons',
            'total_scene_vertices','diagnostic_overflows','diagnostic_underflows',
            'current_map','ram_free_bytes','texture_vram_bytes','palette_vram_bytes')}
        row['arm7']=read('arm7_diagnostics','10I')
        row['textures']=read('vram_texture_live','4I')
        row['palettes']=read('vram_palette_live','3I')
        rows.append(row)
        sub=s.latest.crop((0,192,256,384))
        assert len(sub.getcolors(49152) or [])>1,'Bottom screen is blank'
        if frame in (170,410,650,1400):
            both=Image.new('RGB',(512,192))
            both.paste(s.latest.crop((0,0,256,192)))
            both.paste(sub,(256,0))
            both.save(f'build/diagnostics-{frame}.png')
    assert max(abs(v) for v in array.array('h',s.pcm))>256,'No audio'
finally:
    s.close()
Path('build/diagnostics-smoke.json').write_text(json.dumps(rows,indent=2))
assert [r['console_open'] for r in rows]==[1,0,1,0,1,1,1,1,1]
assert [r['current_map'] for r in rows]==[0,0,0,0,0,1,0,1,0]
for r in rows:
    a=r['arm7']
    assert a[0]==0x44535432 and a[2]==98304 and a[3]+a[4]==a[2]
    assert a[7]<=16 and a[8]<=14 and a[9]<=16
    assert r['shown']==1-r['console_open']
    assert 0<r['diagnostic_hw_polygons']<=r['peak_polygons']<=2048
    assert 0<r['diagnostic_hw_vertices']<=r['peak_vertices']<=6144
    assert r['total_scene_vertices']>=r['total_scene_polygons']*3
    assert not r['diagnostic_overflows'] and not r['diagnostic_underflows']
    assert 0<r['min_free']<=r['ram_free_bytes']
    assert r['ram_free_bytes']<4194304
    assert sum(r['textures'])==r['texture_vram_bytes']<=524288
    assert sum(r['palettes'])==r['palette_vram_bytes']<=81920 and r['palettes'][2]==0
    assert 0<r['low_fps']<=310
print('PASS hardware panel at boot, four inventory toggles, four map changes, audio, RAM, VRAM and GPU sampling')

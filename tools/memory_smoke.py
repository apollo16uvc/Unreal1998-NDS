"""One minute of input-only map switching; read allocator counters from RAM."""
import json,pathlib
from libretro_session import Session

symbols={p[3]:int(p[0],16) for line in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=line.split())==4}
def controls(t,port,device,index,button):
    return int(not port and device==1 and button in (2,3) and any(start<=t<start+.2 for start in (10,20,30,40)))
session=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls)
rows=[]
for frame in range(round(60*session.av.timing.fps)):
    session.step();t=frame/session.av.timing.fps
    if any(abs(t-target)<.5/session.av.timing.fps for target in (8,18,28,38,48,58)):
        row={'t':round(t,2)}
        for key in ('current_map','ram_free_bytes','texture_vram_bytes','palette_vram_bytes'):
            row[key]=session.read(symbols[key],'I')[0]
        if 'ram_used_bytes' in symbols:
            row['ram_used_bytes']=session.read(symbols['ram_used_bytes'],'I')[0]
        else:
            row['ram_used_bytes']=4194304-row['ram_free_bytes']
        rows.append(row)
session.close()
assert len(rows)==6 and [r['current_map'] for r in rows]==[0,1,0,1,0,0],rows
for row in rows:
    assert 0<row['ram_free_bytes']<4194304 and row['ram_used_bytes']+row['ram_free_bytes']==4194304
    assert row['texture_vram_bytes']<=512*1024 and row['palette_vram_bytes']<=96*1024
for map_index in (0,1):
    selected=[r for r in rows if r['current_map']==map_index]
    for key in ('texture_vram_bytes','palette_vram_bytes'):
        assert len({r[key] for r in selected})==1,(map_index,key,selected)
    assert max(r['ram_used_bytes'] for r in selected)-min(r['ram_used_bytes'] for r in selected)<16*1024,selected
pathlib.Path('build/memory-smoke.json').write_text(json.dumps(rows,indent=2)+'\n')
print('PASS: 60 seconds, four input-only map switches, stable resident VRAM and RAM counters')
print(json.dumps(rows,indent=2))

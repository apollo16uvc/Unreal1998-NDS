import ctypes,struct,sys,json
from pathlib import Path
from libretro_session import Session
rev='53'
out=Path(__file__).parent
root=out.parent/'vortex53'
sym={r[3]:int(r[0],16) for line in ((root if rev=='53' else root.parent/'vortex51')/'symbols.txt').read_text().splitlines() if len(r:=line.split())==4}
s=Session('tooling/desmume_libretro.so','unreal-ds.nds' if rev=='53' else 'history/51/unreal-ds.nds',lambda *args:0)
def get(k):return s.read(sym[k],'I')[0]
def write(k,offset,data):ctypes.memmove(s.ram+sym[k]+offset-0x2000000,data,len(data))
for i in range(320):s.step()
write('combat',0,struct.pack('<i',0))
write('combat',88,struct.pack('<i',1))
write('combat',24,struct.pack('<i',50))
from PIL import Image
rows=[]
skips=[]
costs=[]
timings=[]
sheet=Image.new("RGB",(4*128,9*80))
poses=json.loads((root/'poses.json').read_text())
targets=json.loads((root/'targets.json').read_text())
poses.extend(targets)
poses.extend([[-5074,-4510,1741,29280,0]]*2)
# Paused renderer probes. Inject the four campaign gib meshes and a flare
# separately, in standing view. ARM9 offsets are checked by offsets.c.
def debris(items):
    write("campaign",3892,bytes(60*32))
    for k,(mesh,tex) in enumerate(items):
        pos=(-5074-175+int((k-1.5)*80),-4510,1741-260-int((k-1.5)*60))
        record=[v*65536 for v in pos]+[0]*3+[600,5 if mesh==14 else 3,0,mesh,tex,256,0,0,0]
        write("campaign",3892+k*60,struct.pack("<15i",*record))

import hashlib
sync=[]
for n,pose in enumerate(poses,1):
    if n==83:debris([(15,6),(16,7),(17,8),(12,4)])
    if n==84:debris([(14,0)])
    samples=[]
    completed=[]
    epochs=set()
    for j in range(64):
        write('renderer_probe',0,struct.pack('<8i',0x4d495252,*pose,1,n))
        s.step()
        epoch=get('render_epoch')
        if epoch%2 or epoch in epochs or s.read(sym['renderer_probe']+32,'I')[0]!=n:continue
        epochs.add(epoch)
        if len(epochs)==10:break
    assert len(epochs)==10
    visible=s.read(sym["visible_props"],"60H")[:get("visible_prop_count")]
    result=s.read(sym['renderer_probe']+32,'32I')
    count=result[2]
    data={name:get(name) for name in """world_saved world_source_triangles world_omitted_triangles prop_polygons prop_points prop_omitted mover_drawn mover_points debris_drawn debris_points weapon_polygons weapon_vertices fx_polygons fx_vertices flash_extra_polys flash_extra_vertices fan_extra_polys fan_extra_vertices total_scene_polygons total_scene_vertices diagnostic_hw_polygons diagnostic_hw_vertices diagnostic_overflows diagnostic_underflows profile_visibility profile_submission""".split()}
    data.update(view=n,pose=pose,props=visible,drawn=count,skips=result[3],nodes=result[4],faces=s.read(sym['visible_triangles'],str(count)+'H'),sorted=s.read(sym['sorted_triangles'],str(count)+'H'),movers=s.read(sym['visible_movers'],'128H')[:get('visible_mover_count')])
    sync.append(data)
import gzip
with gzip.open(out/'views.json.gz','wt') as f:json.dump(sync,f)
s.close()

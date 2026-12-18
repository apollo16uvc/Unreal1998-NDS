import ctypes,struct,sys,json
from pathlib import Path
from libretro_session import Session
rev='53'
mode="paired"
root=Path(__file__).parent
sym={r[3]:int(r[0],16) for line in ((root if rev=='53' else root.parent/'vortex51')/'symbols.txt').read_text().splitlines() if len(r:=line.split())==4}
s=Session('tooling/desmume_libretro.so','unreal-ds.nds' if rev=='53' else 'history/51/unreal-ds.nds',lambda *args:0)
def get(k):return s.read(sym[k],'I')[0]
def write(k,offset,data):ctypes.memmove(s.ram+sym[k]+offset-0x2000000,data,len(data))
for i in range(320):s.step()
if mode=='off':write('world_links',0,bytes(4))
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
    on=s.latest.crop((0,0,256,160)).convert("RGB")
    saved=get("world_saved")
    poly,points=get("total_scene_polygons"),get("total_scene_vertices")
    addr=sym["world_links"]
    links=ctypes.string_at(s.ram+addr-0x2000000,4)
    # Disable strip lookup and force one re-sort with a one-unit yaw nudge.
    for j in range(80):
        write("world_links",0,bytes(4))
        tmp=list(pose)
        if len(epochs)==10:tmp[3]+=1
        write("renderer_probe",0,struct.pack("<8i",0x4d495252,*tmp,1,n))
        s.step()
        epoch=get("render_epoch")
        if epoch%2 or epoch in epochs:continue
        epochs.add(epoch)
        if len(epochs)==17:break
    assert len(epochs)==17 and not get("world_saved"),(n,len(epochs),get("world_saved"))
    off=s.latest.crop((0,0,256,160)).convert("RGB")
    from PIL import ImageChops
    diff=ImageChops.difference(on,off)
    pixels=sum(any(p) for p in diff.get_flattened_data())
    if pixels>1000 and n in (51,56,67):
        on.save(f"/tmp/on{n}.png")
        off.save(f"/tmp/off{n}.png")
    sync.append([n,saved,poly,get("total_scene_polygons"),points,get("total_scene_vertices"),pixels])
    write("world_links",0,links)
    if n%10==0:print(n,pixels,flush=True)
import csv
with (root/"paired.csv").open("w") as f:
    w=csv.writer(f)
    w.writerow(["view","saved","polygons_on","polygons_off","vertices_on","vertices_off","changed_pixels"])
    w.writerows(sync)
s.close()

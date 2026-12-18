import ctypes,struct,sys,json
from pathlib import Path
from libretro_session import Session
rev=sys.argv[1]
root=Path(__file__).parent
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
    sync.append([get('total_scene_polygons'),get('total_scene_vertices'),get('world_saved'),visible,hashlib.sha256(s.latest.crop((0,0,256,160)).tobytes()).hexdigest()])
    sync[-1].extend([get(k) for k in ('mover_drawn','prop_polygons','prop_omitted','world_omitted_triangles','world_source_triangles','diagnostic_overflows','diagnostic_underflows','profile_visibility','profile_submission','ram_free_bytes','mover_omitted','debris_omitted','diagnostic_hw_polygons','diagnostic_hw_vertices')])
    sync[-1].append(s.read(sym['visible_movers'],'128H')[:get('visible_mover_count')])
    s.latest.crop((0,0,256,160)).save('/tmp/v'+rev+'_'+str(n)+'.png')
    if n>=83:print(n,get("debris_drawn"),get("debris_count"),flush=True)
    timings.append([visible, samples])
    if n>48:
        sheet.paste(s.latest.crop((0,0,256,160)).resize((128,80)),(((n-49)%4)*128,((n-49)//4)*80))
    assert s.read(sym['renderer_probe']+32,'I')[0]==n
    costs.append([get('world_saved'),get('ram_free_bytes')])
    skips.append([get(k) for k in ('prop_omitted','debris_omitted','mover_omitted','world_omitted_triangles','fx_omitted')])
    rows.append([get(k) for k in ('total_scene_polygons','total_scene_vertices','total_scene_omissions','diagnostic_hw_polygons','diagnostic_hw_vertices','diagnostic_overflows','diagnostic_underflows')])
(root/f'sync{rev}.json').write_text(json.dumps(sync))
s.close()

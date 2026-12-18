"""Controlled renderer views, not gameplay: read/write debug camera + weapon fixture."""
import argparse,ctypes as C,gzip,json,pathlib,struct,math
from libretro_session import Session
p=argparse.ArgumentParser();p.add_argument('--before',action='store_true');p.add_argument('--no-detail',action='store_true');a=p.parse_args();tag='before' if a.before else ('after-no-detail' if a.no_detail else 'after')
out=pathlib.Path('build/memory-comparison');out.mkdir(exist_ok=True)
if a.before:
 rom=out/'before.nds'
 with gzip.open('build/pre-memory.nds.gz','rb') as f:rom.write_bytes(f.read())
 symbols_path='build/pre-memory-symbols.txt'
else:rom=pathlib.Path('unreal-ds.nds');symbols_path='build/symbols.txt'
sym={p[3].split('.')[0]:int(p[0],16) for l in pathlib.Path(symbols_path).read_text().splitlines() if len(p:=l.split())==4}
with gzip.open('build/mixed-texture-campaign/telemetry.json.gz','rt') as f:run=json.load(f)
s=Session('tooling/desmume_libretro.so',str(rom),lambda *a:0)
for _ in range(150):s.step()
if a.no_detail:
 detail_bytes=next(int(p[1],16) for l in pathlib.Path(symbols_path).read_text().splitlines() if len(p:=l.split())==4 and p[3]=='detail_ids')
 C.memset(s.ram+sym['detail_ids']-0x02000000,0,detail_bytes)
def write(k,v):C.memmove(s.ram+sym[k]-0x02000000,struct.pack('<I',v),4)
def step(cam,case):
 C.memmove(s.ram+sym['renderer_probe']-0x02000000,struct.pack('<8i',0x4d495252,*cam[:5],1,case),32);s.step();return s.read(sym['render_epoch'],'I')[0]//2
results=[]
for case,(label,t) in enumerate([('Door 2m25s',145),('Gun corridor',224),('Cargo slow view',261),('Execution room',40)],1):
 C.memmove(s.ram+sym['campaign']-0x02000000+2060,struct.pack('<I',120),4)
 r=min((r for r in run if r['map']==0),key=lambda r:abs(r['t']-t));cam=r['camera'][:5]
 words=[0]*40;words[0]=0 if r['weapon']==0 else -1;words[6]=50;words[22]=1;words[25]=14;words[26]=2;words[28]=120;words[30]=case
 C.memmove(s.ram+sym['combat']-0x02000000,struct.pack('<40i',*words),160)
 for _ in range(90):epoch=step(cam,case)
 row=dict(scene=label)
 for moving in (False,True):
  begin=epoch
  for n in range(360):
   v=cam.copy()
   if moving:
    phase=n%120/120*math.tau;v[0]+=round(8*math.sin(phase));v[2]+=round(8*math.cos(phase));v[3]=(v[3]+round(768*math.sin(phase)))&32767
   epoch=step(v,case)
  row['moving_fps' if moving else 'fixed_fps']=(epoch-begin)/(360/s.av.timing.fps)
 for _ in range(30):step(cam,case)
 s.latest.save(out/(tag+'-'+str(case)+'.png'))
 for k in ['ram_free_bytes','texture_vram_bytes','palette_vram_bytes','total_scene_polygons','total_scene_vertices','detail_uploads','profile_visibility','profile_submission','palette_vram_bytes','vram_address_errors']:
  if k in sym:row[k]=s.read(sym[k],'I')[0]
 results.append(row);print(row,flush=True);s.pcm.clear()
s.close();(out/(tag+'.json')).write_text(json.dumps(results,indent=2)+'\n')
if a.before:rom.unlink()

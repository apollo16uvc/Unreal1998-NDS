"""Same-ROM paused moving-camera ablation of HUD formatting and GPU-counter sampling.
RAM writes configure debug camera, a default gun fixture and cadence counters;
this is a renderer diagnostic, never a gameplay-completion claim.
"""
import argparse,subprocess,sys,concurrent.futures,os
import ctypes as C,gzip,hashlib,json,math,pathlib,statistics,struct
from libretro_session import Session
root=pathlib.Path(os.environ.get('DS_CONSOLE_AUDIT_DIR','build/console-audit'));root.mkdir(exist_ok=True)
symbols={p[3].split('.')[0]:int(p[0],16) for l in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=l.split())==4}
with gzip.open('verification/vortex12/telemetry.json.gz','rt') as f:run=json.load(f)
poses=[]
for label,t in [('Door',145),('Gun corridor',165),('Final lift',199),('Execution room',19)]:
 row=min((r for r in run if r['map']==0),key=lambda r:abs(r['t']-t));poses.append(dict(name=label,t=t,camera=row['camera'],armed=row['weapon']==0))
variants=[('normal',False,False,0),('no_hud',True,False,0),('no_gpu_sample',False,True,0),('neither',True,True,0),('inventory',False,False,1)]
parser=argparse.ArgumentParser();parser.add_argument('--only');args=parser.parse_args()
if args.only is None:
 def worker(v):
  with (root/(v[0]+'.log')).open('w') as stream:
   subprocess.run([sys.executable,__file__,'--only',v[0]],stdout=stream,stderr=stream,check=True)
 with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:list(pool.map(worker,variants))
 results=[r for v in variants for r in json.loads((root/(v[0]+'.json')).read_text())]
 (root/'results.json').write_text(json.dumps(dict(rom_sha256=hashlib.sha256(pathlib.Path('unreal-ds.nds').read_bytes()).hexdigest(),poses=poses,results=results,scope=__doc__),indent=2)+'\n')
 print(json.dumps(results,indent=2));sys.exit(0)
results=[]
for name,nohud,nogpu,page in variants:
 if name!=args.only:continue
 s=Session('tooling/desmume_libretro.so','unreal-ds.nds',lambda *a:0)
 for _ in range(150):s.step()
 def write(key,value):C.memmove(s.ram+symbols[key]-0x02000000,struct.pack('<I',value),4)
 def camera_step(cam,case):
  C.memmove(s.ram+symbols['renderer_probe']-0x02000000,struct.pack('<8i',0x4d495252,*cam[:5],1,case),32)
  if nohud:write('hud_frame',s.read(symbols['vblank_counter'],'I')[0])
  if nogpu:write('diagnostic_frame',1)
  write('console_open',1-page)
  s.step()
  return s.read(symbols['render_epoch'],'I')[0]//2
 for pi,p in enumerate(poses):
  # Combat is all 32-bit words. owned index 22, then animation state fields.
  words=[0]*40;words[0]=0 if p['armed'] else -1;words[6]=50;words[22]=1;words[23]=0;words[24]=0;words[25]=14;words[26]=2;words[28]=120;words[30]=pi+1
  C.memmove(s.ram+symbols['combat']-0x02000000,struct.pack('<40i',*words),160)
  base=p['camera'][:5]
  for _ in range(90):epoch=camera_step(base,pi+1)
  begin=last=epoch;windows=[];window=begin;length=120
  for n in range(length*3):
   phase=(n%length)/length*math.tau;cam=base.copy();cam[0]+=round(8*math.sin(phase));cam[2]+=round(8*math.cos(phase));cam[3]=(cam[3]+round(768*math.sin(phase)))&32767
   last=camera_step(cam,pi+1)
   if (n+1)%length==0:windows.append((last-window)/(length/s.av.timing.fps));window=last
  if nohud:assert 0<=s.read(symbols['vblank_counter'],'I')[0]-s.read(symbols['hud_frame'],'I')[0]<=12
  if nogpu:assert s.read(symbols['diagnostic_frame'],'I')[0]<=2
  row=dict(variant=name,pose=p['name'],fps=(last-begin)/(length*3/s.av.timing.fps),windows=windows,source_polygons=s.read(symbols['total_scene_polygons'],'I')[0],source_vertices=s.read(symbols['total_scene_vertices'],'I')[0])
  results.append(row);print(json.dumps(row),flush=True)
  s.pcm.clear()
 s.close()
(root/(args.only+'.json')).write_text(json.dumps(results,indent=2)+'\n')

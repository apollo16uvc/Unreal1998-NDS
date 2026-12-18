"""Deterministic renderer-only benchmark; paused scene, moving debug camera.

Three one-second motion windows per pose/range. Counts completed DS submissions,
not cached HUD FPS or host emulator throughput. This is not a gameplay run.
"""
import argparse,ctypes as C,hashlib,json,math,pathlib,statistics,struct,time
from PIL import Image
from libretro_session import Session

p=argparse.ArgumentParser();p.add_argument('--variant',required=True);p.add_argument('--culling',type=int,required=True);p.add_argument('--lod',type=int,required=True);p.add_argument('--out',required=True,type=pathlib.Path);p.add_argument('--poses',default='build/render-matrix/poses.json');p.add_argument('--ranges',nargs='+',type=int,default=[600,1200,2400]);p.add_argument('--rom',default='unreal-ds.nds');p.add_argument('--symbols',default='build/symbols.txt');a=p.parse_args()
a.out.mkdir(parents=True,exist_ok=True)
symbols={q[3].split('.')[0]:int(q[0],16) for l in pathlib.Path(a.symbols).read_text().splitlines() if len(q:=l.split())==4}
s=Session('tooling/desmume_libretro.so',a.rom,lambda *args:0);fps=s.av.timing.fps
for _ in range(120):s.step()
poses=json.loads(pathlib.Path(a.poses).read_text());results=[];case=0;started=time.monotonic()
fields=['mirror_active','mirror_triangles','mirror_pixels','mirror_ticks','mirror_mask_ticks','mirror_world_ticks','mirror_actor_ticks','mirror_upload_ticks','hud_fps','visibility_ticks','submission_ticks','ram_free_bytes','submitted_vertices','world_source_triangles','world_omitted_source','prop_polygons','prop_omitted','mover_polygons','lod_near','lod_medium','lod_far','portal_culled','wall_culled','texture_vram_bytes','palette_vram_bytes']
extra_names=['far_clip','culling','lod','submitted_polygons','ram_used_bytes','lod_saved','world_polygon_limit','world_vertex_limit','prop_instances','mover_instances','mover_omitted','weapon_polygons','gpu_overflow','gpu_vertices','gpu_polygons']
def get():
    v=s.read(symbols['renderer_probe']+32,'64I')
    if v[0]!=case or v[1]!=v[63]:return None
    row=dict(zip(fields,v[5:30]));row.update(zip(extra_names,v[37:52]));row.update(epoch=v[1],world_polygons=v[2],world_omitted=v[3],spatial_nodes=v[4],camera=list(struct.unpack('<5i',struct.pack('<5I',*v[32:37]))))
    assert row['culling']==a.culling and row['lod']==a.lod,row
    return row
def step(camera,setting):
    C.memmove(s.ram+symbols['renderer_probe']-0x02000000,struct.pack('<8i',0x4d495252,*camera[:5],setting,case),32);s.step();return get()
try:
 for pi,pose in enumerate(poses):
  for far in a.ranges:
    case+=1;setting=far|((1 if pose['armed'] else 0)<<24);base=pose['camera'][:5]+[1]
    last=None
    for _ in range(round(fps)):
        if (row:=step(base,setting)) is not None:last=row
    assert last is not None,'No coherent benchmark snapshot'
    previous=last['epoch'];begin=previous;samples=[];repetitions=[];window_begin=begin
    length=round(fps)
    for f in range(length*3):
        phase=(f%length)/length*math.tau;camera=list(base);camera[0]+=round(math.sin(phase)*8);camera[2]+=round(math.cos(phase)*8);camera[3]=(base[3]+round(math.sin(phase)*768))&32767
        row=step(camera,setting)
        if row is not None:
            last=row
            if row['epoch']!=previous:samples.append(row);previous=row['epoch']
        if (f+1)%length==0:
            repetitions.append((last['epoch']-window_begin)/2/(length/fps));window_begin=last['epoch']
    measured=(last['epoch']-begin)/2/(length*3/fps)
    hold=set()
    for f in range(round(fps*3)):
        row=step(base,setting)
        if row is not None and row['camera']==base[:5]:last=row;hold.add(row['epoch'])
        if f>=round(fps) and len(hold)>=5:break
    assert last['camera']==base[:5]
    ids=list(s.read(symbols['visible_triangles'],str(last['world_polygons'])+'H'))
    im=Image.new('RGB',(512,192));im.paste(s.latest.crop((0,0,256,192)),(0,0));im.paste(s.latest.crop((0,192,256,384)),(256,0));im.save(a.out/f'pose-{pi:02}-{far}.png')
    numeric={k:dict(min=min(r[k] for r in samples),median=statistics.median(r[k] for r in samples),max=max(r[k] for r in samples)) for k in samples[0] if k not in ['camera','epoch']}
    result=dict(pose=pose,range_unreal=far,fps=measured,repetition_fps=repetitions,motion_samples=len(samples),metrics=numeric,settled=last,world_ids=ids)
    results.append(result);(a.out/'results.json').write_text(json.dumps(results,separators=(',',':')))
    print(json.dumps(dict(variant=a.variant,case=case,pose=pose['name'],range=far,fps=round(measured,2),free_ram=last['ram_free_bytes'],polygons=last['submitted_polygons'],lod_saved=last['lod_saved'],overflows=numeric['gpu_overflow']['max'])),flush=True)
    s.pcm.clear()
finally:s.close()
(a.out/'manifest.json').write_text(json.dumps(dict(variant=a.variant,culling=a.culling,lod=a.lod,rom_sha256=hashlib.sha256(pathlib.Path(a.rom).read_bytes()).hexdigest(),native_fps=fps,motion_seconds=length*3/fps,poses=poses,ranges=a.ranges,cases=len(results),host_seconds=time.monotonic()-started,scope=__doc__),indent=2)+'\n')

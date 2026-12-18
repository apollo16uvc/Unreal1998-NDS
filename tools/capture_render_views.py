"""Settled paused-camera diagnostics, distinct from input-only gameplay."""
import argparse,ctypes as C,json,pathlib,struct
from libretro_session import Session
p=argparse.ArgumentParser();p.add_argument('--rom',required=True);p.add_argument('--symbols',required=True);p.add_argument('--poses',required=True);p.add_argument('--out',required=True);a=p.parse_args()
out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=True)
symbols={q[3].split('.')[0]:int(q[0],16) for line in pathlib.Path(a.symbols).read_text().splitlines() if len(q:=line.split())==4}
poses=json.loads(pathlib.Path(a.poses).read_text());s=Session('tooling/desmume_libretro.so',a.rom,lambda *args:0)
for _ in range(180):s.step()
records=[]
for i,pose in enumerate(poses):
    camera=pose['camera'][:5]+[1]
    epochs=set()
    snapshot=None
    for frame in range(900):
        if 'renderer_probe' in symbols:
            C.memmove(s.ram+symbols['renderer_probe']-0x02000000,struct.pack('<8i',0x4d495252,*camera,i+1),32)
        else:C.memmove(s.ram+symbols['retail_camera']-0x02000000,struct.pack('<6i',*camera),24)
        s.step()
        if 'renderer_probe' in symbols:
            values=s.read(symbols['renderer_probe']+32,'32I');epoch=values[1]
            if values[0]==i+1:epochs.add(epoch);snapshot=values
        else:
            epoch=s.read(symbols['render_epoch'],'I')[0] if 'render_epoch' in symbols else frame
            if not epoch%2:epochs.add(epoch)
        if frame>=120 and len(epochs)>=5 and not epoch%2:break
    s.latest.save(out/f'view-{i:02}.png')
    row=dict(pose);row['world']=s.read(symbols['cached_stats'],'3I')
    for name in ['lod_near','lod_medium','lod_far','prop_occlusion_culled','prop_portal_culled','prop_lod_saved','prop_polygons','prop_omitted','mover_drawn','fps','profile_visibility','profile_submission','ram_free_bytes','submitted_vertices','world_source_triangles','world_omitted_triangles','mirror_active','mirror_triangles','mirror_pixels','mirror_ticks','mirror_mask_ticks','mirror_world_ticks','mirror_actor_ticks','mirror_upload_ticks']:
        if name in symbols:row[name]=s.read(symbols[name],'I')[0]
    if snapshot:
        row['world']=list(snapshot[2:5])
        names=['mirror_active','mirror_triangles','mirror_pixels','mirror_ticks','mirror_mask_ticks','mirror_world_ticks','mirror_actor_ticks','mirror_upload_ticks','fps','profile_visibility','profile_submission','ram_free_bytes','submitted_vertices','world_source_triangles','world_omitted_triangles','prop_polygons','prop_omitted','mover_drawn','lod_near','lod_medium','lod_far','prop_portal_culled','prop_occlusion_culled','texture_vram_bytes','palette_vram_bytes']
        row.update(zip(names,snapshot[5:30]));row['completed_probe_frames']=len(epochs)
    records.append(row)
s.close();(out/'views.json').write_text(json.dumps(records,indent=2)+'\n')

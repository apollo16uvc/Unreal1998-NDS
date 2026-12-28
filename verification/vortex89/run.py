"""melonDS DS libretro input replay and telemetry. Run from the source root."""
import csv, gzip, math, sys
from pathlib import Path
src=Path(__file__).parent
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w

out=w.args.out
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
sym=w.symbols
names='vblank_counter render_epoch diagnostic_hw_polygons diagnostic_hw_vertices diagnostic_overflows diagnostic_underflows visible_prop_count visible_mover_count submitted_geometry submitted_vertices world_source_triangles world_omitted_triangles current_map loading min_free ny_ready ram_free_bytes texture_vram_bytes textures_ready effect_texture_ready vram_registry_failures vram_address_errors'.split()
# Follow the bends in the wreck before crossing the meadow.
path=[(2301,-2320),(2490,-2220),(2810,-2025),(2790,-1930),(2990,-1820),
      (3100,-1765),(3500,-1470),(3970,-820),(5020,-730),(5400,-1590)]
idx=0
start=None
with gzip.open(out/'run.csv.gz','wt') as f:
    writer=csv.writer(f)
    writer.writerow('frame wp buttons x y z yaw pitch roll fps10 sim vis draw renders skip_map skip_prop'.split()+names)
    for i in range(18200):
        cam=s.read(sym['retail_camera'],'6i')
        if i<230:
            c.pointer=(110,14) if 150<=i<156 else (110,65) if 186<=i<192 else None
        elif 342<=i<348:
            c.pointer=(237,181)
        elif i==348:
            c.pointer=None
        elif start is not None:
            d=i-start
            c.keys=set()
            c.pointer=None
            if d>=225 and idx<len(path):
                x,z=path[idx]
                dx,dz=x-cam[0],z-cam[2]
                error=(int(math.atan2(dx,-dz)*5215.189175)-cam[3]+16384)%32768-16384
                if abs(error)>550:c.keys.add(1 if error>0 else 8)
                if abs(error)<3200:c.keys.add(4)
                if dx*dx+dz*dz<(29 if idx<6 else 160)**2:
                    idx+=1
                    s.latest.save(out/f'waypoint{idx}.png')
                    print('NyLeve',idx,i,cam,flush=True)
            if d%200<45 and d>=225:c.keys.add(10)
            if d==180:s.latest.save(out/'entry.png')
            if d>=1650:break
        elif i>=350:
            c.update(s)
        if c.complete and start is None:
            start=i
            print('Travel',i,c.room_visits,flush=True)
        if c.failure:raise RuntimeError(c.failure)
        sa=s.read(sym['sample'],'15I')
        writer.writerow([i,c.at if start is None else idx,sum(1<<k for k in c.keys),*cam,sa[10],*sa[:4],*sa[5:7],*[s.read(sym[k],'I')[0] for k in names]])
        s.step()
        if i in (545,1100,1900,3100,4500,5950,7000,8350,9670,10400,11900,13100,13650,14130):
            s.latest.save(out/f"shot{i}.png")
            print("audit",i,[s.read(sym[k],"I")[0] for k in names[-6:]],set(s.read(sym["world_texture_sizes"],"100B")),flush=True)
s.latest.save(out/'last.png')
s.close()
assert c.complete and idx==len(path),idx
print('PASS travel and outdoor traversal')

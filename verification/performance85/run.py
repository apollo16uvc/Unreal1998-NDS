import sys,json,csv,gzip,os
from pathlib import Path
out=Path('../fps85')
mode=sys.argv.pop(1)
em='DeSmuME' if mode=='control' else mode
src=Path('../R80-'+em)
sys.path.insert(0,str(src))
core='tooling/desmume_libretro.so' if em=='DeSmuME' else str(src/'melondsds_libretro.so')
sys.argv+=['--out',str(out),'--core',core,'--fast-route','--route','build/vortex-rooms-route.csv','--rooms','build/vortex-required-rooms.json','--rom','unreal-ds.nds']
import vortex_walkthrough as w
c=w.Controller()
s=w.Session(core,w.args.rom,c.input)
sym=w.symbols
names='vblank_counter fps_start fps_frames render_epoch last_campaign_render profile_physics profile_visibility profile_submission sim10 vis10 draw10 low_fps diagnostic_hw_polygons diagnostic_hw_vertices diagnostic_overflows diagnostic_underflows visible_prop_count visible_mover_count submitted_geometry submitted_vertices world_source_triangles world_omitted_triangles cover_count debris_count current_map loading min_free'.split()
fields='frame wp buttons x y z yaw pitch roll tick events fps10 sim vis draw renders skip_map skip_prop'.split()+names
with gzip.open(out/(mode+'.csv.gz'),'wt',compresslevel=2) as f:
 w=csv.writer(f);w.writerow(fields)
 end=None;door=None;seen=set()
 for i in range(18200):
  row=None
  if i<230:c.pointer=(110,14) if 150<=i<156 else (110,65) if 186<=i<192 else None
  elif 342<=i<348:c.pointer=(237,181)
  elif i==348:c.pointer=None
  elif i>=350:row=c.update(s)
  cam=s.read(sym['retail_camera'],'6i')
  ticks,events=s.read(sym['campaign']+2060,'2I')
  if c.at==109 and cam[2]==5565 and door is None:
   door=i;print('DOOR',i,file=sys.stderr,flush=True)
  if mode=='control' and door is not None and i>=door+169:
   d=i-door-169;c.pointer=None;c.keys={4} if 360<=d<720 else set()
   if d==1141:break
  if c.at in (41,95,109,139) and c.at not in seen and (c.at!=109 or (door and i>door+450)):
   s.latest.save(out/(mode+str(c.at)+'.png'));seen.add(c.at)
  if c.complete and end==None:end=i+240
  if i==end or c.failure:break
  sa=s.read(sym['sample'],'15I')
  w.writerow([i,c.at,sum(1<<k for k in c.keys),*cam,ticks,events,sa[10],*sa[:4],*sa[5:7],*[s.read(sym[k],'I')[0] for k in names]])
  if i%600==0:print(i,c.at,cam,sa[10],file=sys.stderr,flush=True)
  s.step()
print('DONE',i,c.complete,c.failure,c.room_visits,file=sys.stderr,flush=True)
s.latest.save(out/(mode+'-end.png'))
s.close()

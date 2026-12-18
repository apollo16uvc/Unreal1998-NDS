"""Replay recorded controller inputs and identify timed-out audio requests."""
import gzip,json,pathlib,struct,sys
from libretro_session import Session
from game_assets import Package
root=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else 'build/vortex-audio-priority')
rows=json.load(gzip.open(root/'telemetry.json.gz','rt'))
sym={p[3].split('.')[0]:int(p[0],16) for l in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=l.split())==4}
keys=[];pointer=None

def controls(t,port,device,index,b):
 if port:return 0
 if device==1:return int(b in keys)
 if device==6 and pointer:
  x,y=pointer
  if b==2:return 1
  if b==0:return int((x+.5)/256*65536-32768)
  if b==1:return int((192+y+.5)/384*65536-32768)
 return 0
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls);schedule={round(r['t']*s.av.timing.fps):r for r in rows}
actors=[];packages=[]
for m,n in [('vortex','Vortex2'),('nyleve','NyLeve')]:
 raw=pathlib.Path('build/nitrofs/maps/'+m+'.uds').read_bytes();h=struct.unpack_from('<32I',raw)
 c={k:(o,n,st) for k,o,n,st in [struct.unpack_from('<4I',raw,128+j*16) for j in range(h[3])]};o,n,st=c[12]
 actors.append([struct.unpack_from('<4H3h3H16i',raw,o+i*st) for i in range(n)]);packages.append(Package('/workspace/unreal-assets/maps/'+('Vortex2' if m=='vortex' else 'NyLeve')+'.unr'))
samples=json.load(open('build/actor_sounds.json'));previous=[];last=0;expired=[]
for frame in range(max(schedule)+2):
 r=schedule.get(frame,{})
 keys=r.get('keys',[]);pointer=r.get('pointer')
 s.step()
 count=s.read(sym['audio_pending_count'],'I')[0];current=s.read(sym['audio_expired'],'I')[0];tick=s.read(sym['campaign']+2060,'I')[0];which=s.read(sym['current_map'],'I')[0]
 if current>last:
  for actor,sample,due,deadline,map_id in previous:
   if tick<deadline:continue
   a=actors[map_id][actor];o=packages[map_id].exports[a[9]-1];expired.append(dict(t=frame/s.av.timing.fps,actor=o['name'],native_type=a[0],sound=samples[sample-1]['reference'],reason='cache/handle unavailable until deadline'))
 last=current
 previous=[(*s.read(sym['audio_pending']+16*j,'4I'),which) for j in range(min(count,16))]
 if frame%600==0:s.pcm.clear()
result=dict(recorded_requests=max(r.get('audio_requests',0) for r in rows),replay_requests=s.read(sym['audio_requests'],'I')[0],replay_expired=last,expired=expired)
s.close();pathlib.Path('build/audio-expired-cues.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

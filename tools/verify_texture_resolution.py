"""Read-only emulator audit of uploaded weapon, door and floor dimensions."""
import json,pathlib,struct,argparse
p=argparse.ArgumentParser();p.add_argument("--out",default="build/mixed-texture-resolution.json");args=p.parse_args()
from libretro_session import Session
symbols={p[3]:int(p[0],16) for line in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=line.split())==4}
def controls(t,port,device,index,b):return int(port==0 and device==1 and b in (2,3) and 7<=t<7.2)
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls);reports=[]
for i in range(720):
 s.step()
 if i not in (300,650):continue
 which=s.read(symbols['current_map'],'I')[0];name=['vortex','nyleve'][which]
 data=pathlib.Path('build/nitrofs/maps/'+name+'.uds').read_bytes();h=struct.unpack_from('<32I',data)
 chunks={k:(o,n,stride) for k,o,n,stride in [struct.unpack_from('<4I',data,128+j*16) for j in range(h[3])]}
 o,n,_=chunks[7];flags=data[o:o+n];o,_,_=chunks[6];materials=data[o:o+n];usage=[0]*h[7]
 for f,m in zip(flags,materials):
  if not f&2:usage[m]|=1 if f&128 else 2
 o,n,stride=chunks[15]
 for j in range(n):
  if not data[o+j*stride+33]&2:usage[data[o+j*stride+32]]|=2
 world=list(s.read(symbols['world_texture_sizes'],str(h[7])+'B'))
 floors=list(s.read(symbols['floor_texture_sizes'],str(h[7])+'B'))
 weapons=list(s.read(symbols['weapon_texture_sizes'],'4I'))
 names=json.loads(pathlib.Path('build/campaign/'+name+'/bsp_report.json').read_text())['material_names']
 doors=[dict(material=j,name=text,width=world[j],height=world[j]) for j,text in enumerate(names) if '.door.' in text.lower()]
 assert weapons==[32,32,0,0],weapons # AutoMag is unowned on this input-only route.
 assert doors and all(x['width']==32 for x in doors),doors
 for j,u in enumerate(usage):
  assert world[j]==(0 if not u else 16 if u==1 else 32),(name,j,u,world[j])
  assert floors[j]==(16 if u&1 else 0),(name,j,u,floors[j])
 assert any(floors) and 3 in usage,'No shared floor/nonfloor case tested'
 report=dict(map=name,weapons=weapons,doors=doors,floor_only=sum(u==1 for u in usage),shared_materials=sum(u==3 for u in usage),floor_dimensions=sorted({n for n in floors if n}),texture_bytes=s.read(symbols['texture_vram_bytes'],'I')[0],palette_bytes=s.read(symbols['palette_vram_bytes'],'I')[0])
 reports.append(report)
s.close();assert {x['map'] for x in reports}=={'vortex','nyleve'}
pathlib.Path(args.out).write_text(json.dumps(reports,indent=2)+'\n');print(json.dumps(reports,indent=2));print('PASS: uploaded guns/doors 32x32; floors 16x16; shared materials retain separate resolutions on both maps')

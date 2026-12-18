"""Isolated native audio-hook test; RAM event injection is not a gameplay run."""
import ctypes as C,json,pathlib,struct
from libretro_session import Session
sym={p[3].split('.')[0]:int(p[0],16) for l in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=l.split())==4}
b=pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes();h=struct.unpack_from('<32I',b);chunks={k:(o,n,s) for k,o,n,s in [struct.unpack_from('<4I',b,128+i*16) for i in range(h[3])]};o,n,stride=chunks[12]
actors=[struct.unpack_from('<4H3h3H16i',b,o+i*stride) for i in range(n)];a=next(a for a in actors if a[0]==6 and a[12]==1 and a[11]>0)
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',lambda t,p,d,i,k:int(p==0 and d==1 and k==0 and 3.5<=t<3.65))
for i in range(360):s.step()
def put(address,fmt,*v):C.memmove(s.ram+address-0x02000000,struct.pack('<'+fmt,*v),struct.calcsize('<'+fmt))
for hp in [max(100,a[11]+10),1]:
 put(sym['campaign_player']+32,'i',hp)
 for i in range(20):s.step()
 put(sym['campaign']+8,'4i',a[2],0,0,-1);put(sym['campaign']+2056,'I',1)
 for i in range(120):s.step()
 print('transition',hp,'damage',a[11],'tag',a[2],'health',s.read(sym['campaign_player']+32,'i')[0],'ticks',s.read(sym['campaign']+2060,'I')[0],'pain',s.read(sym['audio_pain'],'I')[0])
r={k:s.read(sym[k],'I')[0] for k in ['audio_landings','audio_pain','audio_deaths']}
assert all(r.values()),r
pathlib.Path('build/player-audio-test.json').write_text(json.dumps(r,indent=2)+'\n');print('PASS: native landing, script-induced pain and death hooks',r);s.close()

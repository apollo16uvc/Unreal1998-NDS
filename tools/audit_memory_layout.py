"""Read-only bank allocation and map residency audit across repeated map reloads."""
import json,pathlib,ctypes as C,struct
from libretro_session import Session
sym={p[3].split('.')[0]:int(p[0],16) for l in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=l.split())==4}
# START+SELECT is the existing debug map toggle; no state writes in this audit.
def controls(t,port,device,index,b):return int(port==0 and device==1 and b in (2,3) and any(a<=t<a+.15 for a in [12,28,44]))
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls);rows=[]
for i in range(3600):
 s.step()
 if i not in (590,1540,2500,3460):continue
 def read(k,fmt='I'):return s.read(sym[k],fmt)
 r={k:read(k)[0] for k in ['current_map','texture_vram_bytes','palette_vram_bytes','ram_free_bytes','vram_texture_spills','vram_palette_spills','vram_registry_failures','vram_address_errors','vram_palette_shared_bytes','detail_uploads']}
 r['texture_banks']=read('vram_texture_live','4I');r['palette_banks']=read('vram_palette_live','3I')
 assert sum(r['texture_banks'])==r['texture_vram_bytes'],r
 assert sum(r['palette_banks'])==r['palette_vram_bytes'],r
 assert all(n<=131072 for n in r['texture_banks']) and r['palette_banks'][0]<=65536 and all(n<=16384 for n in r['palette_banks'][1:]),r
 assert not any(r[k] for k in ['vram_texture_spills','vram_palette_spills','vram_registry_failures','vram_address_errors']),r
 s.latest.save('build/memory-layout-current.png')
 assert r['detail_uploads']==(66 if r['current_map']==0 else 11),r
 rows.append(r);print(json.dumps(r),flush=True);s.latest.save('build/memory-layout-'+str(len(rows))+'.png');s.pcm.clear()
s.close();assert [r['current_map'] for r in rows]==[0,1,0,1],rows
assert rows[0]['texture_banks']==rows[2]['texture_banks'] and rows[1]['palette_banks']==rows[3]['palette_banks'],rows
pathlib.Path('build/memory-layout.json').write_text(json.dumps(rows,indent=2)+'\n')
print('PASS: exact physical bank byte accounting, all crops, no spills/faults, deterministic allocation across four map visits')

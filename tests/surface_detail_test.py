"""Check real packed-map crop references and preservation of source UV positions."""
import json,pathlib,re,struct,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from game_assets import AssetLibrary
from mesh_assets import mesh
raw=pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes();h=struct.unpack_from('<32I',raw)
c={k:(o,n,s) for k,o,n,s in [struct.unpack_from('<4I',raw,128+j*16) for j in range(h[3])]}
text=pathlib.Path('build/surface_detail_assets.h').read_text();report=json.load(open('build/surface_detail_report.json'))
def records(name):
 body=re.search(r'\b'+name+r'\[\](?:\[\d+\])?=\{(.*?)\};',text,re.S)[1]
 if name in ('detail_world','detail_mover'):
  return [[int(i),int(k)]+[int(n) for n in uv.split(',')] for i,k,uv in re.findall(r'\{(\d+),(\d+),\{([^}]+)\}\}',body)]
 return [[int(n) for n in re.findall(r'-?\d+',row)] for row in re.findall(r'\{([^{}]+)\}',body)]
def recover(uv,new,patch):
 ox,sx,oy,sy=report['patches'][patch]['bounds']
 for j,(old,value) in enumerate(zip(uv,new)):
  result=value/16*(sx if j%2==0 else sy)/32+(ox if j%2==0 else oy)
  assert abs(result-old/16)<=1/16,(uv,new,patch)
o,n,s=c[23];extra={}
for i in range(n):
 v=struct.unpack_from('<H5h',raw,o+i*s);extra[v[0]]=v[4:6]
for i,k,*uv in records('detail_world'):
 flags=raw[c[7][0]+i];mat=raw[c[6][0]+i]
 assert not flags&128 and mat==report['patches'][k]['parent']
 source=list(struct.unpack_from('<6h',raw,c[5][0]+i*12))
 if flags&16:source+=list(extra[i] if flags&32 else [source[j]-source[j+2]+source[j+4] for j in (0,1)])
 recover(source,uv,k)
for i,k,*uv in records('detail_mover'):
 v=struct.unpack_from('<15hHBB',raw,c[15][0]+i*34);assert v[16]==report['patches'][k]['parent'];recover(v[9:15],uv,k)
p=AssetLibrary('/workspace/unreal-assets/packages').package('UnrealI');m=mesh(p,next(i+1 for i,o in enumerate(p.exports) if o['name']=='DPistol'))
patches=[int(x) for x in re.search(r'detail_weapon_patch\[\]=\{([^}]+)',text)[1].split(',')]
order=[int(x) for x in re.search(r'detail_weapon_order\[\]=\{([^}]+)',text)[1].split(',')]
assert sorted(order)==list(range(len(m['triangles'])))
for tri,uv,k in zip(m['triangles'],records('detail_weapon_uv'),patches):recover([v*2 for v in tri[3:9]],uv,k)
assert report['geometry_added']==0 and report['texture_size']==32
print('PASS: packed door/quad/mover and gun crop UV correspondence; floor exclusion; original topology/order permutation')

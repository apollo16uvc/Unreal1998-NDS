"""Check real packed-map crop references and preservation of source UV positions."""
import pathlib,re,struct,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from export_surface_detail import crop_bounds
raw=pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes();h=struct.unpack_from('<32I',raw)
c={k:(o,n,s) for k,o,n,s in [struct.unpack_from('<4I',raw,128+j*16) for j in range(h[3])]}
text=pathlib.Path('build/surface_detail_assets.h').read_text()
parents=[int(x) for x in re.search(r'detail_parent\[\]=\{([^}]+)',text)[1].split(',')]
assert len(parents)==66
seen={}
def records(name):
 body=re.search(r'\b'+name+r'\[\](?:\[\d+\])?=\{(.*?)\};',text,re.S)[1]
 if name in ('detail_world','detail_mover'):
  return [[int(i),int(k)]+[int(n) for n in uv.split(',')] for i,k,uv in re.findall(r'\{(\d+),(\d+),\{([^}]+)\}\}',body)]
 return [[int(n) for n in re.findall(r'-?\d+',row)] for row in re.findall(r'\{([^{}]+)\}',body)]
def recover(uv,new,patch,weapon=False):
 assert 0<=patch<len(parents) and (patch>=55)==weapon
 bounds=crop_bounds(uv,weapon)
 assert bounds and seen.setdefault(patch,bounds)==bounds
 ox,sx,oy,sy=bounds
 assert len(new)>=len(uv) and not any(new[len(uv):])
 for j,(old,value) in enumerate(zip(uv,new)):
  result=value/16*(sx if j%2==0 else sy)/32+(ox if j%2==0 else oy)
  assert abs(result-old/16)<=1/16,(uv,new,patch)
o,n,s=c[23];extra={}
for i in range(n):
 v=struct.unpack_from('<H5h',raw,o+i*s);extra[v[0]]=v[4:6]
world=records('detail_world')
movers=records('detail_mover')
assert len(world)==138 and len(movers)==24
for i,k,*uv in world:
 flags=raw[c[7][0]+i];mat=raw[c[6][0]+i]
 assert not flags&128 and mat==parents[k]
 source=list(struct.unpack_from('<6h',raw,c[5][0]+i*12))
 if flags&16:source+=list(extra[i] if flags&32 else [source[j]-source[j+2]+source[j+4] for j in (0,1)])
 recover(source,uv,k)
for i,k,*uv in movers:
 v=struct.unpack_from('<15hHBB',raw,c[15][0]+i*34);assert v[16]==parents[k];recover(v[9:15],uv,k)
# weapons.h contains the original skin UVs in the same fixed-point units.
weapon=pathlib.Path('build/weapons.h').read_text()
body=re.search(r'weapon_0_uv\[\]\[6\]\s*=\s*\{(.*?)\};',weapon,re.S)[1]
original=[[int(x) for x in row.split(',')] for row in re.findall(r'\{([^{}]+)\}',body)]
patches=[int(x) for x in re.search(r'detail_weapon_patch\[\]=\{([^}]+)',text)[1].split(',')]
order=[int(x) for x in re.search(r'detail_weapon_order\[\]=\{([^}]+)',text)[1].split(',')]
assert len(original)==292 and sorted(order)==list(range(len(original)))
for source,uv,k in zip(original,records('detail_weapon_uv'),patches,strict=True):
 assert len(source)==len(uv)==6
 recover(source,uv,k,True)
assert len(seen)==len(parents)
print('PASS: packed door/quad/mover and gun crop UV correspondence; floor exclusion; original topology/order permutation')

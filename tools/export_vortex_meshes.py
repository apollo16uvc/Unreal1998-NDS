"""Import original Vortex pickup, corpse, decoration and Skaarj meshes."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import argparse,json,pathlib,re,struct,hashlib
from export_bsp import properties,Reader
from game_assets import Package,AssetLibrary
from mesh_assets import mesh,point,rotate,reduce_mesh
p=argparse.ArgumentParser();p.add_argument('--skins64',action='store_true');p.add_argument('--nyleve',action='store_true');p.add_argument('map',type=pathlib.Path);p.add_argument('packages',type=pathlib.Path);p.add_argument('source',type=pathlib.Path);p.add_argument('--benchmark-lod',action='store_true');p.add_argument('--out',type=pathlib.Path,default=pathlib.Path('build'));a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
classes={}
for folder in ['Engine','Unreal']:
 for path in (a.source/'Source'/folder/'Classes').iterdir():
  if path.suffix.lower()!='.uc':continue
  text=path.read_text(errors='replace');match=re.search(r'\bclass\s+(\w+)\s+(?:expands|extends)\s+(\w+)',text,re.I)
  if not match:continue
  body=re.search(r'defaultproperties\s*\{(.*?)\}',text,re.I|re.S);values={}
  if body:
   for line in body[1].splitlines():
    found=re.match(r'\s*(\w+)\s*=\s*(.*?)\s*(?://.*)?$',line)
    if found:values[found[1].lower()]=found[2]
  classes[match[1].lower()]=(match[2].lower(),values)
def defaults(cls,seen=None):
 if cls not in classes:return {}
 seen=set() if seen is None else seen
 if cls in seen:return {}
 seen.add(cls);parent,values=classes[cls];return defaults(parent,seen)|values
def weapon_class(cls):
 seen=set()
 while cls not in seen:
  if cls=='weapon':return True
  if cls not in classes:return False
  seen.add(cls);cls=classes[cls][0]
 return False
def objname(value):return value.strip().split("'")[-2].split('.')[-1] if "'" in value else value.split('.')[-1]
package=Package(a.map);library=AssetLibrary(a.packages);unreal=library.package('UnrealI');report=json.load(open('build/campaign/nyleve/bsp_report.json' if a.nyleve else 'build/campaign/vortex/bsp_report.json'));unit=report['unit_scale_q16']/65536
actors=[]
for i,obj in enumerate(package.exports,1):
 if obj['cls']>=0:continue
 cls=package.names[package.imports[-obj['cls']-1][3]]
 if cls not in {'Vectors','Model','BspSurfs','Verts','BspNodes','Polys','Brush','Camera','Level','TextBuffer'}:actors.append((i,cls,obj))
textures=[];texture_keys={};geometries={};meshes=[];instances=[];failures=[];material_failures=[];meshcache={};variantcache={}
def texture(ref,owner,masked=False):
 components=owner.reference(ref);key=('.'.join(components).lower(),masked)
 if key not in texture_keys:
  t=owner.texture(ref,64 if a.nyleve or a.skins64 else TEXTURE_SIZE,masked=masked) if ref>0 else library.texture(components,64 if a.nyleve or a.skins64 else TEXTURE_SIZE,masked=masked)
  if 'animation_pixels' in t:
   from ds_texture import translucent_set
   frames,pal=translucent_set([t|dict(pixels=f) for f in t['animation_pixels']])
   t=t|dict(animation_pixels=frames,pixels=frames[0],palette=pal+[0]*248)
  digest=hashlib.sha256(t['pixels']+struct.pack('<256H',*t['palette'])).hexdigest()
  found=next((i for i,x in enumerate(textures) if x['digest']==digest),None)
  if found is None:found=len(textures);textures.append(t|dict(digest=digest,name=key))
  texture_keys[key]=found
 return texture_keys[key]
def find(name):
 try:return unreal.find([name])
 except ValueError:return next(i+1 for i,o in enumerate(unreal.exports) if o['name'].lower()==name.lower())
for actor,(export,cls,obj) in enumerate(actors):
 flock=a.nyleve and cls in ('HorseFlySwarm','BiterFishSchool')
 if flock:cls='HorseFly' if cls=='HorseFlySwarm' else 'BiterFish'
 d=defaults(cls.lower());props={} if flock else properties(obj,package.names)
 mesh_name=objname(d.get('mesh','None'))
 if 'Mesh' in props:
  ref=Reader(props['Mesh']).index();mesh_name=package.reference(ref)[-1] if ref else 'None'
 if mesh_name.lower()=='none' or cls=='Mover':continue
 try:
  # Production policy: original geometry for every model at every distance.
  full_detail=not a.benchmark_lod or weapon_class(cls.lower());cache_key=(mesh_name,full_detail)
  if cache_key not in meshcache:meshcache[cache_key]=mesh(unreal,find(mesh_name),reduce=False)
  m=meshcache[cache_key];skin=0;skin_owner=unreal
  skin_name=objname(d.get('skin','None'))
  if 'Skin' in props:
   skin_ref=Reader(props['Skin']).index()
   if skin_ref>0:skin=skin_ref;skin_owner=package
   elif skin_ref:
    components=package.reference(skin_ref);skin_owner=library.package(components[0]);skin=skin_owner.find(components[1:])
  elif skin_name.lower()!='none':skin=find(skin_name)
  binding=[]
  for k,ref in enumerate(m['textures']):
   masked=any(t[10]==k and t[9]&2 for t in m['triangles'])
   try:binding.append(texture(skin,skin_owner,masked) if k==0 and skin else texture(ref,unreal,masked) if ref else 0)
   except ValueError as error:
    if 'Procedural texture' not in str(error):raise
    binding.append(None);material_failures.append(dict(actor=obj['name'],slot=k,texture='.'.join(unreal.reference(ref)),skipped_triangles=sum(t[10]==k for t in m['triangles']),reason=str(error)))
  binding=tuple(binding)
  if cache_key not in variantcache:
   variants=[m]
   if full_detail:variants=[m,m,m]
   else:
    medium=reduce_mesh(m,ratio=.5,endpoint_only=True)
    far=reduce_mesh(medium,ratio=.5,endpoint_only=True,relax_uv=True)
    far['lod']['source_vertices']=[medium['lod']['source_vertices'][v] for v in far['lod']['source_vertices']]
    variants += [medium,far]
   variantcache[cache_key]=variants
  level_geometries=[]
  for level,variant in enumerate(variantcache[cache_key]):
   geo_key=(mesh_name,binding,full_detail,0 if full_detail else level)
   if geo_key not in geometries:
    triangles=[];uv=[];materials=[];flags=[]
    remap=variant.get('lod',{}).get('source_vertices')
    for t in variant['triangles']:
     if t[9]&1:continue
     index=t[10]
     if index>=len(binding):raise ValueError('Mesh texture binding out of range')
     if binding[index] is None:continue
     triangles.append(tuple(remap[v] for v in t[:3]) if remap else t[:3]);uv.append(tuple(t[3:9]));materials.append(binding[index]);flags.append((4 if t[9]&2 else 0)|(8 if t[9]&4 else 0))
    geometries[geo_key]=dict(triangles=triangles,uv=uv,materials=materials,flags=flags)
   level_geometries.append(list(geometries).index(geo_key))
  geometry=level_geometries[0]
  seq=d.get('animsequence','all').strip().strip("'").lower()
  if 'AnimSequence' in props:seq=package.names[Reader(props['AnimSequence']).index()].lower()
  selected=m['sequences'].get(seq,m['sequences']['all'])
  frame=selected['start'];breath=1;running=0;frames=[frame];animation_mode=0;animation_rate=0
  if cls=='SkaarjWarrior':
   idle=m['sequences']['breath'];run=m['sequences']['jog'];frames=list(range(idle['start'],idle['start']+idle['frames']))+list(range(run['start'],run['start']+run['frames']));breath=idle['frames'];running=run['frames']
   death=m['sequences']['death']
   frames.extend(range(death['start'],death['start']+death['frames'],3))
   frames.append(death['start']+death['frames']-1)
  if cls=='DeadChairMale':
   frames=list(range(selected['start'],selected['start']+selected['frames']));breath=len(frames);animation_mode=1;animation_rate=round(selected['rate']*256)
  elif cls=='Wire':
   selected=m['sequences']['wiggle'];frames=list(range(selected['start'],selected['start']+selected['frames']));breath=len(frames);animation_mode=2;animation_rate=round(selected['rate']*.7*256)
  elif cls=='PHeart':
   frames=list(range(m['frames']));breath=len(frames);animation_mode=2;animation_rate=round(m['sequences']['all']['rate']*256)
  elif cls=='Fan2':animation_mode=3
  if a.nyleve:
   from nyleve_pack import animation
   frames=animation(cls,m,frames)
  draw=float(d.get('drawscale' ,'1').strip('+'))
  if 'DrawScale' in props:draw=struct.unpack('<f',props['DrawScale'])[0]
  rotation=struct.unpack('<3i',props.get('Rotation',bytes(12)))
  # The four NyLeve pawn classes share one pose bank each. Render yaw
  # from ActorState so turning and loading an old save use the same basis.
  if a.nyleve and cls in ('LesserBrute','Tentacle','Nali','Manta','bird1','NaliRabbit'):
   rotation=(rotation[0],0,rotation[2])
  base_pivot=dict(re.findall(r'([XYZ])=([+0-9.eE-]+)',d.get('prepivot',''),re.I))
  pivot=struct.unpack('<3f',props['PrePivot']) if 'PrePivot' in props else tuple(float(base_pivot.get(k,0)) for k in 'XYZ')
  positions=[]
  for frame in frames:
   for v in range(m['frame_vertices']):
    raw=point(struct.unpack_from('<I',m['vertices'],(frame*m['frame_vertices']+v)*4)[0]);scaled=tuple((raw[j]-m['origin'][j])*m['scale'][j]*draw for j in range(3))
    q=rotate(scaled,m['rotation']);q=rotate(q,rotation) if cls!='Fan2' else q;q=tuple(q[j]+pivot[j] for j in range(3));positions.append((round(q[0]*unit),round(q[2]*unit),round(-q[1]*unit)))
  if any(abs(v)>32767 for q in positions for v in q):raise ValueError('Mesh exceeds DS coordinates')
  radius=max(max(abs(v) for v in q) for q in positions)
  instances.append((actor,len(meshes)));meshes.append(dict(vertices=m['frame_vertices'],frames=len(frames),breath=breath,running=running,positions=positions,geometry=geometry,levels=level_geometries,full_detail=full_detail,radius=radius,animation_mode=animation_mode,animation_rate=animation_rate,rotation=rotation,rotation_rate=struct.unpack('<3i',props.get('RotationRate',struct.pack('<3i',0,0,20000)))[2],name=mesh_name,lod=m.get("lod",{})))
 except (ValueError,KeyError,StopIteration,struct.error) as error:failures.append(dict(actor=obj['name'],mesh=mesh_name,error=str(error)))
if a.nyleve:
 from nyleve_pack import pack
 # Preserve the original placement indices used by the static visibility grid.
 instances.sort(key=lambda pair: actors[pair[0]][1] in ('HorseFlySwarm','BiterFishSchool'))
 if failures:raise ValueError(failures)
 pack(geometries,meshes,instances,textures,actors)
 raise SystemExit
if a.skins64:
 from vortex64 import props
 props(textures)
 raise SystemExit
if report['materials']+len(textures)>125:raise ValueError('Palette VRAM exceeded')
out=['/* Generated original Vortex mesh content. */','#include "prop_mesh.h"']
for i,g in enumerate(geometries.values()):
 for name,typ,rows,width in [('triangles','unsigned short',g['triangles'],3),('uv','unsigned char',g['uv'],6)]:
  out.append(f'static const {typ} prop_g{i}_{name}[][{width}]={{'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'};')
 for name in ['materials','flags']:out.append(f'static const unsigned char prop_g{i}_{name}[]={{'+','.join(map(str,g[name]))+'};')
pose_owners={};pose_bytes_shared=0
clip_data=bytearray();clip_offsets=[];max_clip_vertices=0
for i,m in enumerate(meshes):
 key=tuple(m['positions'])
 stream_clip=m['running']>0
 clip_offsets.append(len(clip_data) if stream_clip else -1)
 if stream_clip:
  max_clip_vertices=max(max_clip_vertices,m['vertices'])
  clip_data.extend(b''.join(struct.pack('<3h',*point) for point in key))
  out.append('#ifdef ARM9')
  out.append(f'static const short prop_p{i}[][3]={{'+','.join('{'+','.join(map(str,q))+'}' for q in key[:m['vertices']])+'};')
  out.append('#else')
 if key in pose_owners:
  out.append(f'#define prop_p{i} prop_p{pose_owners[key]}');pose_bytes_shared+=len(key)*6
 else:
  pose_owners[key]=i;out.append(f'static const short prop_p{i}[][3]={{'+','.join('{'+','.join(map(str,q))+'}' for q in m['positions'])+'};')
 if stream_clip:out.append('#endif')
out.append('static const int prop_clip_offsets[]={'+','.join(map(str,clip_offsets))+'};')
out.append('#define PROP_CLIP_VERTICES '+str(max(1,max_clip_vertices)))
out.append('static const PropMesh prop_meshes[]={')
for i,m in enumerate(meshes):
 g=m['geometry'];polys=len(list(geometries.values())[g]['triangles']);out.append('{'+f'{m["vertices"]},{polys},{m["frames"]},{m["breath"]},{m["running"]},{m["radius"]},prop_p{i},prop_g{g}_triangles,0,prop_g{g}_materials,prop_g{g}_flags'+'},')
out.append('};')
out.append('static const PropLOD prop_lods[][3]={'+','.join('{'+','.join('{'+str(len(list(geometries.values())[g]['triangles']))+f',prop_g{g}_triangles,prop_g{g}_uv,prop_g{g}_materials,prop_g{g}_flags'+'}' for g in m['levels'])+'}' for m in meshes)+'};')
out.append('static const PropAnimation prop_animations[]={'+','.join('{'+f'{m["animation_mode"]},{m["animation_rate"]},{m["rotation_rate"]},'+'{'+','.join(map(str,m['rotation']))+'}}' for m in meshes)+'};')
out.append('static const unsigned char prop_full_detail[]={'+','.join(str(int(m['full_detail'])) for m in meshes)+'};')
out.append('static const PropInstance prop_instances[]={'+','.join('{'+f'{actor},{m}'+'}' for actor,m in instances)+'};')
out.append('#define PROP_INSTANCE_COUNT '+str(len(instances))+'\n#define PROP_TEXTURE_COUNT '+str(len(textures)))
out.append('#ifndef ARM9')
out.append(f'static const unsigned char prop_pixels[][{TEXTURE_TEXELS}] __attribute__((aligned(4)))={{'+','.join('{'+','.join(map(str,t['pixels']))+'}' for t in textures)+'};')
out.append('#endif')
upload_dir=pathlib.Path('build/nitrofs/textures');upload_dir.mkdir(parents=True,exist_ok=True)
animated=[i for i,t in enumerate(textures) if 'animation_pixels' in t]
out.append('static const signed char prop_animation_slot[]={'+','.join(str(animated.index(i) if i in animated else -1) for i in range(len(textures)))+'};')
out.append('#define PROP_ANIMATED_COUNT '+str(len(animated)))
out.append('#define PROP_FLARE_GLOW '+str(next(i for i,t in enumerate(textures) if 'fireeffect8' in t['name'][0])))
assert all(len(textures[i]['animation_pixels'])==8 for i in animated)
(upload_dir/'prop-frames.bin').write_bytes(b''.join(frame for i in animated for frame in textures[i]['animation_pixels'][1:]))
(upload_dir/'poses.bin').write_bytes(clip_data)
(upload_dir/'props.bin').write_bytes(b''.join(t['pixels'] for t in textures))
out.append('static const unsigned short prop_palettes[][256] __attribute__((aligned(4)))={'+','.join('{'+','.join(map(str,t['palette']))+'}' for t in textures)+'};')
(a.out/'vortex_props.h').write_text('\n'.join(out)+'\n')
result=dict(pose_bytes_shared=pose_bytes_shared,instances=len(instances),textures=len(textures),unique_topologies=len(geometries),failures=failures,material_failures=material_failures,meshes=[dict(actor=actors[actor][2]['name'],mesh=meshes[m]['name'],lod=meshes[m]['lod'],levels=[len(list(geometries.values())[g]['triangles']) for g in meshes[m]['levels']],triangles=len(list(geometries.values())[meshes[m]['geometry']]['triangles'])) for actor,m in instances])
(a.out/'vortex_mesh_report.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='meshes'},indent=2))

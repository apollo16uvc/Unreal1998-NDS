"""Read-only inventory of original Vortex assets versus the current native port."""
import lzma,argparse,collections,csv,hashlib,json,pathlib,re,struct
from game_assets import Package
from export_bsp import Reader
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--rom',type=pathlib.Path,default=pathlib.Path('unreal-ds.nds'))
parser.add_argument('--out',type=pathlib.Path,default=pathlib.Path('build/pc-map-audit'))
args=parser.parse_args()
root=pathlib.Path('.');out=args.out;out.mkdir(parents=True,exist_ok=True)
source=pathlib.Path('/workspace/unreal-engine-reference/Source');catalog_path=root/'build/campaign/vortex/actors.json'
if catalog_path.exists():
 catalog=json.loads(catalog_path.read_text())
else:
 with lzma.open(catalog_path.with_suffix('.json.xz'),'rt') as stream:
  catalog=json.load(stream)
actors=catalog['actors']
classes={}
for folder in ('Engine','Unreal'):
 for path in (source/folder/'Classes').glob('*.uc'):
  text=path.read_text(errors='replace');m=re.search(r'\bclass\s+(\w+)\s+(?:expands|extends)\s+(\w+)',text,re.I)
  if not m:continue
  block=re.search(r'defaultproperties\s*\{(.*?)\}',text,re.I|re.S);vals={}
  if block:
   for line in block[1].splitlines():
    p=re.match(r'\s*(\w+)\s*=\s*(.*?)\s*(?://.*)?$',line)
    if p:vals[p[1].lower()]=p[2]
  classes[m[1].lower()]=(m[2].lower(),vals,str(path))
def defaults(name,seen=None):
 seen=set() if seen is None else seen
 if name in seen or name not in classes:return {}
 seen.add(name);parent,vals,_=classes[name];return defaults(parent,seen)|vals
def ref(v):
 if not isinstance(v,str):return v
 return v.split("'")[1] if "'" in v else v
meshreport=json.loads((root/'build/vortex_mesh_report.json').read_text());rendered={m['actor'] for m in meshreport['meshes']}
types={}
exec((root/'tools/campaign_actors.py').read_text().split('def pack_actors')[0],types);types=types['TYPES']
lights={'Light','TriggerLight'};editor={'PathNode','InventorySpot','PlayerStart','Spawnpoint','AlarmPoint'}
corpses={'MaleBody','MaleBodyTwo','MaleBodyThree','FemaleBody','DeadChairMale'}
gibs={'PHeart','Leg1','Stomach','Liver','Arm1','Thigh','FemaleTorso'}
rows=[];expected_mesh=[];explicit_sounds={};edges=[];targets=collections.defaultdict(list)
for a in actors:
 cl=a['class_name'];props={k.lower():v['value'] for k,v in a['properties'].items()};d=defaults(cl.lower());merged={k:ref(v) for k,v in d.items()}|props
 mesh=merged.get('mesh','None');mesh=ref(mesh)
 if mesh and str(mesh).lower()!='none' and cl!='Mover':expected_mesh.append(a['name'])
 tag=props.get('tag',cl);targets[tag.lower()].append(a['name'])
 for key,v in a['properties'].items():
  value=v['value']
  if v['kind']==5 and 'sound' in key.lower() and value and value!='None':explicit_sounds.setdefault(value.lower(),[]).append(a['name']+'.'+key)
  if (key.lower()=='event' or key.lower().startswith('outevents')) and value and value!='None':edges.append(dict(source=a['name'],property=key,event=value))
 if cl in lights:visual='baked BSP and animated corner colors';behavior='native alarm toggle or fade' if cl=='TriggerLight' else 'steady, pulse and flicker subset'
 elif cl in editor:visual='editor marker not expected in gameplay';behavior='native special-purpose subset' if cl in ('AlarmPoint','Spawnpoint','PlayerStart') else 'navigation data not fully simulated'
 elif cl=='Mover':visual='brush imported';behavior='native mover subset'
 elif cl=='ZoneInfo':
  visual='hardware depth fog' if props.get('bfogzone') else 'no authored zone fog'
  behavior='stereo capture reverb approximation' if props.get('breverbzone') else 'zone metadata'
 elif cl=='BlockMonsters':visual='invisible collision actor';behavior='native blocker consulted during Skaarj movement'
 elif cl=='Flare':visual='original mesh with glow faces';behavior='pickup, deployment, bounce and timed detonation'
 elif cl=='Wire':visual='original mesh with glow faces';behavior='authored wiggle sequence; damage response incomplete'
 elif cl=='Fan2':visual='mesh imported';behavior='native rotation; damage fragments incomplete'
 elif cl in corpses:
  visual='original placed mesh and pose' if not props.get('bhidden') else 'hidden by the retail map'
  behavior='one-shot contact slump and voice' if cl=='DeadChairMale' else 'native shot and explosion damage; subset of carcass states'
 elif cl in gibs:visual='placed chunk mesh imported';behavior='heartbeat animation on PHeart; subset of placed-chunk behavior'
 elif cl in ('YellowBook','GreenBook'):visual='mesh imported';behavior='push/fall/impact behavior missing'
 elif cl=='SkaarjWarrior':visual='mesh with breath, jog, combat, hit and death clips';behavior='alarm escape, hit recovery, blocked-route combat and paired bolts'
 elif cl in types:visual='mesh imported' if a['name'] in rendered else 'native nonmesh actor/effect';behavior='native subset; full UnrealScript not executed'
 else:visual='metadata only' if a['name'] not in rendered else 'mesh imported';behavior='no dedicated native actor type'
 rows.append(dict(name=a['name'],class_name=cl,export_index=a['export_index'],native_type=types.get(cl,0),visual=visual,behavior=behavior,location=props.get('location'),tag=tag,event=props.get('event','None')))
# Original world surface records, independently of generated flags.
p=Package('/workspace/unreal-assets/maps/Vortex2.unr')
def reader(i):
 r=Reader(p.exports[i-1]['data']);assert p.names[r.index()]=='None';return r
def db(i):
 r=reader(i);n,cap=r.unpack('ii');return r,n
def cls(i):
 o=p.exports[i-1];return p.names[p.imports[-o['cls']-1][3]] if o['cls']<0 else ''
obj=next(i+1 for i,o in enumerate(p.exports) if o['name']=='Model0' and cls(i+1)=='Model');r=reader(obj);base=r.at
for sphere in (16,12):
 r.at=base;r.read(25+sphere);refs=[r.index() for _ in range(6)]
 if [cls(i) for i in refs]==['Vectors','Vectors','BspNodes','BspSurfs','Verts','Polys']:break
r,n=db(refs[3]);surfaces=[]
flags={'modulated':0x40,'environment':0x10,'auto_u_pan':0x200,'auto_v_pan':0x400,'big_wavy':0x1000,'small_wavy':0x2000,'cloud_wavy':0x20000,'mirrored':0x08000000,'fake_backdrop':0x80}
for i in range(n):
 tex=r.index();f,=r.unpack('I');base,normal,u,v,lightmap,brush=[r.index() for _ in range(6)];pan=r.unpack('hh');owner=r.index()
 surfaces.append(dict(index=i,texture='.'.join(p.reference(tex)) if tex else 'None',flags=f,lightmap=lightmap,owner=owner))
# Geometry reference usage counts each surface once, not every triangulated face.
r,nodes=db(refs[2]);used=collections.Counter()
for i in range(nodes):
 r.unpack('4f');r.read(9);pool,surf,back,front,plane,col,bounds=[r.index() for _ in range(7)];zone0,zone1,count=r.unpack('3B');r.read(8)
 if surf>=0 and count>=3:used[surf]+=count-2
# The node parser above must follow exporter format; records audit uses independent
# surface presence even if there are editor-unused BSP surface slots.
for e in edges:e['targets']=targets[e['event'].lower()]
unknown_targets=[e for e in edges if any(next(a for a in rows if a['name']==t)['native_type']==0 for t in e['targets'])]
imported_sounds={s['reference'] for s in json.loads((root/'build/actor_sounds.json').read_text())}
report=dict(rom_sha256=hashlib.sha256(args.rom.read_bytes()).hexdigest(),map_sha256=hashlib.sha256(pathlib.Path('/workspace/unreal-assets/maps/Vortex2.unr').read_bytes()).hexdigest(),actor_count=len(actors),class_counts=catalog['class_counts'],expected_mesh_count=len(expected_mesh),imported_mesh_count=len(rendered),entire_mesh_actors_missing=sorted(set(expected_mesh)-rendered),mesh_material_failures=meshreport['material_failures'],mesh_export_failures=meshreport['failures'],surface_count=len(surfaces),used_surface_count=len(used),source_triangles=sum(used.values()),surface_flags={k:[x['index'] for x in surfaces if used[x['index']] and x['flags']&flag] for k,flag in flags.items()},lightmapped_surfaces=sum(x['lightmap']>=0 and bool(used[x['index']]) for x in surfaces),special_event_states=dict(collections.Counter(a['properties'].get('InitialState',{}).get('value','default') for a in actors if a['class_name']=='SpecialEvent')),mover_states=dict(collections.Counter(a['properties'].get('InitialState',{}).get('value','BumpOpenTimed') for a in actors if a['class_name']=='Mover')),source_explicit_sound_count=len(explicit_sounds),explicit_sounds_missing_from_actor_bank={k:v for k,v in explicit_sounds.items() if k not in imported_sounds},event_edges_to_unknown_native_types=unknown_targets,actors=rows,events=edges,surfaces=surfaces)
(out/'inventory.json').write_text(json.dumps(report,indent=2)+'\n')
with (out/'actors.csv').open('w',newline='') as f:w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)
print(json.dumps({k:v for k,v in report.items() if k not in ('actors','events','surfaces','surface_flags','event_edges_to_unknown_native_types')},indent=2));print('Surface flag counts',{k:len(v) for k,v in report['surface_flags'].items()});print('Unknown event targets',unknown_targets)

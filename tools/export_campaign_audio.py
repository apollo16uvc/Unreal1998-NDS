"""Extract exact map-referenced sound objects and stable runtime sample IDs."""
import argparse,json,pathlib,io,wave,math,struct
from export_bsp import property_reader,Reader
from game_assets import Package,AssetLibrary
p=argparse.ArgumentParser();p.add_argument('packages',type=pathlib.Path);p.add_argument('maps',nargs='+',type=pathlib.Path);a=p.parse_args()
refs={}
for path in a.maps:
 package=Package(path)
 for obj in package.exports:
  if obj['cls']>=0:continue
  cls=package.names[package.imports[-obj['cls']-1][3]]
  if cls in {'Model','Vectors','BspNodes','BspSurfs','Polys','Verts','TextBuffer','Level'}:continue
  props,_=property_reader(obj,package.names,typed=True)
  for key,entry in props.items():
   if entry['kind']!=5 or not (key.lower() in {'sound','ambientsound','openingsound','openedsound','closingsound','closedsound','moveambientsound','alarmsound','breakingsound'} or key.startswith('Sounds')):continue
   ref=Reader(entry['raw']).index()
   if ref:
    components=package.reference(ref);refs['.'.join(components).lower()]=components
for components in [['UnrealI','General','Explo1'],['UnrealI','General','BreakGlass']]:refs['.'.join(components).lower()]=components
for name in ['gibP1','gibP3','gibP4','gibP5','gibP6']:
 components=['UnrealI','Gibs',name];refs['.'.join(components).lower()]=components
for name in ['GlassTink1','GlassTink2']:
 components=['UnrealI','General',name];refs['.'.join(components).lower()]=components
library=AssetLibrary(a.packages);out=pathlib.Path('build/audio');out.mkdir(parents=True,exist_ok=True)
records=[]
for i,(key,components) in enumerate(sorted(refs.items())):
 package=library.package(components[0]);extension,data=package.media(package.find(components[1:],"Sound"))
 if extension!='wav' or data[:4]!=b'RIFF':raise ValueError('Not a WAV sound: '+key)
 stem=f'actor_{i:03d}';(out/(stem+'.wav')).write_bytes(data)
 with wave.open(io.BytesIO(data)) as w:duration=math.ceil(w.getnframes()*60/w.getframerate())
 loop=False;at=12
 while at+8<=len(data):
  kind,size=struct.unpack_from('<4sI',data,at)
  if kind==b'smpl' and size>=36:loop=bool(struct.unpack_from('<I',data,at+8+28)[0])
  at+=8+size+(size&1)
 records.append(dict(index=i+1,reference=key,file=stem,bytes=len(data),ticks=duration,loop=loop))
pathlib.Path('build/actor_sounds.json').write_text(json.dumps(records,indent=2)+'\n')
pathlib.Path('build/actor_sound_ids.h').write_text('/* Generated original soundbank mapping. */\nstatic const unsigned short actor_sound_ids[]={'+','.join('SFX_'+r['file'].upper() for r in records)+'};\nstatic const unsigned short actor_sound_ticks[]={'+','.join(str(min(65535,r['ticks'])) for r in records)+'};\nstatic const unsigned char actor_sound_loops[]={'+','.join(str(int(r['loop'])) for r in records)+'};\nstatic const unsigned int actor_sound_bytes[]={'+','.join(str(r['bytes']+1024) for r in records)+'};\n#define ACTOR_SOUND_COUNT '+str(len(records))+'\n')
print('Extracted',len(records),'original actor sounds,',sum(r['bytes'] for r in records),'WAV bytes')

"""Original PHeart and eleven glass-shard meshes, plus authored skins."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import json,pathlib,struct,sys
from game_assets import AssetLibrary
from mesh_assets import mesh,point,rotate
from ds_texture import translucent_set
lib=AssetLibrary(sys.argv[1]);package=lib.package('UnrealI')
unit=json.load(open('build/campaign/vortex/bsp_report.json'))['unit_scale_q16']/65536
out=['/* Generated original debris mesh content. */','#include "prop_mesh.h"']
out.append('#define DEBRIS_UNIT_SCALE '+str(round(unit*65536)))
textures=[(['UnrealI','Skins','Jmisc1'],False),(['GenIn','Glass','Glassh'],True),(['PlayrShp','Panel','vscreen3'],True),(['PlayrShp','Panel','Vscreen1'],True)]
textures.extend([(['UnrealI','Skins','Jparts1'],False),(['UnrealI','Skins','BloodSpot'],True)])
textures.extend([(['UnrealI','Skins',name],False) for name in ('Jm1h','JArm11','Jleg11')])
for i,(ref,alpha) in enumerate(textures):
 t=lib.texture(ref)
 if alpha:frames,palette=translucent_set([t]);pixels=frames[0]
 else:pixels=t['pixels'];palette=t['palette']
 out.append(f'static const unsigned char debris_tex{i}[{TEXTURE_TEXELS}] __attribute__((aligned(4)))={{'+','.join(map(str,pixels))+'};')
 out.append(f'static const unsigned short debris_pal{i}[{len(palette)}] __attribute__((aligned(4)))={{'+','.join(map(str,palette))+'};')
out.append('static const DebrisTexture debris_textures[]={'+','.join('{'+f'debris_tex{i},debris_pal{i},{int(alpha)}'+'}' for i,(_,alpha) in enumerate(textures))+'};')
names=['PHeartM']+['Glass'+str(i) for i in range(1,12)]+["ThighM","blood2M","FlareM","Male1Head","Arm1M","Leg1M"];entries=[];report=[]
for i,name in enumerate(names):
 m=mesh(package,package.find([name],'Mesh'));frames=m['frames'] if not i or name=='FlareM' else 6 if name=='blood2M' else 1
 if name=='FlareM':out.append('#define DEBRIS_FLARE_OUT_FRAME '+str(m['sequences']['out']['start']))
 positions=[]
 for frame in range(frames):
  for v in range(m['frame_vertices']):
   p=point(struct.unpack_from('<I',m['vertices'],(frame*m['frame_vertices']+v)*4)[0]);q=rotate(tuple((p[j]-m['origin'][j])*m['scale'][j] for j in range(3)),m['rotation']);positions.append((round(q[0]*unit),round(q[2]*unit),round(-q[1]*unit)))
 triangles=[t for t in m['triangles'] if not t[9]&1]
 for label,typ,rows in [('pos','short',positions),('tri','unsigned short',[t[:3] for t in triangles]),('uv','short',[tuple(round(v*TEXTURE_SIZE/16) for v in t[3:9]) for t in triangles])]:
  out.append(f'static const {typ} debris_{i}_{label}[][{len(rows[0])}]={{'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'};')
 out.append(f'static const unsigned char debris_{i}_material[]={{'+','.join(str(int(name=='FlareM' and t[10]==0)) for t in triangles)+'};')
 radius=max(abs(v) for p in positions for v in p)
 entries.append('{'+f'{m["frame_vertices"]},{len(triangles)},{frames},{frames},0,{radius},debris_{i}_pos,debris_{i}_tri,debris_{i}_uv,debris_{i}_material,debris_{i}_material'+'}')
 report.append(dict(name=name,frames=frames,polygons=len(triangles),lod=m.get("lod",{})))
out.append('static const PropMesh debris_meshes[]={'+','.join(entries)+f'}};\n#define DEBRIS_TEXTURE_COUNT {len(textures)}\n#define DEBRIS_MESH_COUNT {len(entries)}')
pathlib.Path('build/vortex_debris.h').write_text('\n'.join(out)+'\n')
pathlib.Path('build/vortex_debris_report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))

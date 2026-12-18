"""Retail Dispersion Pistol animation stream and original effect/pickup assets."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import json,pathlib,struct,sys
from game_assets import AssetLibrary
from mesh_assets import mesh,point,rotate
from ds_texture import translucent_set
from weapon_fire import bake
library=AssetLibrary(sys.argv[1]);p=library.package('UnrealI');out=['/* Original retail weapon assets; generated. */'];report={}
def find(name):return next(i+1 for i,o in enumerate(p.exports) if o['name'].lower()==name.lower() and p.reference(o['cls'])[-1].lower()=='mesh')
def emit(name,ctype,rows,width=None):
    if width:out.append(f'static const {ctype} {name}[][{width}]={{'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'};')
    else:out.append(f'static const {ctype} {name}[]={{'+','.join(map(str,rows))+'};')
def positions(m,frame,scale):
    return [tuple(round(x*scale) for x in rotate(tuple((point(struct.unpack_from('<I',m['vertices'],(frame*m['frame_vertices']+i)*4)[0])[j]-m['origin'][j])*m['scale'][j] for j in range(3)),m['rotation'])) for i in range(m['frame_vertices'])]
m=mesh(p,find('DPistol'),reduce=False);data=bytearray(struct.pack('<4I',0x50575344,1,m['frame_vertices'],m['frames']))
for frame in range(m['frames']):
    for x,y,z in positions(m,frame,4096):
        v=(round(y+2*4096),round(z-2*4096),round(-x-3.8*4096));assert all(-32768<=n<=32767 for n in v);data.extend(struct.pack('<3h',*v))
destination=pathlib.Path('build/nitrofs/weapons');destination.mkdir(parents=True,exist_ok=True);(destination/'dispersion.bin').write_bytes(data)
out.append(f'#define DISP_VERTICES {m["frame_vertices"]}\n#define DISP_FRAMES {m["frames"]}')
report['viewmodel']=dict(frames=m['frames'],vertices=m['frame_vertices'],sequences=m['sequences'],scale=m['scale'],rotation=m['rotation'],offset=[3.8,2,-2],stream_bytes=len(data),lod=m.get("lod",{}))
body=[]
for names in [('FireEffect1u','FireEffect1t'),('FireEffect1e','FireEffect1d'),('FireEffect1a','FireEffect1'),('FireEffect1pb','FireEffect1o'),('FireEffect1p','FireEffect1ob')]:
    for name in names:
        frames=bake(p,p.find(['Effect1',name],'Texture'));pixels,palette=translucent_set(frames);body.append((pixels,palette))
for i,(pixels,palette) in enumerate(body):emit('disp_fx_pixels_'+str(i),'unsigned char',pixels,TEXTURE_TEXELS);emit('disp_fx_palette_'+str(i),'unsigned short',palette)
out.append(f'static const unsigned char (*const disp_fx_pixels[])[{TEXTURE_TEXELS}]={{'+','.join('disp_fx_pixels_'+str(i) for i in range(10))+'};')
out.append('static const unsigned short *const disp_fx_palettes[]={'+','.join('disp_fx_palette_'+str(i) for i in range(10))+'};')
for i,prefix in enumerate(['dseY_A','DISE_A','DseO_A']):
    frames=[library.texture(['UnrealI','DispExpl',prefix+f'{j:02d}']) for j in range(8)];pixels,palette=translucent_set(frames);emit('disp_hit_pixels_'+str(i),'unsigned char',pixels,TEXTURE_TEXELS);emit('disp_hit_palette_'+str(i),'unsigned short',palette)
out.append(f'static const unsigned char (*const disp_hit_pixels[])[{TEXTURE_TEXELS}]={{disp_hit_pixels_0,disp_hit_pixels_1,disp_hit_pixels_2}};')
out.append('static const unsigned short *const disp_hit_palettes[]={disp_hit_palette_0,disp_hit_palette_1,disp_hit_palette_2};')
m=mesh(p,find('plasmaM'));emit('disp_bolt_points','short',positions(m,0,64),3);emit('disp_bolt_triangles','unsigned short',[t[:3] for t in m['triangles']],3);emit('disp_bolt_uv','short',[tuple(round(v*TEXTURE_SIZE/16) for v in t[3:9]) for t in m['triangles']],6);emit('disp_bolt_material','unsigned char',[t[10] for t in m['triangles']]);out.append(f'#define DISP_BOLT_POLYGONS {len(m["triangles"])}')
m=mesh(p,find('Spark3M'));emit('disp_spark_points','short',positions(m,0,256)+positions(m,1,256),3);out.append(f'#define DISP_SPARK_VERTICES {m["frame_vertices"]}')
m=mesh(p,find('WeaponPowerUpMesh'));emit('disp_power_points','short',[q for frame in range(20) for q in positions(m,frame,64)],3);emit('disp_power_triangles','unsigned short',[t[:3] for t in m['triangles']],3);emit('disp_power_uv','short',[tuple(round(v*TEXTURE_SIZE/16) for v in t[3:9]) for t in m['triangles']],6);emit('disp_power_material','unsigned char',[t[10] for t in m['triangles']]);out.append(f'#define DISP_POWER_VERTICES {m["frame_vertices"]}\n#define DISP_POWER_POLYGONS {len(m["triangles"])}')
t=p.texture(m['textures'][1]);emit('disp_power_pixels','unsigned char',t['pixels']);emit('disp_power_palette','unsigned short',t['palette']);pixels,palette=translucent_set(bake(p,m['textures'][0]));emit('disp_power_glow','unsigned char',pixels,TEXTURE_TEXELS);emit('disp_power_glow_palette','unsigned short',palette)
pathlib.Path('build/dispersion_assets.h').write_text('\n'.join(out)+'\n');pathlib.Path('build/dispersion_report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report['viewmodel'],indent=2))

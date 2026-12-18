"""Convert original Unreal .3d weapon animation frames and PCX skins for DS."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import json
import pathlib
import struct
import sys
from PIL import Image


def signed(value, bits):
    return value-(1<<bits) if value & (1<<(bits-1)) else value


def convert(root, stem, animation, frame_numbers):
    data=(root/(stem+'_d.3d')).read_bytes()
    anim=(root/animation).read_bytes()
    polys, vertices=struct.unpack_from('<HH',data)
    frames,stride=struct.unpack_from('<HH',anim)
    if len(data)!=48+polys*16 or stride<vertices*4 or len(anim)<4+frames*stride:
        raise ValueError('Invalid original mesh layout')
    triangles,uv=[],[]
    muzzle_vertices=set()
    for i in range(polys):
        record=struct.unpack_from('<3HBB6BBB',data,48+i*16)
        if record[3]&15 in (2,8):
            if record[3]&15==2:
                muzzle_vertices.update(record[:3])
            continue  # Animated effect/placeholder faces rendered separately.
        if any(v>=vertices for v in record[:3]):
            raise ValueError('Invalid mesh vertex index')
        triangles.append(record[:3])
        uv.append(tuple(round(v*TEXTURE_SIZE/256*16) for v in record[5:11]))
    positions=[]
    muzzles=[]
    for frame in frame_numbers:
        if frame>=frames:
            raise ValueError('Animation frame out of range')
        points=[]
        for i in range(vertices):
            packed,=struct.unpack_from('<I',anim,4+frame*stride+i*4)
            x,y,z=signed(packed&2047,11),signed((packed>>11)&2047,11),signed((packed>>22)&1023,10)
            if stem=='dgun':
                point=(-x*.002+.46,z*.004-.68,-(2+(y+85)*.0012))
            else:
                point=(x*.003+.50,-y*.003+.10,z*.003-1.50)
            points.append(tuple(round(v*4096) for v in point))
        positions.append(points)
        minimum_z=min(p[2] for p in points)
        tip=[points[i] for i in muzzle_vertices] if muzzle_vertices else [p for p in points if p[2]<=minimum_z+64]
        muzzles.append(tuple(round(sum(p[a] for p in tip)/len(tip)) for a in range(3)))
    image=Image.open(root/(stem+'.pcx')).convert('P')
    palette=image.getpalette()
    pixels=image.resize((TEXTURE_SIZE,TEXTURE_SIZE),Image.Resampling.NEAREST).tobytes()
    colors=[(palette[i*3]>>3)|((palette[i*3+1]>>3)<<5)|((palette[i*3+2]>>3)<<10) for i in range(256)]
    if len(sys.argv)>2:
        from game_assets import AssetLibrary
        from mesh_assets import mesh, point, rotate
        name = 'DPistol' if stem=='dgun' else 'AutoMagR'
        package = AssetLibrary(sys.argv[2]).package('UnrealI')
        m = mesh(package, package.find([name], 'Mesh'), reduce=False)
        # AutoMag's material zero is its translucent muzzle effect.
        body = [face for face in m['triangles'] if face[10]==1]
        muzzle_vertices = {v for face in m['triangles'] if face[10]==0 for v in face[:3]}
        triangles = [face[:3] for face in body]
        uv = [tuple(round(v*TEXTURE_SIZE/16) for v in face[3:9]) for face in body]
        vertices = m['frame_vertices']
        offset = (3.8, 2, -2) if stem=='dgun' else (4.8, 1.7, -2.7)
        # Perspective is invariant to uniform view-space scaling. Some select
        # and reload vertices exceed DS signed 4.12 range at full AutoMag scale.
        fixed_scale = 4096 if stem=='dgun' else 2048
        positions = []
        for frame in frame_numbers:
            points=[]
            for i in range(vertices):
                raw=point(struct.unpack_from('<I',m['vertices'],(frame*vertices+i)*4)[0])
                x,y,z=rotate(tuple((raw[j]-m['origin'][j])*m['scale'][j] for j in range(3)),m['rotation'])
                points.append(tuple(round(v*fixed_scale) for v in (y+offset[1],z+offset[2],-x-offset[0])))
            positions.append(points)
        if muzzle_vertices:
            muzzles = [tuple(round(sum(frame[i][j] for i in muzzle_vertices)/len(muzzle_vertices))
                             for j in range(3)) for frame in positions]
        texture=package.texture(m['textures'][1],TEXTURE_SIZE)
        pixels=texture['pixels'];colors=texture['palette']
    if stem == 'pistol':
        directory = pathlib.Path('build/nitrofs/weapons')
        directory.mkdir(parents=True, exist_ok=True)
        with (directory/'automag.bin').open('wb') as stream:
            stream.write(struct.pack('<4I', 0x50575344, 1, vertices, frames))
            for frame in positions:
                for vertex in frame:
                    stream.write(struct.pack('<3h', *vertex))
        mag_muzzles = sorted(muzzle_vertices)
        assert mag_muzzles
    return dict(name=stem,positions=positions,triangles=triangles,uv=uv,muzzles=muzzles,pixels=pixels,palette=colors,
                vertices=vertices,frames=frame_numbers,muzzle_vertices=mag_muzzles if stem=='pistol' else [])


root=pathlib.Path(sys.argv[1])/'Source/Unreal/Models'
weapons=[convert(root,'dgun','dgun_a.3d',[14,11,12,13]),
         convert(root,'pistol','Pistol_a.3d',range(190))]
text=['/* Generated original weapon meshes and skins; do not commit. */',
      '#include "weapon_mesh.h"']
for i,w in enumerate(weapons):
    text += [f'static const short weapon_{i}_positions[][3] = {{']
    text += ['{'+','.join(map(str,p))+'},' for frame in w['positions'][:4] for p in frame]
    text += ['};',f'static const unsigned short weapon_{i}_triangles[][3] = {{']
    text += ['{'+','.join(map(str,p))+'},' for p in w['triangles']]
    text += ['};',f'static const short weapon_{i}_uv[][6] = {{']
    text += ['{'+','.join(map(str,p))+'},' for p in w['uv']]
    text += ['};',f'static const short weapon_{i}_muzzle[][3] = {{']
    text += ['{'+','.join(map(str,p))+'},' for p in w['muzzles'][:4]]
    text += ['};',f'static const unsigned char weapon_{i}_pixels[] __attribute__((aligned(4))) = {{'+','.join(map(str,w['pixels']))+'};',
             f'static const unsigned short weapon_{i}_palette[] __attribute__((aligned(4))) = {{'+','.join(map(str,w['palette']))+'};']
text += [f'#define MAG_VERTICES {weapons[1]["vertices"]}', f'#define MAG_FRAMES {len(weapons[1]["frames"])}',
         'static const unsigned char mag_muzzle_indices[] = {'+','.join(map(str,weapons[1]['muzzle_vertices']))+'};']
# AutoMag geometry, fallback pose, skin and palette reside on NitroFS until pickup.
mag=weapons[1]
sections=[('3h',mag['positions'][0]),('3H',mag['triangles']),('6h',mag['uv'])]
blob=bytearray()
for fmt,rows in sections:
    for row in rows:
        blob.extend(struct.pack('<'+fmt,*row))
blob.extend(bytes(-len(blob)%4))
blob.extend(struct.pack('<256H',*mag['palette']))
blob.extend(mag['pixels'])
(pathlib.Path('build/nitrofs/weapons')/'automag-model.bin').write_bytes(blob)
text += [f'#define MAG_POLYGONS {len(mag["triangles"])}',
         '#ifdef HAVE_CAMPAIGN', 'static WeaponMesh weapon_meshes[] = {',
         '#else','static const WeaponMesh weapon_meshes[] = {','#endif']
for i,w in enumerate(weapons):
    if i==1:
        text+=['#ifdef HAVE_CAMPAIGN','{.vertices=MAG_VERTICES,.polygons=MAG_POLYGONS},','#else']
    text += ['{'+f'.positions=weapon_{i}_positions,.triangles=weapon_{i}_triangles,.uv=weapon_{i}_uv,.muzzle=weapon_{i}_muzzle,'+
             f'.pixels=weapon_{i}_pixels,.palette=weapon_{i}_palette,.vertices={w["vertices"]},.polygons={len(w["triangles"])}'+'},']
    if i==1:text+=['#endif']
text += ['};']
pathlib.Path('build/weapons.h').write_text('\n'.join(text)+'\n')
report=[dict(name=w['name'],vertices=w['vertices'],triangles=len(w['triangles']),frames=list(w['frames'])) for w in weapons]
pathlib.Path('build/weapon_report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

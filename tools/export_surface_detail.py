"""Crop original door/weapon UV regions into 32x32 detail textures.

Topology, vertex streams and source UV mapping are unchanged. Each crop uses
its parent's palette; runtime UVs map the same original texel locations.
"""
import argparse,json,math,pathlib,struct
from PIL import Image
from game_assets import AssetLibrary
from mesh_assets import mesh

def crop_bounds(uv,weapon=False):
    out=[]
    for axis in (0,1):
        values=uv[axis::2];low=min(values)/16;high=max(values)/16
        if weapon:
            # Overlapping half-atlas regions share textures across triangles.
            candidates=[o for o in (0,8,16) if o<=low and high<=o+16]
            origin,size=(candidates[0],16) if candidates else (0,32)
        else:
            origin=math.floor(low/4)*4;size=max(4,math.ceil((high-origin)/4)*4)
        out.extend((origin,size))
    if max(out[1::2])>32:return None
    if out[1]==32 and out[3]==32:return None
    return tuple(out)

def export(packages):
    lib=AssetLibrary(packages);patches=[];keys={};cache={};world=[];movers=[];weapon=[]
    def patch(ref,uv,parent,weapon=False):
        bounds=crop_bounds(uv,weapon)
        if bounds is None:return -1,list(uv)
        ox,sx,oy,sy=bounds;key=(tuple(ref),bounds,parent)
        if key not in keys:
            if tuple(ref) not in cache:
                p=lib.package(ref[0]);i=p.find(ref[1:],'Texture');t=p.texture(i,256)
                im=Image.frombytes('P',(256,256),t['pixels']);im.putpalette([c for rgb in t['palette_rgb'] for c in rgb]);cache[tuple(ref)]=im
            im=cache[tuple(ref)];rgb=im.convert('RGB')
            # Repeat source UVs when a cropped face straddles the wrap seam.
            tiled=Image.new('RGB',(768,768))
            for y in range(3):
                for x in range(3):tiled.paste(rgb,(x*256,y*256))
            x=(ox%32)*8+256;y=(oy%32)*8+256
            crop=tiled.crop((x,y,x+sx*8,y+sy*8)).resize((32,32),Image.Resampling.BOX).quantize(palette=im,dither=Image.Dither.NONE)
            keys[key]=len(patches);patches.append(dict(parent=parent,bounds=bounds,reference='.'.join(ref),pixels=crop.tobytes()))
        uv2=[round((v/16-(ox if j%2==0 else oy))*32/(sx if j%2==0 else sy)*16) for j,v in enumerate(uv)]
        # Original texel position must survive the change of UV basis.
        for j,(a,b) in enumerate(zip(uv,uv2)):
            recovered=b/16*(sx if j%2==0 else sy)/32+(ox if j%2==0 else oy)
            assert abs(recovered-a/16)<=1/16
        return keys[key],uv2
    raw=pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes();h=struct.unpack_from('<32I',raw)
    chunks={k:(o,n,s) for k,o,n,s in [struct.unpack_from('<4I',raw,128+j*16) for j in range(h[3])]}
    names=json.load(open('build/campaign/vortex/bsp_report.json'))['material_names'];door={i for i,n in enumerate(names) if '.door.' in n.lower()}
    o,n,s=chunks[23];extra={}
    for j in range(n):
        v=struct.unpack_from('<H5h',raw,o+j*s);extra[v[0]]=v[4:6]
    target_primitives=set()
    po,pn,ps=chunks[1];mo,_,_=chunks[6]
    for i in range(pn):
        if names[raw[mo+i]].lower()!='playrshp.base.fibrg_30':continue
        points=struct.unpack_from('<9h',raw,po+i*ps)
        center=[sum(points[j::3])/3 for j in range(3)]
        if -1900<center[0]<-1650 and -2800<center[1]<-2300 and 4900<center[2]<5300:target_primitives.add(i)
    o,n,s=chunks[6];materials=raw[o:o+n];o,_,_=chunks[7];flags=raw[o:o+n];o,_,_=chunks[5]
    for i,mat in enumerate(materials):
        if (mat not in door and i not in target_primitives) or flags[i]&128:continue
        uv=list(struct.unpack_from('<6h',raw,o+i*12))
        if flags[i]&16:uv.extend(extra[i] if flags[i]&32 else [uv[j]-uv[j+2]+uv[j+4] for j in (0,1)])
        k,coords=patch(names[mat].split('.'),uv,mat)
        if k>=0:world.append((i,k,coords+[0]*(8-len(coords))))
    o,n,s=chunks[15]
    for i in range(n):
        v=struct.unpack_from('<15hHBB',raw,o+i*s);mat=v[16]
        if mat not in door:continue
        k,coords=patch(names[mat].split('.'),list(v[9:15]),mat)
        if k>=0:movers.append((i,k,coords+[0,0]))
    door_count=len(patches)
    p=lib.package('UnrealI');m=mesh(p,next(i+1 for i,o in enumerate(p.exports) if o['name']=='DPistol'))
    # DPistol solid slot is the skin; effect material is rendered separately.
    ref=['UnrealI']+p.reference(m['textures'][1]);uvs=[]
    for i,t in enumerate(m['triangles']):
        uv=[v*2 for v in t[3:9]];k,coords=patch(ref,uv,0,True);weapon.append(k);uvs.append(coords)
    lines=['/* Generated original-texture crops. */','#include "surface_detail.h"']
    for label,rows in [('world',world),('mover',movers)]:
        lines.append('static const SurfaceDetail detail_'+label+'[]={'+','.join('{'+f'{i},{k},'+'{'+','.join(map(str,uv))+'}}' for i,k,uv in rows)+'};')
        lines.append('#define DETAIL_'+label.upper()+'_COUNT '+str(len(rows)))
    door.update(materials[i] for i in target_primitives)
    lines.append('static const unsigned char detail_door_material[]={'+','.join(str(int(i in door)) for i in range(120))+'};')
    lines.append('static const short detail_weapon_patch[]={'+','.join(map(str,weapon))+'};')
    lines.append('static const short detail_weapon_uv[][6]={'+','.join('{'+','.join(map(str,uv))+'}' for uv in uvs)+'};')
    order=sorted(range(len(weapon)),key=lambda i:weapon[i]);lines.append('static const unsigned short detail_weapon_order[]={'+','.join(map(str,order))+'};')
    destination=pathlib.Path('build/nitrofs/textures');destination.mkdir(parents=True,exist_ok=True)
    (destination/'surface-detail.bin').write_bytes(b''.join(p['pixels'] for p in patches))
    lines.append('static const unsigned char detail_parent[]={'+','.join(str(p['parent']) for p in patches)+'};')
    lines.append('#define DETAIL_DOOR_TEXTURES '+str(door_count)+'\n#define DETAIL_TEXTURES '+str(len(patches)))
    # Remove the retired overlay payload when updating an existing NitroFS tree.
    (destination/'detail-layers.bin').unlink(missing_ok=True)
    pathlib.Path('build/surface_detail_assets.h').write_text('\n'.join(lines)+'\n')
    report=dict(texture_size=32,door_textures=door_count,weapon_textures=len(patches)-door_count,world_faces=len(world),mover_faces=len(movers),weapon_faces=sum(k>=0 for k in weapon),geometry_added=0,texture_bytes=len(patches)*1024,patches=[{k:v for k,v in p.items() if k!='pixels'} for p in patches])
    pathlib.Path('build/surface_detail_report.json').write_text(json.dumps(report,indent=2)+'\n');print({k:v for k,v in report.items() if k!='patches'})
if __name__=='__main__':
    a=argparse.ArgumentParser();a.add_argument('packages');export(a.parse_args().packages)

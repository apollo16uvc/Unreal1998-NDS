"""Rebake the castle with the actual fixed-point camera and a padded viewport."""
from intro61 import BASE,ds,table
from export_bsp import export
from pathlib import Path
import numpy as np
import ctypes, subprocess,struct

def matrices(views):
    def unit(v):return v/np.linalg.norm(v,axis=1,keepdims=True)
    f=unit(views[:,3:6])
    right=unit(np.cross(f,views[:,6:9]))
    basis=np.rint(np.stack([right,np.cross(right,f),-f],axis=2)*4096).astype(int)
    translation=-np.rint(np.einsum('fi,fij->fj',views[:,:3],basis)/4096).astype(int)
    m=np.column_stack([basis.reshape(-1,9),translation])
    assert abs(m).max()<32768
    return m.astype('<i2')

def bake():
    path=Path('build/disc/maps/Unreal.unr')
    tri,ids,surf,points,vectors,zones,*_=export(path,raw_world='intro')
    keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
    views=table(Path('prebuilt/menu60.bin').read_bytes())[0]
    xyz=np.ascontiguousarray(np.rint(ds(np.array(tri)[keep]-[0,0,4096])*4),dtype='<i4')
    flags=np.array([surf[ids[i]][1] for i in keep])
    cutout=((flags&0x0400000e)!=0).astype('u1')
    # Do not let a rejected backface occlude a more distant front face.
    normal=np.zeros((len(keep),3),dtype='<f4')
    for j,k in enumerate(keep):
        if zones[k]!=(0,1) or flags[j]&0x044001af:continue
        axis=ds(np.array(vectors[surf[ids[k]][-1]]))
        if abs(np.linalg.norm(axis)-1)<.001 and np.max(abs((xyz[j]-xyz[j,0])@axis))<=2:normal[j]=axis
    eye=views.astype('<i2')
    m=matrices(views)
    subprocess.run(['cc','-shared','-fPIC','-O3','tools/intro_visibility62.c','-o','build/visibility62.so','-lm'],check=True)
    func=ctypes.CDLL('./build/visibility62.so').bake
    func.argtypes=[ctypes.c_int,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int,ctypes.c_void_p,ctypes.c_void_p]
    func.restype=None
    per_frame=np.zeros((len(m),len(keep)),np.uint8)
    func(len(keep),xyz.ctypes.data,eye.ctypes.data,normal.ctypes.data,cutout.ctypes.data,len(m),m.ctypes.data,per_frame.ctypes.data)
    np.save('build/vis62.npy',per_frame)
    print('triangles',per_frame.any(0).sum(),'peak single',per_frame.sum(1).max())
    for step in (4,12):
        mask=np.maximum.reduceat(per_frame,np.arange(0,len(m),step),axis=0)
        print(step,'frame peak',mask.sum(1).max(),'mean',mask.sum(1).mean())
    return per_frame

from game_assets import Package,AssetLibrary
from export_bsp import property_reader
from intro60 import palettes,stripify
from intro61 import pack_cells
from pack_world_quads import pair
from collections import defaultdict
import colorsys

def geometry(root,per_frame,lighting=None,refine=None):
    p=Package(root/'maps/Unreal.unr')
    tri,ids,surf,points,vectors,zones,*_=export(p.path,raw_world='intro')
    keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
    refs=sorted({surf[ids[k]][0] for k in keep})
    _,slots,_=palettes(Path('prebuilt/menu59.bin').read_bytes())
    lib=AssetLibrary(root/'packages')
    dims={}
    for ref in refs:
        name=p.reference(ref)
        tex=lib.texture(name,32) if name[-1].lower()!='flames1' else dict(width=128,height=128)
        dims[ref]=[tex['width'],tex['height']]
    if refine:
        tri,ids,zones,keep,per_frame=refine(tri,ids,zones,keep,per_frame)
    if lighting:
        baked=lighting(p.path,tri,ids,[keep[j] for j in np.flatnonzero(per_frame.any(0))])
    else:
        lights=[]
        for o in p.exports:
            if p.reference(o['cls'])[-1:]!=['Light']:continue
            d=property_reader(o,p.names)[0]
            x=np.array(struct.unpack('3f',d['Location']))
            bright,h,s,r=[d.get('Light'+k,bytes([default]))[0] for k,default in zip(('Brightness','Hue','Saturation','Radius'),(64,0,255,64))]
            lights.append((x,25*r,np.array(colorsys.hsv_to_rgb(h/256,1-s/255,bright/255))*(.21 if r>200 else 1.65)))
        locations,radii,colors=map(np.array,zip(*lights))
    vertex={};tris={};texid={}
    for j in np.flatnonzero(per_frame.any(0)):
        i=keep[j];t=np.array(tri[i])
        ref,flags,base,u,v,pu,pv,normal=surf[ids[i]]
        uv=((t-points[base])@np.array([vectors[u],vectors[v]]).T+[pu,pv])/dims[ref]
        uv=np.rint((uv-np.floor(uv.min(0)))*512).astype(int)
        xyz=np.rint(ds(t-[0,0,4096])*4).astype(int)
        if lighting:
            col=baked[i]
        else:
            delta=locations[None,:,:]-t[:,None,:]
            dist=np.linalg.norm(delta,axis=2)
            angle=np.abs(delta@vectors[normal])/(1+dist)
            light=[.24,.25,.31]+((.35+.65*angle)*np.maximum(0,1-dist/radii)**2)@colors
            if flags&0x400000:light[:]=1
            col=np.clip(light*31,0,31).astype(int)@[1,32,1024]
        tris[j]=tuple(tuple(map(int,row)) for row in np.column_stack((xyz,col,uv)))
        texid[j]=refs.index(ref)
    quads={}
    for j in tris:
        if j+1 not in tris:continue
        a,b=keep[j],keep[j+1]
        if ids[a]!=ids[b] or zones[a]!=zones[b] or surf[ids[a]][1]&0x0400000f:continue
        q=pair(tris[j],tris[j+1])
        if q:quads[j]=q
    cells=[]
    for g in range(0,len(per_frame),12):
        # A strip or quad inherits the union of its triangles' required frames.
        phases=np.bitwise_or.reduce(per_frame[g:g+12]<<(np.arange(len(per_frame[g:g+12]))[:,None]//4),axis=0)
        batches=defaultdict(list);faces=[];masks={};skip=-1
        for j in np.flatnonzero(phases):
            if j==skip:continue
            bits=int(phases[j]);points=tris[j]
            if j in quads and phases[j+1]:
                points=quads[j];bits|=int(phases[j+1]);skip=j+1
            index=len(faces)
            masks[index]=(bits,bits)
            faces.append(tuple(vertex.setdefault(v,len(vertex)) for v in points))
            batches[texid[j],len(points)-3].append(index)
        assert len(faces)<=4096
        cell=[]
        for (tex,q),indexes in sorted(batches.items()):
            fmt=0x8000|tex|(q<<8)|(slots[tex]<<9)
            runs=[]
            for run in stripify(indexes,faces,q):
                if run[0]&32768:runs.append(run)
                else:runs.extend([c] for c in run)
            cell.append((fmt,runs))
        cells.append((cell,faces,masks))
    print('vertices',len(vertex),'quads',len(quads))
    return np.array(list(vertex)),cells

def generate(per_frame):
    src=Path('prebuilt/menu60.bin').read_bytes()
    views=table(src)[0]
    vs,cells=geometry(Path('build/disc'),per_frame)
    data,h=pack_cells(src,matrices(views),vs,cells)
    Path('prebuilt/menu62.bin').write_bytes(data)
    Path('prebuilt/intro62_sizes.h').write_text(h)

if __name__=='__main__':generate(bake())

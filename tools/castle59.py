"""Path-specific visibility and indexed native GX recipes for the DS intro."""
import struct
from collections import defaultdict, Counter
from pathlib import Path
import numpy as np
from pack_world_quads import pair

def zones_at(cam,planes,pz):
    for pos in cam[:,:3]:
        node=0
        while True:
            (x,y,z,h),back,front,_=planes[node]
            side=int(pos @ (x,y,z)>=h)
            child=front if side else back
            if child<0:
                yield pz[node][side]
                break
            node=child

def hierarchy(world,zones):
    # Main world and the liquid volume get separate trees. Keep disconnected
    # backdrop and editor geometry eligible even without a connecting portal.
    levels=[]
    def visit(indices,depth,water):
        box=world[indices].reshape(-1,3)
        low,high=box.min(0),box.max(0)
        if len(levels)==depth:levels.append([])
        levels[depth].append((low,high,indices,water))
        if len(indices)>10:
            axis=(high-low).argmax()
            order=indices[np.argsort(world[indices,:,axis].mean(1))]
            for child in np.array_split(order,2):visit(child,depth+1,water)
    water=np.array([3 in z and 1 not in z for z in zones])
    for flag in [False,True]:visit(np.flatnonzero(water==flag),0,flag)
    return levels

def visibility(world,zones,portals,cam,basis,planes,pz,span,visible):
    # Bake once. Descend only branches intersecting the expanded view.
    # Liquid surfaces are the only portals leading out of the camera zone.
    assert set(zones_at(cam,planes,pz))=={1}
    tree=hierarchy(world,zones)
    blocks=[]
    for level in tree:
        lo,hi,indices,water=zip(*level)
        blocks.append(((np.array(hi)+lo)*.5,(np.array(hi)-lo)*.5,indices,np.array(water)))
    result=np.zeros(((len(cam)+span-1)//span,len(world)),np.uint8)
    tested=blocked=0
    for frame,(c,b) in enumerate(zip(cam,basis)):
        # Reject under-water branches only if every portal is out of view.
        axes=b@np.array([[1,-1,0,0],[0,0,1,-1],[1.05,1.05,.79,.79]])
        opening=((portals-c[:3])@axes).max(1)
        wet=(opening>=0).all(1).any()
        blocked+=int(not wet)
        active=np.arange(2)
        leaves=[]
        for centre,extent,indices,water in blocks:
            on=((centre[active]-c[:3])@axes+extent[active]@abs(axes)>=-1).all(1)
            active=active[on & (~water[active] | wet)]
            leaves.extend(indices[k] for k in active if len(indices[k])<=10)
            parent=np.cumsum([len(ix)>10 for ix in indices])-1
            children=[parent[k]*2 for k in active if len(indices[k])>10]
            if not children:break
            active=(np.array(children)[:,None]+[0,1]).ravel()
        ids=np.sort(np.concatenate(leaves))
        tested+=len(ids)
        view=np.ascontiguousarray((world[ids]-c[:3])@b,dtype='f')
        hit=np.zeros(len(ids),np.uint8)
        visible(len(ids),view.ctypes.data,hit.ctypes.data)
        result[frame//span,ids]|=hit
    print('BVH candidates',tested,'of',len(cam)*len(world),'portal closed frames',blocked)
    return result

def unpack(words):
    _,rgb,uv,xy,z=map(int,words)
    return struct.unpack('<5hH',struct.pack('<IHIH',xy,z,uv,rgb))

def compile_pack(pack,views,words,mask,selection,keep,ids,surf,zones,span):
    # Dictionary keys include exact Q12.4 UVs and vertex lighting.
    vertex,faces={},{}
    tri=[]; keys=[]; textures=[]
    for j,row in zip(selection,np.array(words,dtype='<u4').reshape(-1,16)):
        k=keep[j]
        keys.append((ids[k],zones[k]))
        textures.append((int(row[0])&65535)//256)
        tri.append(tuple(map(unpack,row[1:].reshape(3,5))))
    partners={}
    for i in range(len(tri)-1):
        if keys[i]!=keys[i+1] or surf[keys[i][0]][1]&0x0400000f:continue
        q=pair(tri[i],tri[i+1])
        if q:partners[i]=tuple(q)
    def primitive(points):
        ix=tuple(vertex.setdefault(v,len(vertex)) for v in points)
        return faces.setdefault(ix,len(faces))
    offsets=[];stream=[];worst=quads=0
    for visible in mask[:,selection]:
        offsets.append(len(stream))
        batches=defaultdict(list)
        counts=Counter()
        skip=-1
        for j in np.flatnonzero(visible):
            if j==skip:continue
            pts=tri[j]
            if j in partners and visible[j+1]:
                pts=partners[j];skip=j+1;quads+=1
            batches[textures[j],len(pts)].append(primitive(pts))
            counts[len(pts)]+=1
        assert counts[3]+2*counts[4]==visible.sum()
        cost=0
        for (tex,n),indices in batches.items():
            stream.extend([0x8000|tex|((n-3)<<8),len(indices),*indices])
            cost+=4+len(indices)*n*5
        stream.append(0)
        worst=max(worst,cost)
    assert len(vertex)<65536 and len(faces)<32768 and worst<18200-2
    data=bytearray(struct.pack('<6I',len(views),len(faces),span,len(vertex),len(offsets),worst))
    data+=views.astype('<i2').tobytes()
    for x,y,z,u,v,col in vertex:data+=struct.pack('<hhHHhh',x,y,z&65535,col,u,v)
    for f in faces:data+=struct.pack('<4H',*(f+(0,)*(4-len(f))))
    data+=np.array(offsets,'<u4').tobytes()+np.array(stream,'<u2').tobytes()
    data+=bytes(-len(data)%4)
    print('vertices',len(vertex),'primitives',len(faces),'merged',quads,'of',mask.sum(),'GX words max',worst,'pack bytes',len(data))
    Path('prebuilt/menu59.bin').write_bytes(pack+struct.pack('<I',len(data)//4)+data)
    Path('prebuilt/intro_sizes.h').write_text(f'#define INTRO_WORDS {len(data)//4}u\n#define INTRO_BATCH_WORDS {worst+2}u\n')

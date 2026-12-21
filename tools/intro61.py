"""Compile the R60 flyby into shared strip templates and camera demand masks."""
from pathlib import Path
from collections import defaultdict, Counter
import struct
import numpy as np
from export_bsp import export

BASE=145608
def table(src):
    frames,n,span,nv,groups,_=struct.unpack_from('<6I',src,BASE)
    assert span==12 and groups==(frames+11)//12
    start=BASE+24+frames*20
    views=np.frombuffer(src,'<i2',frames*10,BASE+24).reshape(-1,10).astype(float)
    vs=np.frombuffer(src,'<i2',nv*6,start).reshape(-1,6).astype(int)
    end=start+nv*12
    faces=np.frombuffer(src,'<u2',n*4,end).reshape(-1,4).astype(int)
    offsets=struct.unpack_from('<%dI'%groups,src,end+n*8)
    stream=[v for v, in struct.iter_unpack('<H',src[end+n*8+groups*4:])]
    cells=[]
    for i in offsets:
        cell=[]
        while stream[i]:
            fmt,num=stream[i:i+2];i+=2
            quad=(fmt>>8)&1
            runs=[]
            for code in stream[i:i+num]:
                if not code&0x4000:runs.append([])
                runs[-1].append(code)
            i+=num
            cell.append((fmt,runs))
        cells.append(cell)
    return views,vs,faces,cells

def ds(v):return v[..., [1,2,0]]*[1,1,-1]

def planes(path,vs,faces,cells):
    # Match the quantised positions of both halves of a native quad.
    tri,ids,surf,_,vectors,zones,*_=export(path,raw_world='intro')
    lookup=defaultdict(list)
    for i,q in enumerate(np.rint(ds(np.array(tri)-[0,0,4096])*4).astype(int)):
        lookup[tuple(sorted(map(tuple,q)))].append(i)
    normals=np.zeros((len(faces),3))
    counts={c&4095:3+((fmt>>8)&1) for cell in cells for fmt,runs in cell for run in runs for c in run}
    for idx,num in counts.items():
        pts=vs[faces[idx,:num],:3]
        halves=[pts[:3]]+([pts[[0,2,3]]] if num==4 else [])
        matches=[lookup[tuple(sorted(map(tuple,q)))] for q in halves]
        if any(len(m)!=1 for m in matches):continue
        indexes=[m[0] for m in matches]
        if len({ids[k] for k in indexes})!=1:continue
        if any(zones[k]!=(0,1) for k in indexes):continue
        s=surf[ids[indexes[0]]]
        # Only solid to exterior-world boundaries. Exclude masked, translucent,
        # two-sided, unlit, portal and non-solid materials.
        if s[1]&0x044001af:continue
        normal=ds(np.array(vectors[s[-1]]))
        if abs(np.linalg.norm(normal)-1)>.001:continue
        if np.max(abs((pts-pts[0])@normal))>2:continue
        normals[idx]=normal
    print('one-sided templates eligible',np.any(normals,axis=1).sum())
    return normals

def demand(view,pts,normals):
    # Each bit covers four consecutive camera samples. Round outwards to keep
    # edge-on faces, near-plane crossings and the DS fixed-point guard band.
    f=view[:,3:6]/16384
    up=view[:,6:9]/16384
    right=np.cross(f,up)
    d=pts[None,:,:,:]-view[:,None,None,:3]
    axes=np.stack((f*1.04+right,f*1.04-right,f*.79+up,f*.79-up),axis=1)
    inside=(np.einsum('fnki,fji->fnkj',d,axes).max(2)>=-48).all(2)
    facing=np.einsum('fni,ni->fn',d[:,:,0],normals)<=32
    def mask(a):
        return np.bitwise_or.reduce(a.astype(int)<<(np.arange(len(view))[:,None]//4),axis=0)
    return mask(inside),mask(inside&facing)

def emit(run,quad,faces):
    verts=[]
    for code in run:
        r=(code>>12)&3
        q=list(map(int,faces[code&4095][:3+quad]))
        q=q[r:]+q[:r]
        if quad and len(run)>1:q[2:]=q[2:][::-1]
        verts.extend(q[2:] if verts else q)
    return tuple(verts)

def gx_ids(verts,vs):
    # First vertex always initializes all attributes. Later vertices can
    # retain a coordinate using VTX_XY, VTX_XZ or VTX_YZ, and reuse colour.
    encoded=[verts[0]]
    for prev,i in zip(verts,verts[1:]):
        x,y,z,c=vs[i,:4]==vs[prev,:4]
        part=1 if z else 2 if y else 3 if x else 0
        encoded.append(i|(part<<13)|(int(c)<<15))
    return encoded

def pack(src,path):
    views,vs,faces,cells=table(src)
    normal=planes(path,vs,faces,cells)
    prepared=[]
    for g,cell in enumerate(cells):
        view=views[g*12:g*12+12]
        ids=sorted({code&4095 for _,runs in cell for run in runs for code in run})
        pts=vs[faces[ids],:3].copy()
        ids_index={k:i for i,k in enumerate(ids)}
        for fmt,runs in cell:
            if not fmt&256:
                for run in runs:
                    for code in run:pts[ids_index[code&4095],3]=pts[ids_index[code&4095],0]
        before,after=demand(view,pts,normal[ids])
        masks=dict(zip(ids,zip(before,after)))
        prepared.append((cell,faces,masks))
    return pack_cells(src,views,vs,prepared)

def pack_cells(src,views,vs,cells):
    assert len(vs)<=8192
    templates={};recipe=[];index=[];stats=Counter()
    peak=0
    for g,(cell,faces,masks) in enumerate(cells):
        view=views[g*12:g*12+12]
        costs=[0]*8;vertices=[0]*8
        offset=len(recipe)
        words=0
        for fmt,runs in cell:
            quad=(fmt>>8)&1
            tokens=[]
            for run in runs:
                a=b=0
                for c in run:
                    x,y=masks[c&4095];a|=int(x);b|=int(y)
                for k in range(3):
                    if k*4<len(view):
                        stats['input']+=len(run)
                        if not (a>>k)&1:stats['frustum']+=len(run)
                        elif not (b>>k)&1:stats['back']+=len(run)
                if not b:continue
                verts=emit(run,quad,faces)
                key=(len(run),tuple(gx_ids(verts,vs)))
                words+=sum(5-bool(t&0x6000)-bool(t&0x8000) for t in key[1])
                slot=templates.setdefault(key,len(templates))
                assert slot<8192
                tokens.append(slot|(b<<13))
                for window in (1,2,3,4,6,7):
                    if b&window:
                        costs[window]+=len(run)
                        vertices[window]+=len(verts)
            if tokens:
                recipe.extend([fmt,len(tokens),*tokens])
        recipe.append(0)
        # Worst case for the whole cell includes all active strips plus
        # at most one loose primitive block per texture/type.
        words+=6*len(cell)+3*sum(len(run)>1 for _,runs in cell for run in runs)
        peak=max(peak,words)
        assert costs[7]+1<=2048 and vertices[7]+4<=6144
        index.extend([offset]+[costs[k]|(vertices[k]<<16) for k in (1,2,4,3,6,7)])
    print(stats,'templates',len(templates),'recipe',len(recipe),'peak words bound',peak)
    # Position and baked colour are indexed independently of the UV seams.
    # Three 10-bit dictionary indices per word, no numeric quantisation.
    tables=[sorted(set(col)) for col in vs.T]
    maps=[{v:i for i,v in enumerate(t)} for t in tables]
    print("dictionary sizes",list(map(len,tables)))
    assert all(len(t)<=1024 for t in tables)
    keys=[]
    for vertex in vs:
        vals=[maps[j][v] for j,v in enumerate(vertex)]
        keys.extend(vals[j]|vals[j+1]<<10|vals[j+2]<<20 for j in (0,3))
    lut=[];defines=''
    for axis,t in zip('XYZCUV',tables):
        defines+=f'#define INTRO_LUT_{axis} {len(lut)}u\n'
        lut.extend(t)
    if len(lut)%2:lut.append(0)
    refs=[];pool=[]
    for count,verts in templates:
        refs.append(len(pool))
        assert len(verts)<=255 and count<=255
        pool.extend([len(verts)|(count<<8),*verts])
    assert len(pool)<65536
    print('template words',len(pool),'lut',len(lut))
    data=bytearray(struct.pack('<6I',len(views),len(templates),12,len(vs),len(cells),peak))
    data+=views.astype('<i2').tobytes()+np.array(keys,'<u4').tobytes()+np.array(lut,'<i2').tobytes()
    data+=np.array(index,'<u4').tobytes()+np.array(refs+pool+recipe,'<u2').tobytes()
    data+=bytes(-len(data)%4)
    header=Path('prebuilt/intro60_sizes.h').read_text().splitlines()
    header[:2]=[f'#define INTRO_WORDS {len(data)//4}u',f'#define INTRO_BATCH_WORDS {peak+2}u']
    defines+=f'#define INTRO_LUT {len(lut)}u\n#define INTRO_POOL {len(pool)}u\n'
    print('geometry bytes',len(data))
    return src[:BASE-4]+struct.pack('<I',len(data)//4)+data,'\n'.join(header)+'\n'+defines

if __name__=='__main__':
    data,h=pack(Path('prebuilt/menu60.bin').read_bytes(),Path('build/disc/maps/Unreal.unr'))
    Path('prebuilt/menu61.bin').write_bytes(data)
    Path('prebuilt/intro61_sizes.h').write_text(h)

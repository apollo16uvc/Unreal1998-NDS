"""Rebake the flyby from the retail Unreal.unr BSP and its packed shadows."""
from pathlib import Path
from collections import defaultdict, Counter
import math
import numpy as np
from bake_lighting import unpack_model, shadow_sampler, sub, dot, attenuation
from intro62 import geometry, bake, matrices, table, pack_cells, BASE

def lighting(path, triangles, ids, visible):
    bsp,surfs,maps,bits,refs,actors=unpack_model(path,'Model118')
    assert len(bsp)==len(ids)
    visibility=shadow_sampler(bits)
    counts=Counter()
    used=set()
    static=set()
    # UE1 FGetHSV at V=255. LevelInfo3 uses default brightness 1.
    scale=1.4*.70/(.01+math.sqrt(1.4))
    def sample(index,p):
        flags,base,n,u,v,lm=surfs[index]
        if flags&0x400000:return np.ones(3)
        if lm<0:return np.full(3,.25)
        used.add(lm)
        off,x0,y0,w,h,du,dv,start=maps[lm]
        d=sub(p,base)
        x=max(0,min(w-1,(dot(d,u)-x0)/du))
        y=max(0,min(h-1,(dot(d,v)-y0)/dv))
        rgb=[0.,0.,0.]
        j=start
        while j>=0 and refs[j]:
            actor=refs[j]
            # DistanceLightning stays in the R64 animated pass.
            if actor in actors and actors[actor][0]:
                static.add(actor)
                _,_,_,loc,radius,color,fx=actors[actor]
                a=attenuation(fx,sub(loc,p),n,radius)
                if a:
                    mask=visibility(off+(j-start)*((w+7)//8)*h,w,h,x,y)
                    counts['visible' if mask==1 else 'shadow' if mask==0 else 'penumbra']+=1
                    for k in range(3):
                        rgb[k]+=min(.5,scale*a*mask*color[k])
            j+=1
        return np.array(rgb)
    for i in visible:
        assert bsp[i][0]==ids[i] and bsp[i][1]==triangles[i]
    print('maps in BSP',len(maps))
    result=vertex_colors(triangles,ids,visible,sample,lambda s,a:expose(a,surfs[s][0]))
    print('maps',len(used),'actors',len(static),'samples',counts)
    return result

def expose(linear,flags):
    # Fixed exposure for all views, reserving low levels for shadow detail.
    rgb=5+26*(1-np.exp(-2.7*linear))
    if flags&0x400000:rgb[:]=31
    return np.rint(rgb).astype(int)@[1,32,1024]

def vertex_colors(triangles,ids,visible,sample,convert):
    # Share samples within a BSP surface, including UV seams. Integrate
    # interior samples so a pool of light can survive a coarse DS quad.
    values=defaultdict(list)
    keys={}
    for i in visible:
        s=ids[i]
        t=np.array(triangles[i])
        mid=t.mean(0)
        centre=sample(s,mid)
        keys[i]=[]
        for p in t:
            key=(s,tuple(p))
            keys[i].append(key)
            values[key].append(.55*sample(s,p)+.30*sample(s,.65*p+.35*mid)+.15*centre)
    colors={}
    for key,terms in values.items():
        linear=np.mean(terms,axis=0)
        colors[key]=convert(key[0],linear)
    return {i:np.array([colors[k] for k in row]) for i,row in keys.items()}

def generate(per_frame):
    src=Path('prebuilt/menu60.bin').read_bytes()
    vs,cells=geometry(Path('build/disc'),per_frame,lighting)
    data,header=pack_cells(src,matrices(table(src)[0]),vs,cells)
    # Increase texture headroom before the DS modulates by vertex color.
    # Skip transparent entries and the shared title ramp.
    buf=bytearray(data)
    pal=np.frombuffer(buf,'<u2',768,BASE-4-1536)
    for i,c in enumerate(pal.tolist()):
        if i<=32 or not i%256:continue
        pal[i]=(c&32768)|sum(min(31,round(((c>>k)&31)*1.65))<<k for k in (0,5,10))
    sky=Path('prebuilt/menu63.bin').read_bytes()[Path('prebuilt/menu62.bin').stat().st_size:]
    assert len(sky)==53234
    Path('prebuilt/menu65.bin').write_bytes(buf+sky)
    Path('prebuilt/intro65_sizes.h').write_text(header)

if __name__=='__main__':generate(bake())

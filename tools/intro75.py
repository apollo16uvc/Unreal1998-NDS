"""Repack the castle flyby from the retail map, R62 visibility and R74 art."""
from pathlib import Path
import math, struct, csv
from collections import Counter, defaultdict
import numpy as np
from intro62 import Package, export, geometry, matrices, table, pack_cells, BASE, bake
from intro65 import vertex_colors, expose
from game_assets import property_reader
from bake_lighting import unpack_model, shadow_sampler, sub, dot, attenuation

art=Path('prebuilt')
root=Path('build/disc')
p=Package(root/'maps/Unreal.unr')
bsp,surfaces,maps,bits,refs,actors=unpack_model(p.path,'Model118')
visibility=shadow_sampler(bits)
linked=defaultdict(set)
lit=defaultdict(set)
peak=Counter()
changed=Counter()
slots={a:j for j,a in enumerate(actors,1)}

def quantize(parts,encode):
    # Ablate each light separately, after filtering and before encoding.
    # This catches lights lost to RGB555 rounding and saturated channels.
    total=parts.sum(0)
    value=encode(total)
    for a,j in slots.items():
        if (parts[j,0] or parts[j,1] or parts[j,2]) and encode(total-parts[j])!=value:
            changed[a]+=1
    return value

def castle_lighting(path,tri,ids,visible):
    def convert(s,parts):
        # Only the very edge of Light68 reaches the visible BSP. Keep
        # its brightest filtered samples by raising them one red step.
        tail=parts[slots[84]]
        if tail[0]>=.001:
            other=parts.sum(0)[0]-tail[0]
            slope=26*math.exp(-2.7*other)
            if slope>1:tail[0]=max(tail[0],-math.log1p(-1/slope)/2.7)
        return quantize(parts,lambda c:expose(c,surfaces[s][0]))
    return vertex_colors(tri,ids,visible,sample,convert)

scale=1.4*.70/(.01+math.sqrt(1.4))

def sample(index,pt):
    flags,base,n,u,v,lm=surfaces[index]
    parts=np.zeros((len(slots)+1,3))
    if flags&0x400000 or lm<0:
        parts[0]=1 if flags&0x400000 else .25
        return parts
    off,x0,y0,w,h,du,dv,start=maps[lm]
    d=sub(pt,base)
    x=max(0,min(w-1,(dot(d,u)-x0)/du))
    y=max(0,min(h-1,(dot(d,v)-y0)/dv))
    j=start
    while j>=0 and refs[j]:
        a=refs[j]
        if a in actors and actors[a][0]:
            linked[a].add(index)
            _,_,_,loc,radius,color,fx=actors[a]
            falloff=attenuation(fx,sub(loc,pt),n,radius)
            if falloff:
                mask=visibility(off+(j-start)*((w+7)//8)*h,w,h,x,y)
                light=np.minimum(.5,scale*falloff*mask*np.array(color))
                if light.max()>0:
                    lit[a].add(index)
                    peak[a]=max(peak[a],light.max())
                # Counter the lost chroma of the shared stone palette and
                # RGB5 shadow floor, only within the two red lamps' masks.
                if a in (26,27):
                    light*=[3.65,.88,.34]
                parts[slots[a]]+=light
        j+=1
    return parts

def refine(tri,ids,zones,keep,vis):
    # Subdivide large back-wall triangles and the two shallow alcoves.
    # Children use their parent's exact four-frame visibility windows.
    parents=[]
    tri,ids,zones,keep=map(list,(tri,ids,zones,keep))
    for j,i in enumerate(keep.copy()):
        if ids[i] not in (180,185,189) or not vis[:,j].any():continue
        t=np.array(tri[i])
        if t[:,0].min()>910 or t[:,0].max()<160:continue
        depth=2 if ids[i]==180 and t[:,0].min()<700 else 1
        pieces=[t]
        for level in range(depth):
            new=[]
            for q in pieces:
                a,b,c=q
                if np.linalg.norm(np.cross(b-a,c-a))<56000:
                    new.append(q)
                    continue
                x,y,z=(a+b)/2,(b+c)/2,(a+c)/2
                new.extend(map(np.array,((a,x,z),(x,b,y),(z,y,c),(x,y,z))))
            pieces=new
        tri[i]=pieces[0]
        for q in pieces[1:]:
            keep.append(len(tri))
            parents.append(j)
            tri.append(q);ids.append(ids[i]);zones.append(zones[i])
    print('additional gate triangles',len(parents))
    return tri,ids,zones,keep,np.column_stack((vis,vis[:,parents]))

def sky_colors():
    # Match the order of the high-detail sky mesh in intro63.py. Use
    # interior samples on broad sky polygons, including the panning deck.
    tri,ids,surf,_,_,zones,*_=export(p.path,raw_world='intro')
    rgb=[]
    for name in ['NghSky3','Ntskyt','cloud1a']:
        values=defaultdict(list)
        keys=[]
        for i,j in enumerate(ids):
            if 12 not in zones[i] or p.reference(surf[j][0])[-1:]!=[name]:continue
            t=np.array(tri[i])
            mid=t.mean(0)
            for pt in t:
                key=tuple(pt)
                keys.append(key)
                values[key].append(sum(sample(j,pt+(mid-pt)*f) for f in (0,.35,.7,1))/4)
        for key in keys:
            light=np.mean(values[key],axis=0)
            # Retain the stars and the existing cloud alpha. Narrow colour
            # range leaves room for storm flashes above the night horizon.
            def encode(c):
                tint=np.clip(np.rint([24,24,27]+c*36),0,31).astype(int)
                return int(tint@[1,32,1024])
            rgb.append(quantize(light,encode))
    assert len(rgb)==246
    (art/'sky75.h').write_text('\n'.join('    '+','.join(map(str,rgb[i:i+12]))+',' for i in range(0,len(rgb),12))+'\n')

def audit():
    out=Path('verification/menu75')
    out.mkdir(exist_ok=True,parents=True)
    stats=Counter()
    with (out/'lights.csv').open('w') as f:
        writer=csv.writer(f)
        writer.writerow(['export','name','zone','x','y','z','brightness','hue','saturation','radius','linked_surfaces','nonzero_surfaces','peak_linear','changed_RGB555_samples','DS treatment'])
        for i,(typ,_,_,loc,radius,*_) in actors.items():
            obj=p.exports[i-1]
            d=property_reader(obj,p.names)[0]
            zone=d['Region'][-1]
            stats[zone]+=1
            effects=[]
            if zone==11:effects.append('alternate low-detail sky')
            else:
                if typ:effects.append('castle bake' if zone==1 else 'sky bake')
                if d.get('bCorona')==b'\1':effects.append('corona')
                if d.get('VolumeRadius',b'\0')[0]:effects.append('fog')
                if d.get('bLensFlare')==b'\1' and d.get('bHidden')==b'\0':effects.append('flare')
            assert effects
            writer.writerow([i,obj['name'],zone,*map(round,loc),*[d.get('Light'+k,bytes([v]))[0] for k,v in zip(('Brightness','Hue','Saturation'),(64,0,255))],radius,len(linked[i]),len(lit[i]),round(peak[i],5),changed[i],' + '.join(effects)])
    assert stats=={1:27,11:6,12:6}
    enabled={a for a in actors if actors[a][0] and property_reader(p.exports[a-1],p.names)[0]['Region'][-1]!=11}
    print('active',len(enabled),'contributing after RGB555',len(changed),'lost',enabled-set(changed))

    assert len(enabled)==31 and set(changed)==enabled

def generate():
    src=(art/'menu60.bin').read_bytes()
    old=(art/'menu74.bin').read_bytes()
    vis=np.load('build/vis62.npy') if Path('build/vis62.npy').exists() else bake()
    vs,cells=geometry(root,vis,castle_lighting,refine)
    data,header=pack_cells(src,matrices(table(src)[0]),vs,cells)
    start=old.index(struct.pack('<II',62098,1558))
    end=start+4+62098*4
    offset=start+4+24+24*1558
    keys=np.frombuffer(old,'<u4',6895*2,offset).reshape(-1,2)
    lut=np.frombuffer(old,'<i2',4378,offset+6895*8)
    xyz=np.column_stack([lut[k+((keys[:,0]>>(10*j))&1023)] for j,k in enumerate((0,832,1371))])
    # Stripification can renumber all vertices. Reassociate torch flicker
    # by position, keeping dark and cool surfaces out of the dynamic pass.
    gain_start=end+53234+33*4096
    weights={}
    for pos,g in zip(xyz,old[gain_start:gain_start+6896]):
        if g:weights[tuple(pos)]=g
    gains=bytes(weights.get(tuple(v[:3]),0) if v[3]&31>v[3]>>10 else 0 for v in vs)
    gains+=bytes(-len(gains)%4)
    assert any(gains) and len(weights)>10
    (art/'menu75.bin').write_bytes(old[:start]+data[BASE-4:]+old[end:gain_start]+gains+old[gain_start+6896:])
    (art/'intro75_sizes.h').write_text(header+f'#define TORCH_GAIN_BYTES {len(gains)}u\n')
    sky_colors()
    audit()

if __name__=='__main__':generate()

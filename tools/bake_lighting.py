"""Bake Vortex2 BSP shadow masks into DS face colors and sparse light deltas."""
import argparse
from collections import Counter, defaultdict
import gzip
from functools import lru_cache
import hashlib
import math
from pathlib import Path
import struct
from game_assets import Package
from export_bsp import Reader, properties

def unpack_model(path, model='Model0'):
    package = Package(str(path))
    def kind(i):
        o = package.exports[i-1]
        return package.names[package.imports[-o['cls']-1][3]] if o['cls'] < 0 else ''
    def reader(i):
        r = Reader(package.exports[i-1]['data'])
        if package.names[r.index()] != 'None':
            raise ValueError('Unexpected database properties')
        return r
    obj = next(i for i,o in enumerate(package.exports,1) if o['name']==model and kind(i)=='Model')
    r = reader(obj)
    r.read(37)  # v61 model bounds
    refs = [r.index() for _ in range(6)]
    maps = []
    for _ in range(r.index()):
        off,x,y,z = r.unpack('i3f')
        u,v = r.index(),r.index()
        du,dv,li = r.unpack('ffi')
        maps.append((off,x,y,u,v,du,dv,li))
    bits = r.read(r.index())
    r.read(25*r.index())  # leaves
    r.read(4*r.index())
    for _ in range(r.index()):
        r.index(); r.index(); r.index(); r.read(8)
    lights = [r.index() for _ in range(r.index())]
    def database(k):
        r = reader(refs[k])
        return r,r.unpack('ii')[0]
    r,n = database(0)
    vectors = [r.unpack('3f') for _ in range(n)]
    r,n = database(1)
    points = [r.unpack('3f') for _ in range(n)]
    r,n = database(4)
    verts = [(r.index(),r.index()) for _ in range(n)]
    r,n = database(2)
    triangles = []
    for _ in range(n):
        r.read(25)
        pool,surf,*_ = [r.index() for _ in range(7)]
        count = r.unpack('3B')[2]
        r.read(8)
        poly = [points[verts[pool+j][0]] for j in range(count)]
        for j in range(1,count-1):
            triangles.append((surf,(poly[0],poly[j],poly[j+1])))
    r,n = database(3)
    surfaces = []
    for _ in range(n):
        r.index()
        flags, = r.unpack('I')
        base,normal,u,v,lm,brush = [r.index() for _ in range(6)]
        r.read(4); r.index()
        surfaces.append((flags,points[base],vectors[normal],vectors[u],vectors[v],lm))
    actors = {}
    for i,o in enumerate(package.exports,1):
        if kind(i) not in ('TriggerLight','Light'):
            continue
        props = properties(o,package.names)
        def byte(name,default):
            return props.get('Light'+name,bytes([default]))[0]
        typ = 3 if kind(i)=='TriggerLight' else byte('Type',1)
        h,s = byte('Hue',0),byte('Saturation',255)/255
        hue = ((1-h/85,h/85,0) if h<86 else (0,(170-h)/85,(h-85)/85)
               if h<171 else ((h-170)/85,0,(255-h)/84))
        rgb = tuple((s+(1-s)*c)*byte('Brightness',64)/255 for c in hue)
        actors[i] = (typ,byte('Period',32),byte('Phase',0),struct.unpack('<3f',props['Location']),
                     25*(byte('Radius',64)+1),rgb,byte('Effect',0))
    return triangles,surfaces,maps,bits,lights,actors

def match_world(data,triangles):
    n = struct.unpack_from('<I',data,12)[0]
    tables = {k:(o,n,s) for k,o,n,s in (struct.unpack_from('<4I',data,128+i*16) for i in range(n))}
    def rows(k,fmt):
        o,n,s = tables[k]
        assert s == struct.calcsize('<'+fmt)
        return struct.iter_unpack('<'+fmt,data[o:o+n*s])
    triggers = {a[9]:i for i,a in enumerate(rows(12,'4H3h3H16i')) if a[0]==17}
    fourth = {a[0]:a[1:4] for a in rows(23,'H5h')}
    coords = list(zip(*(p for surf,t in triangles for p in t)))
    center = [(min(a)+max(a))/2 for a in coords]
    scale = 6/max(max(a)-min(a) for a in coords)
    def vertex(p):
        return tuple(round((p[i]-center[i])*scale*4096*s) for i,s in ((0,1),(2,1),(1,-1)))
    def key(t):
        return min(t[i:]+t[:i] for i in range(3))
    lookup = defaultdict(list)
    for surf,t in triangles:
        lookup[key(tuple(map(vertex,t)))].append((surf,t))
    faces = []
    for i,(p,(flags,)) in enumerate(zip(rows(1,'9h'),rows(7,'B'))):
        a,b,c = p[:3],p[3:6],p[6:]
        parts = [lookup[key((a,b,c))].pop()]
        if flags & 16:
            d = fourth[i] if flags&32 else tuple(x-y+z for x,y,z in zip(a,b,c))
            parts.append(lookup[key((a,c,d))].pop())
        faces.append((flags,parts,(a,b,c,d) if flags&16 else (a,b,c)))
    if any(lookup.values()):
        raise ValueError('PC and DS triangle inventories differ')
    return triggers,faces

def sub(a,b):
    return a[0]-b[0],a[1]-b[1],a[2]-b[2]

def dot(a,b):
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]

def area(t):
    x,y,z = sub(t[1],t[0])
    u,v,w = sub(t[2],t[0])
    return max(.001,math.hypot(y*w-z*v,z*u-x*w,x*v-y*u))

def rgb555(rgb):
    return sum(min(31,round(c))<<(i*5) for i,c in enumerate(rgb))

def smooth_corners(faces, surfaces, samples, spatial):
    """Weld matching positions on the same side of a plane, across BSP cuts.

    The inputs are integrated light samples, so small sources between widely
    spaced corners still contribute. Angle weighting keeps extra triangles
    in a fan from multiplying a wall's contribution at the shared corner.
    """
    corners,incident,planes = [],defaultdict(list),defaultdict(set)
    edges = set()
    for i,(flags,parts,points) in enumerate(faces):
        pf,_,normal,_,_,lm = surfaces[parts[0][0]]
        if flags&2 or pf&0x00400000 or lm<0:
            corners.append([])
            continue
        plane = tuple(round(v*4096) for v in normal)
        keys = [(plane,p) for p in points]
        corners.append(keys)
        for j,key in enumerate(keys):
            p = key[1]
            a,b = sub(points[j-1],p),sub(points[(j+1)%len(points)],p)
            cosine = dot(a,b)/max(1,math.sqrt(dot(a,a)*dot(b,b)))
            angle = math.acos(max(-1,min(1,cosine)))
            incident[key].append((samples[i][j],max(.001,angle)))
            planes[plane].add(p)
            edges.add((plane,*sorted((p,points[j-1]))))

    # A short edge can end partway along a long one. Match the color that
    # the rasterizer interpolates there, including each animated channel.
    splits = {}
    bins = defaultdict(list)
    for plane,points in planes.items():
        for point in sorted(points):
            for axis in range(3):
                bins[plane,axis,point[axis]//64].append(point)
    for plane,p,q in sorted(edges):
        step = sub(q,p)
        length2 = dot(step,step)
        if length2<4:
            continue
        axis = max(range(3),key=lambda d:abs(step[d]))
        lo,hi = sorted((p[axis],q[axis]))
        candidates = (v for cell in range(lo//64,hi//64+1) for v in bins.get((plane,axis,cell),()))
        for v in candidates:
            if not lo<v[axis]<hi:
                continue
            d = sub(v,p)
            t = dot(d,step)/length2
            if 0<t<1 and dot(d,d)-t*t*length2<=1.1:
                key = (plane,v)
                if key not in splits or length2>splits[key][0]:
                    splits[key] = (length2,(plane,p),(plane,q),t)

    # Overlapping edges can contain each other's endpoints. Resolve the
    # longest first and discard only constraints that would form a cycle.
    accepted = {}
    def reaches(key,target):
        if key==target:
            return True
        if key not in accepted:
            return False
        _,p,q,_ = accepted[key]
        return reaches(p,target) or reaches(q,target)
    for key,split in sorted(splits.items(),key=lambda item:-item[1][0]):
        if not any(reaches(endpoint,key) for endpoint in split[1:3]):
            accepted[key] = split
    splits = accepted

    def mix(terms):
        value = defaultdict(lambda:[0.,0.,0.])
        for sample,weight in terms:
            for light,rgb in sample.items():
                for k in range(3):
                    value[light][k] += weight*rgb[k]
        return value

    values = {}
    def corner(key):
        if key not in values:
            if key in splits:
                _,p,q,t = splits[key]
                values[key] = mix(((corner(p),1-t),(corner(q),t)))
            else:
                total = sum(w for _,w in incident[key])
                # Assign the phase once per welded vertex. At BSP T junctions
                # interpolate the endpoints' channels, including their phases.
                values[key] = spatial(key[1],mix((sample,w/total) for sample,w in incident[key]))
        return values[key]

    for key in incident:
        corner(key)
    print(len(incident),'welded corners,',len(splits),'edge splits')
    return corners,values

def spatial_channels(triangles,actors,waves):
    """Use PC coordinates and the spatial_Rotor and spatial_FastWave equations.
    Negative keys represent phase bins, separate from positive export IDs.
    """
    axes=list(zip(*(p for surf,t in triangles for p in t)))
    center=[(min(a)+max(a))/2 for a in axes]
    scale=6/max(max(a)-min(a) for a in axes)
    # Recover original coordinates before quantizing the wave distance.
    points={tuple(round((p[i]-center[i])*scale*4096*s) for i,s in ((0,1),(2,1),(1,-1))):p
            for _,triangle in triangles for p in triangle}
    def split(pc,sample):
        for i in list(sample):
            if not i or actors[i][-1] not in (6,18):
                continue
            dx,dy,dz=sub(pc,actors[i][3])
            rgb=sample.pop(i)
            if i in waves:
                # The engine truncates distance before shifting by two.
                phase=(int(math.sqrt(dx*dx+dy*dy+dz*dz))>>2)&31
                slot=waves[i]+phase
                moving=1.
            else:
                slot=64+(round(6*math.atan2(dx,dy)*64/math.tau)&63)
                moving=min(1.,.0001*(dx*dx+dy*dy))
            for k,c in enumerate(rgb):
                sample[0][k]+=c*(1-moving)
                sample[-slot][k]+=c*moving
        return sample
    return points,split

def encode(faces,surfaces,samples,slots,defs,spatial,panel,grid):
    corners,values = smooth_corners(faces,surfaces,samples,spatial)
    tags,indices,stream = [],[],[]
    records,groups = {},{}
    counts = Counter()
    # A very faint animated light can disappear entirely in RGB555. Only
    # for sources with no representable peak, give the brightest welded
    # corner a single step and preserve the relative falloff elsewhere.
    peaks = defaultdict(float)
    for sample in values.values():
        for i,rgb in sample.items():
            if i>0:
                peaks[i] = max(peaks[i],max(rgb))
    faint = {i:peak for i,peak in peaks.items() if 0 < peak <= .5}
    def vertex(sample):
        base = rgb555(sample[0])
        refs = []
        for i in sorted(sample):
            if not i:
                continue
            rgb = sample[i]
            if i in faint:
                rgb = tuple(c/faint[i] for c in rgb)
            color = rgb555(rgb)
            if color:
                counts[i] += 1
                refs.extend((slots[i] if i>0 else -i,color))
        if not refs:
            return base
        refs[-2] |= 32768
        record = (base,*refs)
        if record not in records:
            records[record] = len(stream)
            stream.extend(record)
        return 32768|records[record]

    shared = {k:vertex(sample) for k,sample in values.items()}
    for keys,sample in zip(corners,samples):
        group = tuple(shared[k] for k in keys)
        # A static face can use the same corner stream as a moving light.
        # Constant faces, unlit signs and hidden geometry cost no extra RAM.
        if not group or (group[0]<32768 and len(set(group))==1):
            tags.append(group[0] if group else rgb555(sample[0][0]))
            continue
        if group not in groups:
            # A tag addresses a contiguous tuple of 3 or 4 words. Reuse
            # identical subsequences and shared tails to fit 15-bit offsets.
            start = len(indices)
            for overlap in range(len(group)-1,0,-1):
                if tuple(indices[-overlap:])==group[:overlap]:
                    start -= overlap
                    break
            before = len(indices)
            indices.extend(group[before-start:])
            for end in range(before+1,len(indices)+1):
                for size in (3,4):
                    if end>=size:
                        groups.setdefault(tuple(indices[end-size:end]),end-size)
        tags.append(32768|groups[group])
    # The last 81 entries describe a 9 by 9 grid on the fan deck.
    # The last row meets a second quad on the same PC surface. Match
    # its edge interpolation instead of resampling across that BSP cut.
    if panel==65535:
        indices.extend([0]*81)
    else:
        left,right=(values[corners[panel][j]] for j in (3,2))
        for x in range(9):
            grid.append({i:tuple(((8-x)*left.get(i,(0,0,0))[k]+x*right.get(i,(0,0,0))[k])/8
                             for k in range(3)) for i in left.keys()|right.keys()})
    indices.extend(vertex(field) for field in grid)
    used={i for i in counts if i>0}
    for i,slot in slots.items():
        phase=defs[slot*8+1]
        if defs[slot*8]==3 and phase and any(-j in counts for j in range(phase,phase+32)):
            used.add(i)
    print('Spatial channels',sum(i<0 for i in counts),'corner contributions',sum(v for i,v in counts.items() if i<0))
    if len(indices)>32768 or len(stream)>32768 or (panel!=65535 and set(slots)!=used):
        raise ValueError((len(indices),len(stream),set(slots)-used))
    print(sum(bool(t&32768) for t in tags),'interpolated primitives,',len(records),
          'light records,',len(indices),'corner words,',len(stream),'light words')
    header = struct.pack('<4sIHHI',b'LIT3',len(tags),len(slots),len(stream),len(indices))
    words = tags+indices+stream+[panel]
    return header+defs+struct.pack('<%dH'%len(words),*words)

# Vortex2 has no zone ambient overrides. Keep a little texture definition
# at zero direct light, independent of the surface orientation. PF_Unlit
# surfaces such as signs and light panels bypass the scene exposure.
SHADOW = 6
EXPOSURE = 44.0
KNEE = 16.0

def expose(ambient, static, animated):
    """Fixed linear response in shadows and midtones, soft highlight rolloff.

    Compute the maximum possible intensity once, so a flickering light never
    changes exposure on its neighbours. Scale RGB together to retain hue and
    split the result into the same additive terms the DS already consumes.
    """
    peak = max(static[k]+sum(d[k] for d in animated.values()) for k in range(3))
    gain = EXPOSURE
    signal = peak*gain
    # Reserve some headroom even on a merged face with a bright base.
    knee = min(KNEE, (31-ambient)*.8)
    if signal > knee:
        headroom = 31-ambient-knee
        excess = signal-knee
        gain = (knee + excess*headroom/(headroom+excess))/peak
    sample = {0:tuple(ambient+gain*c for c in static)}
    sample.update((i,tuple(gain*c for c in d)) for i,d in animated.items())
    return sample

def attenuation(effect,vec,normal,radius):
    # UnLight.cpp spatial_Cylinder uses the horizontal PC plane only.
    # This runs before conversion from PC Z-up to DS Y-up coordinates.
    if effect==17:
        return max(0.,1-(vec[0]**2+vec[1]**2)/(radius*radius))
    dist=max(.01,math.sqrt(dot(vec,vec)))
    t=dist/radius
    return 0. if t>=1 else abs(dot(vec,normal))/dist*(1-t)**2*(1+2*t)

def shadow_sampler(bits):
    # PC FilterWeight, normalized by 320. Clamp to this map's actual
    # dimensions so padding bits can never bleed into a neighbouring wall.
    @lru_cache(maxsize=131072)
    def filtered(off,nx,ny,x,y):
        stride=(nx+7)//8
        value=0
        for row,weights in ((max(0,y-1),(24,40,24)),(y,(40,64,40)),(min(ny-1,y+1),(24,40,24))):
            start=off+row*stride
            for col,w in zip((max(0,x-1),x,min(nx-1,x+1)),weights):
                if bits[start+(col>>3)] & (1<<(col&7)):
                    value+=w
        return value/320
    def visibility(off,nx,ny,x,y):
        a,b=int(x),int(y)
        def row(j):
            left=filtered(off,nx,ny,a,j)
            right=filtered(off,nx,ny,min(nx-1,a+1),j)
            return left+(x-a)*(right-left)
        lo=row(b)
        return lo+(y-b)*(row(min(ny-1,b+1))-lo)
    return visibility

def bake(pc,world):
    triangles,surfaces,maps,bits,lights,actors = unpack_model(pc)
    triggers,faces = match_world(world.read_bytes(),triangles)
    slots,defs = {},bytearray()
    waves={}
    for i,(typ,period,phase,*_) in actors.items():
        if actors[i][-1]==6:
            assert typ==3 and len(waves)<2
            waves[i]=128+32*len(waves)
        if typ==3:
            phase=waves.get(i,0)
        if typ == 1:
            continue
        assert typ in (2,3,4)
        slots[i] = len(slots)
        defs.extend(struct.pack('<BBHHH',typ,phase,i,triggers[i] if typ==3 else 65535,
                                round(32768*35/(60*max(period,1)))))
    visibility=shadow_sampler(bits)
    def sample(surf,p):
        pf,origin,normal,u,v,lm=surfaces[surf]
        off,px,py,nx,ny,du,dv,li=maps[lm]
        result=defaultdict(lambda:[0.]*3)
        if li<0:
            return result
        d=sub(p,origin)
        x=min(nx-1,max(0,(dot(d,u)-px)/du))
        y=min(ny-1,max(0,(dot(d,v)-py)/dv))
        j=li
        while lights[j]:
            i=lights[j]
            typ,_,_,pos,radius,rgb,effect=actors[i]
            gain=attenuation(effect,sub(pos,p),normal,radius)
            if gain:
                gain*=visibility(off+(j-li)*((nx+7)//8)*ny,nx,ny,x,y)
                if gain:
                    target=result[0 if typ==1 and effect!=18 else i]
                    for k in range(3):
                        target[k]+=gain*rgb[k]
            j+=1
        return result

    samples=[]
    outdoor=pc.stem.lower()=='nyleve'
    if outdoor:
        raw=world.read_bytes()
        offset=next(o for k,o,n,s in struct.iter_unpack('<4I',raw[128:128+16*struct.unpack_from('<I',raw,12)[0]]) if k==16)
    for flags,parts,points in faces:
        ambient=SHADOW
        if outdoor:
            zone=max(raw[offset+2*len(samples):offset+2*len(samples)+2])
            ambient+={1:3,15:2}.get(zone,0)
        pf,_,_,_,_,lm=surfaces[parts[0][0]]
        if flags&2 or pf&0x00400000 or lm<0:
            base=30 if pf&0x00400000 else 16 if lm<0 else SHADOW
            samples.append([{0:(base,)*3}])
            continue
        # Integrate each original PC triangle, keeping a quarter of the
        # centroid contribution at each corner to retain small light pools.
        # The two halves of a DS quad share corners 0 and 2.
        totals=[0.]*len(points)
        values=[defaultdict(lambda:[0.]*3) for _ in points]
        for (surf,t),indices in zip(parts,((0,1,2),(0,2,3))):
            weight=area(t)
            center=tuple(sum(a)/3 for a in zip(*t))
            middle=sample(surf,center)
            for index,q in zip(indices,t):
                near=tuple(.15*a+.85*b for a,b in zip(center,q))
                totals[index]+=weight
                for field,fraction in ((middle,.25),(sample(surf,near),.75)):
                    for light,rgb in field.items():
                        dst=values[index][light]
                        for k in range(3):
                            dst[k]+=rgb[k]*weight*fraction
        corners=[]
        for field,total in zip(values,totals):
            for rgb in field.values():
                for k in range(3):
                    rgb[k]/=total
            corners.append(expose(ambient,field.pop(0,(0,0,0)),field))
        samples.append(corners)
    if pc.stem.lower()=='nyleve':
        return encode(faces,surfaces,samples,slots,defs,lambda point,x:x,65535,[])
    points,split=spatial_channels(triangles,actors,waves)
    # The raised platform underneath both rotors has no interior vertices.
    # Match the original BSP surface, independent of DS primitive order.
    panel,= [j for j,(flags,parts,_) in enumerate(faces)
             if flags&16 and not flags&32 and area(parts[0][1])>100000 and all(s==2569 for s,t in parts)]
    a,b,_,d=(points[v] for v in faces[panel][2])
    grid=[]
    for y in range(8):
        for x in range(9):
            pc=tuple(a[k]+(x*(b[k]-a[k])+y*(d[k]-a[k]))/8 for k in range(3))
            field=sample(2569,pc)
            rgb=expose(SHADOW,field.pop(0,(0,0,0)),field)
            value=defaultdict(lambda:[0.,0.,0.],{k:list(c) for k,c in rgb.items()})
            grid.append(split(pc,value))
    return encode(faces,surfaces,samples,slots,defs,lambda p,v:split(points[p],v),panel,grid)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('map',type=Path)
    parser.add_argument('--world',type=Path,default=Path('build/nitrofs/maps/vortex.uds'))
    parser.add_argument('--out',type=Path,default=Path('prebuilt/vortex.lit.gz'))
    args = parser.parse_args()
    args.out.write_bytes(gzip.compress(hashlib.sha256(args.world.read_bytes()).digest()+bake(args.map,args.world),mtime=0))

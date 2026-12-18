"""Original UPolys mover brushes and eight location/rotation keys (UE200)."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import math
import struct
from export_bsp import Reader, property_reader, render_poly_flags

MODES={'TriggerOpenTimed':1,'TriggerControl':2,'TriggerToggle':3,'BumpOpenTimed':4,'StandOpenTimed':5}

def mover_assets(package,vertex,units):
    definitions=[];triangles=[]
    def cls(ref):
        if ref<=0:return ''
        obj=package.exports[ref-1];c=obj['cls']
        return package.names[package.imports[-c-1][3]] if c<0 else ''
    def vec(p,key,default=(0,0,0),fmt='3f'):return struct.unpack('<'+fmt,p[key]) if key in p else default
    def scalar(p,key,default):return struct.unpack('<f',p[key])[0] if key in p else default
    for export_index,obj in enumerate(package.exports,1):
        if cls(export_index)!='Mover':continue
        props,_=property_reader(obj,package.names)
        brush=Reader(props['Brush']).index()
        _,reader=property_reader(package.exports[brush-1],package.names);base=reader.at;refs=None
        for sphere in (16,12):
            reader.at=base;reader.read(25+sphere)
            candidate=[reader.index() for _ in range(6)]
            if all(cls(r)==c for r,c in zip(candidate,('Vectors','Vectors','BspNodes','BspSurfs','Verts','Polys'))):refs=candidate;break
        if refs is None:raise ValueError('Unresolved mover brush '+obj['name'])
        _,reader=property_reader(package.exports[refs[5]-1],package.names)
        count,capacity=reader.unpack('ii')
        if not 0<=count<=capacity<=100000:raise ValueError('Invalid mover polygon database')
        pivot=vec(props,'PrePivot')
        main=struct.unpack('<4fB',props.get('MainScale',struct.pack('<4fB',1,1,1,0,5)))
        post=struct.unpack('<4fB',props.get('PostScale',struct.pack('<4fB',1,1,1,0,5)))
        if main[3] or post[:4]!=(1,1,1,0):raise ValueError('Mover shear/postscale unsupported: '+obj['name'])
        first=len(triangles)
        for _ in range(count):
            n=reader.index()
            if not 3<=n<=64:raise ValueError('Invalid mover FPoly vertex count')
            origin,normal,u,v=[reader.unpack('3f') for _ in range(4)]
            points=[reader.unpack('3f') for _ in range(n)]
            flags,=reader.unpack('I');reader.index();texture=reader.index();reader.index();reader.index();reader.index();pan=reader.unpack('2h')
            local=[tuple(round((p[j]-pivot[j])*main[j]*units) for j in range(3)) for p in points]
            if any(abs(x)>32767 for p in local for x in p):raise ValueError('Mover local coordinates exceed int16')
            uv=[tuple(sum((p[j]-origin[j])*axis[j] for j in range(3))+pan[a] for a,axis in enumerate((u,v))) for p in points]
            for j in range(1,n-1):
                ids=(0,j,j+1)
                triangles.append(dict(points=[local[k] for k in ids],uv=[uv[k] for k in ids],texture=texture,flags=flags))
        basepos=vec(props,'BasePos',vec(props,'Location'))
        baserot=vec(props,'BaseRot',vec(props,'Rotation',fmt='3i'),fmt='3i')
        keys=[]
        for key in range(8):
            suffix='' if key==0 else f'[{key}]'
            pos=vec(props,'KeyPos'+suffix);rot=vec(props,'KeyRot'+suffix,fmt='3i')
            keys.append((*vertex(tuple(basepos[j]+pos[j] for j in range(3))),*(int((baserot[j]+rot[j])/2) for j in range(3))))
        mode_name=package.names[Reader(props['InitialState']).index()] if 'InitialState' in props else 'BumpOpenTimed'
        if mode_name not in MODES:raise ValueError('Unsupported mover state '+mode_name)
        flags=int(bool(props.get('MoverGlideType',b'\1')[0]))
        flags|=int(props.get('MoverEncroachType',b'\1')[0])<<1
        flags|=int(bool(props.get('bTriggerOnceOnly',b'\0')[0]))<<3
        flags|=int(props.get('KeyNum',b'\0')[0])<<8
        definitions.append(dict(export_index=export_index,first=first,count=len(triangles)-first,keys=keys,
                                num_keys=props.get('NumKeys',b'\2')[0],mode=MODES[mode_name],
                                move=max(0,round(scalar(props,'MoveTime',1)*60)),stay=max(0,round(scalar(props,'StayOpenTime',4)*60)),flags=flags))
    return definitions,triangles

def pack_movers(definitions,triangles,actors,material_refs,textures):
    actor_lookup={struct.unpack_from('<H',actors,i+18)[0]:i//84 for i in range(0,len(actors),84)}
    defs=[];mesh=[]
    for d in definitions:
        if not 2<=d['num_keys']<=8 or d['first']+d['count']>65535:raise ValueError('Mover key/triangle limits exceeded')
        values=[actor_lookup[d['export_index']],d['first'],d['count'],d['num_keys'],d['mode'],d['move'],d['stay'],d['flags']]
        defs.append(struct.pack('<8H',*values)+b''.join(struct.pack('<4h3i',*key[:3],0,*key[3:]) for key in d['keys']))
    for tri in triangles:
        flags=render_poly_flags(tri['flags'])
        material=material_refs.index((tri['texture'],bool(flags&4)));texture=textures[material]
        coords=[(u*TEXTURE_SIZE/texture['width'],v*TEXTURE_SIZE/texture['height']) for u,v in tri['uv']]
        origin=[math.floor(min(p[a] for p in coords)/TEXTURE_SIZE)*TEXTURE_SIZE for a in range(2)]
        uv=[round((p[a]-origin[a])*16) for p in coords for a in range(2)]
        wireflags=(1 if flags&0x100 else 0)|(2 if flags&1 else 0)|(4 if flags&2 else 0)|(8 if flags&4 else 0)|(64 if flags&0x08000000 else 0)
        mesh.append(struct.pack('<15hH2B',*(v for p in tri['points'] for v in p),*uv,32767,material,wireflags))
    return b''.join(defs),b''.join(mesh)

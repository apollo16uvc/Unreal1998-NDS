"""Convert retail UE200 maps to bounded DS runtime chunks and host fixtures.

Schema references: UModel, UDatabase, FBspNode, FVert, FPoly and actor tags.
Includes textures, static collision, zone portals, movers and actor metadata.
Native gameplay systems consume these files; this converter does not run a VM.
"""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import json
import math
import pathlib
import struct
import sys


def render_poly_flags(flags):
    # UnRender.cpp HandleMirrorWarp: with ShinySurfaces disabled, mirrored
    # Keep an opaque base texture for the mirror shader (and resource fallback).
    # PF_Mirrored is retained separately in runtime flag 64. Ordinary alpha
    # would expose the physical lower map instead of the reflected child view.
    if flags & 0x08000000:
        flags &= ~4
    return flags


class Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def read(self, n):
        if n < 0 or self.at + n > len(self.data):
            raise ValueError('Truncated package/object')
        b = self.data[self.at:self.at+n]
        self.at += n
        return b

    def unpack(self, fmt):
        return struct.unpack('<'+fmt, self.read(struct.calcsize('<'+fmt)))

    def index(self):
        b = self.read(1)[0]
        negative, more, value, shift = b & 128, b & 64, b & 63, 6
        for i in range(1, 5):
            if not more:
                break
            b = self.read(1)[0]
            if i == 4 and b & 224:
                raise ValueError('Invalid compact index')
            value |= (b & (31 if i == 4 else 127)) << shift
            more, shift = b & 128, shift + 7
        return -value if negative else value


def property_reader(obj, names, typed=False):
    """Read version-60/61 tagged properties without instantiating engine classes."""
    reader = Reader(obj['data'])
    if obj['flags'] & 0x02000000:
        node, state = reader.index(), reader.index()
        reader.read(12)  # ProbeMask (QWORD), LatentAction (INT).
        if node:
            reader.index()  # bytecode offset
    result = {}
    while True:
        name = names[reader.index()]
        if name == 'None':
            return result, reader
        info = reader.read(1)[0]
        kind, size_code = info & 15, (info >> 4) & 7
        structure=names[reader.index()] if kind==10 else None
        size = (1, 2, 4, 12, 16)[size_code] if size_code < 5 else reader.unpack(('B', 'H', 'I')[size_code-5])[0]
        array_index=0
        if info & 128 and kind != 3:  # BoolProperty stores its value in the tag.
            b = reader.read(1)[0]
            array_index=b if b<128 else ((b&127)<<8)|reader.read(1)[0] if b<192 else ((b&63)<<24)|int.from_bytes(reader.read(3),'big')
        key=name if not array_index else f'{name}[{array_index}]'
        raw=bytes([bool(info & 128)]) if kind == 3 else reader.read(size)
        result[key]=dict(kind=kind,structure=structure,index=array_index,raw=raw) if typed else raw



def properties(obj, names):
    return property_reader(obj, names)[0]

def make_bvh(triangles, colors):
    """Build a balanced AABB tree and spatially reorder the triangle stream."""
    nodes, ordered, ordered_colors, order = [], [], [], []

    def build(indices):
        points = [p for i in indices for p in triangles[i]]
        low = [min(p[a] for p in points) for a in range(3)]
        high = [max(p[a] for p in points) for a in range(3)]
        index = len(nodes)
        nodes.append(None)
        if len(indices) <= 12:
            first = len(ordered)
            ordered.extend(triangles[i] for i in indices)
            ordered_colors.extend(colors[i] for i in indices)
            order.extend(indices)
            nodes[index] = (low, high, first, len(indices), 0)
        else:
            axis = max(range(3), key=lambda a: high[a]-low[a])
            indices.sort(key=lambda i: sum(p[axis] for p in triangles[i]))
            mid = len(indices)//2
            left = build(indices[:mid])
            right = build(indices[mid:])
            nodes[index] = (low, high, left, 0, right)
        return index

    build(list(range(len(triangles))))
    return nodes, ordered, ordered_colors, order


def load_package(path):
    data = path.read_bytes()
    r = Reader(data)
    tag, version, flags, nc, no, ec, eo, ic, io, hc, ho = r.unpack('11I')
    if tag != 0x9E2A83C1 or version not in (60,61):
        raise ValueError('Only UE200 package versions 60/61 are supported')
    names = []
    r.at = no
    for _ in range(nc):
        name = bytearray()
        while True:
            b = r.read(1)[0]
            if not b:
                break
            name.append(b)
            if len(name) > 63:
                raise ValueError('Invalid name length')
        names.append(name.decode('latin1'))
        r.read(4)
    imports = []
    r.at = io
    for _ in range(ic):
        cp, cn = r.index(), r.index()
        package, = r.unpack('i')
        imports.append((cp, cn, package, r.index()))
    exports = []
    r.at = eo
    for _ in range(ec):
        cls, parent = r.index(), r.index()
        package, = r.unpack('i')
        name, = (r.index(),)
        objflags, = r.unpack('I')
        size = r.index()
        offset = r.index() if size else 0
        exports.append(dict(cls=cls, name=names[name], flags=objflags, package=package,
                            data=data[offset:offset+size]))

    return version, names, imports, exports


def export(path, asset_folder=None, output_dir='build', *, raw_world=False):
    output=pathlib.Path(output_dir)
    output.mkdir(parents=True,exist_ok=True)
    version, names, imports, exports = load_package(path)

    def object_reader(index):
        if not 1 <= index <= len(exports):
            raise ValueError('Expected a local object reference')
        obj = exports[index-1]
        if obj['flags'] & 0x02000000:
            raise ValueError('Stack-bearing objects are unsupported')
        reader = Reader(obj['data'])
        if names[reader.index()] != 'None':
            raise ValueError('Tagged properties on geometry object '+obj['name']+' are unsupported')
        return reader

    def database(index):
        reader = object_reader(index)
        count, capacity = reader.unpack('ii')
        if not 0 <= count <= capacity <= 1000000:
            raise ValueError('Invalid database size')
        return reader, count

    models = []
    def class_name(index):
        if not 1 <= index <= len(exports):
            return None
        cls = exports[index-1]['cls']
        return names[imports[-cls-1][3]] if cls < 0 else None

    for i, obj in enumerate(exports):
        cls = obj['cls']
        if cls >= 0 or names[imports[-cls-1][3]] != 'Model':
            continue
        model = object_reader(i+1)
        base = model.at
        refs = None
        # Source snapshot spheres serialize 16 bytes. The supplied retail
        # version-61 maps use 12. Verify all six referenced database classes
        # before accepting either layout, rather than guessing by offsets.
        for sphere_bytes in (16, 12):
            model.at = base
            model.read(25 + sphere_bytes)
            candidate = [model.index() for _ in range(6)]
            expected = ('Vectors', 'Vectors', 'BspNodes', 'BspSurfs', 'Verts', 'Polys')
            if all(class_name(ref) == cls for ref, cls in zip(candidate, expected)):
                refs = candidate
                break
        if refs is None:
            continue  # Null/unbuilt editor models have no renderable databases.
        points_reader, point_count = database(refs[1])
        points = [points_reader.unpack('3f') for _ in range(point_count)]
        verts_reader, vert_count = database(refs[4])
        verts = [(verts_reader.index(), verts_reader.index()) for _ in range(vert_count)]
        nodes_reader, node_count = database(refs[2])
        triangles, planes, triangle_surfaces,triangle_zones,plane_zones,collision_indices = [], [], [], [], [], []
        for _ in range(node_count):
            normal = nodes_reader.unpack('4f')
            nodes_reader.read(8)  # ZoneMask
            node_flags = nodes_reader.read(1)[0]
            pool, surf, back, front, plane, collision, bounds = [nodes_reader.index() for _ in range(7)]
            zone0, zone1, count = nodes_reader.unpack('3B')
            plane_zones.append((zone0,zone1))
            nodes_reader.read(8)  # two INT leaf indices
            planes.append((normal, back, front, bool(count and not node_flags & 0x21)))
            collision_indices.append(collision)
            if pool < 0 or pool + count > len(verts):
                raise ValueError('Invalid BSP vertex pool range')
            polygon = []
            for j in range(count):
                index = verts[pool+j][0]
                if not 0 <= index < len(points):
                    raise ValueError('Invalid BSP point index')
                polygon.append(points[index])
            for j in range(1, count-1):
                triangles.append((polygon[0], polygon[j], polygon[j+1]))
                triangle_surfaces.append(surf)
                triangle_zones.append((zone0,zone1))
        zone_count=nodes_reader.index()
        if not 0<=zone_count<=64:raise ValueError('Invalid BSP zone count')
        if triangles:
            root_outside, linked = struct.unpack('<ii', obj['data'][-8:])
            if root_outside not in (0, 1):
                raise ValueError('Invalid model RootOutside field')
            from collision_hulls import read_leaf_hulls
            hull_data=read_leaf_hulls(model)
            models.append((len(triangles), obj['name'], triangles, planes, root_outside, refs, points, triangle_surfaces,triangle_zones,plane_zones,zone_count,collision_indices,hull_data))
    if not models:
        raise ValueError('No nonempty static BSP model found')
    _, model_name, triangles, planes, root_outside, refs, points, triangle_surfaces,triangle_zones,plane_zones,zone_count,collision_indices,hull_data = max(models, key=lambda x:x[0])
    if len(triangles) > 65535 or len(planes) > 32767:
        raise ValueError('Geometry exceeds compact scene index limits')
    xyz = [p for tri in triangles for p in tri]
    if not all(math.isfinite(v) for p in xyz for v in p):
        raise ValueError('Non-finite geometry')
    low = [min(p[i] for p in xyz) for i in range(3)]
    high = [max(p[i] for p in xyz) for i in range(3)]
    center = [(a+b)/2 for a,b in zip(low, high)]
    extent = max(b-a for a,b in zip(low, high))
    if extent <= 0:
        raise ValueError('Degenerate model bounds')
    scale = 6 / extent
    def vertex(p):
        # UE Z-up to DS Y-up; normalized within v16 range.
        a = [(p[i]-center[i])*scale for i in range(3)]
        return (round(a[0]*4096), round(a[2]*4096), round(-a[1]*4096))
    converted = [tuple(vertex(p) for p in tri) for tri in triangles]
    colors = []
    for tri in triangles:
        a = [tri[1][i]-tri[0][i] for i in range(3)]
        b = [tri[2][i]-tri[0][i] for i in range(3)]
        n = (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
        length = math.sqrt(sum(v*v for v in n)) or 1
        light = .45 + .40*abs(n[2])/length + .15*abs(n[0])/length
        rgb = [round(c*light) for c in (21, 24, 27)]
        colors.append(rgb[0] | rgb[1]<<5 | rgb[2]<<10)
    bvh, converted, colors, order = make_bvh(converted, colors)
    vector_reader, vector_count = database(refs[0])
    vectors = [vector_reader.unpack('3f') for _ in range(vector_count)]
    surface_reader, surface_count = database(refs[3])
    surfaces = []
    for _ in range(surface_count):
        texture_ref = surface_reader.index()
        poly_flags, = surface_reader.unpack('I')
        base, normal, tex_u, tex_v, lightmap, brush_poly = [surface_reader.index() for _ in range(6)]
        pan_u, pan_v = surface_reader.unpack('hh')
        actor = surface_reader.index()
        surfaces.append((texture_ref,poly_flags,base,tex_u,tex_v,pan_u,pan_v,normal))
    if raw_world=='intro':
        return triangles, triangle_surfaces, surfaces, points, vectors, triangle_zones, zone_count, planes, plane_zones
    if raw_world:
        return triangles, triangle_surfaces, surfaces, points, vectors
    from game_assets import AssetLibrary, Package, write_textures
    source_package = Package(path)
    library = AssetLibrary(asset_folder) if asset_folder else None
    from mover_assets import mover_assets,pack_movers
    mover_defs,mover_triangles=mover_assets(source_package,vertex,scale*4096)
    vortex=pathlib.Path(path).stem.lower()=='vortex2'
    masked_refs=set()
    if library:
        for ref in {s[0] for s in surfaces}|{t['texture'] for t in mover_triangles}:
            if not ref:continue
            parts=source_package.reference(ref)
            owner=source_package if ref>0 else library.package(parts[0])
            index=ref if ref>0 else owner.find(parts[1:],'Texture')
            if properties(owner.exports[index-1],owner.names).get('bMasked')==bytes([1]):masked_refs.add(ref)
        surfaces=[(ref,flags|(2 if ref in masked_refs else 0),*rest) for ref,flags,*rest in surfaces]
        for t in mover_triangles:
            if t['texture'] in masked_refs:t['flags']|=2
    material_refs = list(dict.fromkeys([(surfaces[s][0],bool(render_poly_flags(surfaces[s][1])&4)) for s in triangle_surfaces]+[(t['texture'],bool(render_poly_flags(t['flags'])&4)) for t in mover_triangles]))
    textures, material_names, fallback_names = [], [], []
    for ref,alpha in material_refs:
        reference = source_package.reference(ref)
        material_names.append('.'.join(reference))
        texture = dict(width=256,height=256,pixels=bytes([1])*TEXTURE_TEXELS,palette=[0,16912]+[0]*254)
        if library and ref:
            try:
                texture = source_package.texture(ref,animate=vortex) if ref>0 else library.texture(reference,animate=vortex)
            except (ValueError, KeyError) as error:
                fallback_names.append(dict(texture='.'.join(reference),reason=str(error)))
        texture['alpha']=alpha
        if alpha:
            from ds_texture import translucent_set
            encoded,palette=translucent_set([texture|dict(pixels=frame) for frame in texture.get('animation_pixels',[texture['pixels']])]);texture=texture|dict(pixels=encoded[0],palette=palette+[0]*248)
            if 'animation_pixels' in texture:texture['animation_pixels']=encoded
        textures.append(texture)
    uv, materials, face_flags, faces, pan_speeds = [], [], [], [], []
    for original_index in order:
        tri = triangles[original_index]
        ref, flags, base, tex_u, tex_v, pan_u, pan_v, surface_normal = surfaces[triangle_surfaces[original_index]]
        flags = render_poly_flags(flags)
        material = material_refs.index((ref,bool(flags&4)))
        texture = textures[material]
        coords = []
        for point in tri:
            offset = [point[a]-points[base][a] for a in range(3)]
            coords.append(((sum(offset[a]*vectors[tex_u][a] for a in range(3))+pan_u)*TEXTURE_SIZE/texture['width'],
                           (sum(offset[a]*vectors[tex_v][a] for a in range(3))+pan_v)*TEXTURE_SIZE/texture['height']))
        origin = [math.floor(min(p[a] for p in coords)/TEXTURE_SIZE)*TEXTURE_SIZE for a in range(2)]
        values = [round((p[a]-origin[a])*16) for p in coords for a in range(2)]
        if any(not -32768<=v<=32767 for v in values):
            raise ValueError('Texture coordinate exceeds DS t16 range')
        uv.append(values)
        pan_speeds.append(round(35*TEXTURE_SIZE*16/texture['height']) if flags&0x400 else 0)
        materials.append(material)
        face_flags.append((1 if flags&0x100 else 0)|(2 if flags&1 else 0)|(4 if flags&2 else 0)|(8 if flags&4 else 0)|(64 if flags&0x08000000 else 0))
        # Only opaque upward world surfaces use floor detail. Moving doors/lifts
        # retain full resolution even if they share the same source material.
        authored_normal=vectors[surface_normal]
        if authored_normal[2]>.7*math.sqrt(sum(v*v for v in authored_normal)) and not (flags&4):
            face_flags[-1]|=128
        a = [tri[1][k]-tri[0][k] for k in range(3)]
        b = [tri[2][k]-tri[0][k] for k in range(3)]
        normal = [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
        length = math.sqrt(sum(v*v for v in normal)) or 1
        normal = [v/length for v in normal]
        distance = (sum(normal[k]*(tri[0][k]-center[k]) for k in range(3)))*scale*4096
        faces.append((round(normal[0]*16384),round(normal[2]*16384),round(-normal[1]*16384),round(distance)))
    collision = []
    for (nx, ny, nz, w), back, front, csg in planes:
        if any(child < -1 or child >= len(planes) for child in (back, front)):
            raise ValueError('Invalid BSP child reference')
        distance = round((w - nx*center[0]-ny*center[1]-nz*center[2])*scale*4096)
        values = [round(nx*16384), round(nz*16384), round(-ny*16384), distance]
        if any(not -32768 <= v <= 32767 for v in values):
            raise ValueError('Collision plane exceeds fixed-point range')
        collision.append((*values, back, front, int(csg)))
    starts = []
    for i, obj in enumerate(exports):
        if class_name(i+1) == 'PlayerStart':
            props = properties(obj, names)
            location = struct.unpack('<3f', props.get('Location', bytes(12)))
            pitch, yaw, roll = struct.unpack('<3i', props.get('Rotation', bytes(12)))
            single_player = props.get('bSinglePlayerStart', b'\x01') != b'\x00'
            starts.append((vertex(location), (8192-yaw//2) & 32767, pitch//2, single_player, obj['name']))
    if not starts:
        starts = [(vertex(center), 0, 0, False, 'model center')]
    # Camera position includes the original player's approximate eye offset.
    spawn, yaw, pitch, single_player, spawn_name = max(starts, key=lambda start: start[3])
    spawn = (spawn[0], spawn[1]+round(24*scale*4096), spawn[2])
    out = output/'bsp_data.h'
    out.parent.mkdir(exist_ok=True)
    out.write_text('/* Generated Unreal geometry; do not commit. */\n#include "scene.h"\n'
                   'static const short bsp_triangles[][9] = {\n' +
                   '\n'.join('{'+','.join(str(v) for p in tri for v in p)+'},' for tri in converted) + '\n};\n' +
                   'static const unsigned short bsp_colors[] = {\n'+','.join(map(str, colors))+'\n};\n'+
                   'static const SceneBounds bsp_bounds[] = {\n'+
                   '\n'.join('{{'+','.join(str(min(p[a] for p in tri)) for a in range(3))+'},{'+
                             ','.join(str(max(p[a] for p in tri)) for a in range(3))+'}},' for tri in converted)+'\n};\n'+
                   'static const short bsp_uv[][6] = {\n'+
                   '\n'.join('{'+','.join(map(str,p))+'},' for p in uv)+'\n};\n'+
                   'static const unsigned char bsp_materials[] = {\n'+','.join(map(str,materials))+'\n};\n'+
                   'static const unsigned char bsp_face_flags[] = {\n'+','.join(map(str,face_flags))+'\n};\n'+
                   'static const SceneFace bsp_faces[] = {\n'+
                   '\n'.join('{{'+','.join(map(str,p[:3]))+'},'+str(p[3])+'},' for p in faces)+'\n};\n'+
                   'static const SceneTree bsp_tree[] = {\n'+
                   '\n'.join('{{'+','.join(map(str, lo))+'},{'+','.join(map(str, hi))+'},'+
                             f'{first},{count},{right}'+'},' for lo,hi,first,count,right in bvh)+'\n};\n'+
                   'static const ScenePlane bsp_planes[] = {\n'+
                   '\n'.join('{{'+','.join(map(str, p[:3]))+'},'+','.join(map(str, p[3:]))+'},' for p in collision)+'\n};\n'+
                   'static const Scene bsp_scene = {\n'+
                   f'.triangles=bsp_triangles,.colors=bsp_colors,.tree=bsp_tree,.planes=bsp_planes,\n'+
                   '.uv=bsp_uv,.materials=bsp_materials,.flags=bsp_face_flags,.faces=bsp_faces,.bounds=bsp_bounds,\n'+
                   f'.triangle_count={len(triangles)},.tree_count={len(bvh)},.plane_count={len(planes)},\n'+
                   '.spawn={'+','.join(map(str,spawn))+'},'+f'.yaw={yaw},.pitch={pitch},\n'+
                   f'.root_outside={root_outside},.step={max(1,round(3*scale*4096))},'+
                   f'.radius={max(1,round(12*scale*4096))},.near_clip={max(1,round(4*scale*4096))},'+
                   f'.far_clip={round(1200*scale*4096)},.view_scale={round(extent/768*4096)}'+'\n};\n')
    report = dict(package=path.name, version=version, model=model_name,
                  triangles=len(triangles), bounds=[low, high],
                  collision_planes=len(planes), spatial_nodes=len(bvh),
                  player_starts=len(starts), spawn=spawn, spawn_actor=spawn_name,
                  materials=len(materials) and len(material_refs), material_names=material_names,
                  texture_fallbacks=fallback_names,material_alpha=[bool(t.get("alpha")) for t in textures],
                  mirror_fallback='Opaque original base in production; flag 64 retains authored mirror metadata',
                  mirror_surfaces=sum(bool(s[1]&0x08000000) for s in surfaces),
                  mirror_triangles=sum(bool(surfaces[s][1]&0x08000000) for s in triangle_surfaces),
                  mirror_materials=sorted({material_refs.index((surfaces[s][0],False)) for s in triangle_surfaces if surfaces[s][1]&0x08000000}),
                  viewer='Native campaign data: BSP/box collision, textures, actors, movers, zone portals; shared 1500 world/mover triangle budget')
    # A zero-copy runtime map: fixed-size little-endian chunks, aligned to 4.
    chunks=[]
    def chunk(identifier,rows,fmt):
        rows=list(rows)
        raw=b''.join(struct.pack('<'+fmt,*row) for row in rows)
        chunks.append((identifier,len(rows),struct.calcsize('<'+fmt),raw))
    chunk(1,([v for p in tri for v in p] for tri in converted),'9h')
    chunk(2,((v,) for v in colors),'H')
    chunk(3,((*lo,*hi,first,count,right) for lo,hi,first,count,right in bvh),'6h3H')
    chunk(4,collision,'6hBx')
    chunk(5,uv,'6h')
    chunk(6,((v,) for v in materials),'B')
    chunk(24,((i,v) for i,v in enumerate(pan_speeds) if v),'Hh')
    chunk(7,((v,) for v in face_flags),'B')
    chunk(8,faces,'4h')
    chunk(9,((*[min(p[a] for p in tri) for a in range(3)],*[max(p[a] for p in tri) for a in range(3)]) for tri in converted),'6h')
    if library:
        chunks.append((10,len(textures),TEXTURE_TEXELS,b''.join(t['pixels'] for t in textures)))
        chunk(11,(t['palette'] for t in textures),'256H')
    from campaign_actors import pack_actors
    actor_data,actor_strings,actor_counts=pack_actors(source_package,vertex,scale*4096)
    chunks.append((12,len(actor_data)//84,84,actor_data))
    chunks.append((13,len(actor_strings),1,actor_strings))
    mover_data,mover_mesh=pack_movers(mover_defs,mover_triangles,actor_data,material_refs,textures)
    chunks.append((14,len(mover_defs),176,mover_data))
    chunks.append((15,len(mover_triangles),34,mover_mesh))
    sorted_zones=[triangle_zones[i] for i in order]
    chunk(16,sorted_zones,'2B');chunk(17,plane_zones,'2B')
    zone_masks=[0]*len(bvh)
    for i in range(len(bvh)-1,-1,-1):
        _,_,first,count,right=bvh[i]
        if count:
            for zones in sorted_zones[first:first+count]:
                for zone in zones:
                    if zone>=64:raise ValueError('BSP zone exceeds 64-bit mask')
                    zone_masks[i]|=1<<zone
        else:zone_masks[i]=zone_masks[first]|zone_masks[right]
    chunk(18,((mask,) for mask in zone_masks),'Q')
    portals=[]
    for i,tri in enumerate(triangles):
        flags=surfaces[triangle_surfaces[i]][1];a,b=triangle_zones[i]
        if flags&0x04000000 and flags&0x47 and a and b and a!=b:
            portals.append((*[v for p in tri for v in vertex(p)],a,b))
    chunk(19,portals,'9h2B')
    from collision_hulls import collision_hulls
    hulls,hull_planes,hull_mapping=collision_hulls(planes,collision_indices,hull_data,vertex,center,scale)
    chunk(20,hulls,'I2H6h');chunk(21,hull_planes,'3h2xi');chunk(22,((v,) for v in hull_mapping),'H')
    words=[0]*32
    words[:21]=[0x4d534455,1,0,len(chunks),len(triangles),len(bvh),len(planes),len(textures),version,
                round(scale*4096*65536),*spawn,yaw,pitch,root_outside,max(1,round(3*scale*4096)),
                max(1,round(12*scale*4096)),max(1,round(4*scale*4096)),round(1200*scale*4096),round(extent/768*4096)]
    words[30]=TEXTURE_SIZE
    words[31]=sum(bool(v) for v in pan_speeds)
    words[21]=len(actor_data)//84;words[22]=len(actor_strings)
    words[23]=len(mover_defs);words[24]=len(mover_triangles)
    words[25]=zone_count;words[26]=len(portals);words[27]=len(hulls);words[28]=len(hull_planes)
    payload=bytearray(128+len(chunks)*16)
    for i,(identifier,count,stride,raw) in enumerate(chunks):
        while len(payload)%8:payload.append(0)
        struct.pack_into('<4I',payload,128+i*16,identifier,len(payload),count,stride)
        payload.extend(raw)
    words[2]=len(payload)
    struct.pack_into('<32I',payload,0,*(v&0xffffffff for v in words))
    (output/(path.stem+'.uds')).write_bytes(payload)
    report['runtime_bytes']=len(payload)
    report['unit_scale_q16']=words[9]
    report['packed_actor_counts']=actor_counts
    report['movers']=len(mover_defs);report['mover_triangles']=len(mover_triangles)
    report['zones']=zone_count;report['portal_triangles']=len(portals)
    report['collision_hulls']=len(hulls);report['hull_planes']=len(hull_planes)
    animations=[(i,t) for i,t in enumerate(textures) if 'animation_pixels' in t]
    (output/'animation.bin').write_bytes(b''.join(frame for _,t in animations for frame in t['animation_pixels'][1:]))
    report['procedural_animations']=[dict(material=i,frames=len(t['animation_pixels']),rate=t['animation_rate'],mode=t['procedural_mode']) for i,t in animations]
    (output/'bsp_report.json').write_text(json.dumps(report, indent=2)+'\n')
    if library:
        write_textures(output/'textures.h',textures)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    try:
        import argparse
        parser=argparse.ArgumentParser()
        parser.add_argument('map',type=pathlib.Path)
        parser.add_argument('packages',nargs='?')
        parser.add_argument('--out',default='build')
        arguments=parser.parse_args()
        export(arguments.map,arguments.packages,arguments.out)
    except (ValueError, IndexError, struct.error) as error:
        raise SystemExit(str(error))

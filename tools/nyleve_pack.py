"""Pack only NyLeve's pose streams, skins and geometry for the resident map."""
import struct, gzip, hashlib
from pathlib import Path
from triangle_strips import runs

def animation(cls, mesh, fallback):
    clips={
        'LesserBrute':('breath2','walk','stillfire','dead1','pistolwhip'),
        'Tentacle':('waver','move1','shoot','dead1','smack'),
        'Nali':('levitate','walk','cringe','dead'),
        'Manta':('fly','fly','sting','death'),
        'bird1':('flight',),
        'HorseFly':('flying',),
        'BiterFish':('swim1','bite'),
        'NaliRabbit':('eat','jump')
    }
    if cls not in clips:return fallback
    frames=[]
    for name in clips[cls]:
        seq=mesh['sequences'][name]
        frames.extend(seq['start']+round(i*(seq['frames']-1)/7) for i in range(8))
    return frames

def pack(geometries, meshes, instances, textures, actors):
    geometry = bytearray()
    ranges = []
    for g in geometries.values():
        groups = {}
        for tri, uv, mat, flags in zip(g['triangles'],g['uv'],g['materials'],g['flags']):
            groups.setdefault((mat<<4)|flags,[]).append(tuple(
                (v, uv[2*k]+256*uv[2*k+1]) for k,v in enumerate(tri)))
        start = len(geometry)
        vertices = 0
        for key, group in groups.items():
            for strip, path in runs(group):
                geometry.extend(struct.pack('<Hh',key,len(path) if strip else -len(path)))
                vertices += len(path)
                for v, uv in path:
                    geometry.extend(struct.pack('<HH',v,uv))
        ranges.append((start,(len(geometry)-start)//2,len(g['triangles']),vertices))

    descriptors, poses, offsets = bytearray(), bytearray(), {}
    for actor, idx in instances:
        mesh = meshes[idx]
        points = b''.join(struct.pack('<3h',*p) for p in mesh['positions'])
        if points not in offsets:
            offsets[points] = len(poses)
            poses.extend(points)
        start, words, faces, count = ranges[mesh['geometry']]
        descriptors.extend(struct.pack('<II8H',start,offsets[points],actor,actors[actor][0],
            words,faces,count,mesh['vertices'],mesh['frames'],mesh['radius']))
    from ny64 import tile
    # Reserve palette index zero only on skins used by masked faces.
    masked = {mat for g in geometries.values()
              for mat,flag in zip(g['materials'],g['flags']) if flag & 4}
    skins = b''.join(tile(t, i in masked) for i,t in enumerate(textures))
    world = Path('build/nitrofs/maps/nyleve.uds').read_bytes()
    blob = skins+descriptors+geometry+poses
    from nyleve_backfaces import bake
    bake(blob,len(textures),len(instances),len(geometry))
    Path('prebuilt/nyleve.models.gz').write_bytes(gzip.compress(hashlib.sha256(world).digest()+blob,mtime=0))
    Path('prebuilt/nyleve_models.h').write_text(
        f'enum {{ NY_COUNT={len(instances)}, NY_SKINS={len(textures)}, NY_COMMANDS={len(geometry)}, NY_POSES={len(poses)} }};\n')
    print(len(instances),len(textures),len(geometry),len(poses))

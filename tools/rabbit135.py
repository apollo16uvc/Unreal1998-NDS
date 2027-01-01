"""Pack the complete PC NaliRabbit pose stream, call and CowBody1 fragment."""
from pathlib import Path
import math
import struct
import sys
from PIL import Image
from combat127 import poses
from mesh_assets import point
from prepare_sfx import convert
from triangle_strips import runs


def fragment(models):
    mesh=(models/'g_cow2_d.3d').read_bytes()
    anim=(models/'g_cow2_a.3d').read_bytes()
    faces,count=struct.unpack_from('<HH',mesh)
    # The single-frame archive has a stale stride. Validate against the topology.
    assert struct.unpack_from('<H',anim)[0]==1 and len(anim)==4+4*count
    positions=[]
    for packed, in struct.iter_unpack('<I',anim[4:]):
        x,y,z=point(packed)
        positions.append(tuple(round(v*241038/65536) for v in (-.06*y,.12*z,-.06*x)))
    radius=math.ceil(max(math.hypot(*p) for p in positions))
    triangles=[]
    for t in struct.iter_unpack('<3H2B6B2B',mesh[48:48+16*faces]):
        assert max(t[:3])<count
        triangles.append(tuple((t[k],2*t[5+2*k],2*t[6+2*k]) for k in range(3)))
    words=[]
    vertices=0
    for strip,path in runs(triangles):
        words.extend([0,len(path) if strip else 65536-len(path)])
        vertices+=len(path)
        for v in path:
            words.extend(v)
    skin=Image.open(models/'NC_1.PCX').convert('RGB').resize((32,32),Image.Resampling.LANCZOS).quantize(16)
    pal=skin.getpalette()[:48]
    pixels=skin.tobytes()
    data=bytes(a+16*b for a,b in zip(pixels[::2],pixels[1::2]))
    for r,g,b in zip(pal[::3],pal[1::3],pal[2::3]):
        data+=struct.pack('<H',(r>>3)|((g>>3)<<5)|((b>>3)<<10))
    assert len(data)==544
    return '\n'.join([
        '/* Generated from CreatureChunks.CowBody1 by tools/rabbit135.py */',
        'static const unsigned char rabbit_skin[] __attribute__((aligned(4)))={',
        *['    '+','.join(map(str,data[i:i+20]))+',' for i in range(0,len(data),20)],
        '};',
        'static const short rabbit_pos[][3]={'+','.join('{%d,%d,%d}'%p for p in positions)+'};',
        'static const uint16_t rabbit_cmd[]={',
        *['    '+','.join(map(str,words[i:i+18]))+',' for i in range(0,len(words),18)],
        '};',
        f'static const PropMesh rabbit_chunk={{.vertices={count},.polygons={faces},.frames=1,.radius={radius},.positions=rabbit_pos}};',
        f'static const CharacterStream rabbit_stream={{rabbit_cmd,{len(words)},{vertices}}};',''])


def build(src):
    out=Path('prebuilt/rabbit135')
    out.mkdir(exist_ok=True)
    def pack(clips,full):
        return b''.join(poses(src,'nroo',(0,160,0),.1,clips,'NaliRabbit',(0,32768,-16384),full))
    base=Path('build/nitrofs/maps/nyleve.models').read_bytes()
    if pack(['Eat','Jump'],False) not in base:
        raise ValueError('NaliRabbit poses do not match the resident NyLeve mesh')
    data=pack(['All'],True)
    assert len(data)==98*35*6
    (out/'poses.bin').write_bytes(data)
    (out/'rabbit_call.wav').write_bytes(convert((src/'Sounds/Bunny/call1bn.wav').read_bytes()))
    assert convert((src/'Sounds/Gibs/gibP6.wav').read_bytes())==Path('build/sfx8/actor_092.wav').read_bytes()
    (out/'chunk.h').write_text(fragment(src/'Models'))


if __name__=='__main__':
    build(Path(sys.argv[1]))

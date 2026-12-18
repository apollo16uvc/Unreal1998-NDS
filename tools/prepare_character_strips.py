"""Generate packed DS model runs without modifying the visibility input."""
from collections import Counter
import hashlib
from itertools import groupby
from pathlib import Path
import re
from triangle_strips import rotations, runs

root = Path('build')
raw = (root/'vortex_props.h').read_bytes()
# Geometry IDs are shared across skin/pose instances. Fail closed if a new
# export changes their meaning. See verification/vortex44/actors.c.
if hashlib.sha256(raw).hexdigest() != '868897832bf15278304237974615f2d3558a157436ae4b2e3836a3bd1d97ca6c':
    raise ValueError('Recheck character IDs against the new Vortex export')
source = raw.decode()
groups = {0:'Dispersion',1:'Flare',2:'Health',3:'Clip',4:'Kevlar',5:'Bandages',
          6:'Translator',7:'Book',8:'Leg',11:'Fan',12:'Heart',16:'Wire',17:'Stomach',
          19:'Liver',20:'Arm',22:'Book',24:'Thigh',9:'MaleBody',10:'MaleBodyThree',13:'FemaleTorso',14:'MaleBodyTwo',
          15:'MaleBodyTwo/Chair',18:'FemaleBody',21:'FemaleBody',23:'MaleBody',25:'Skaarj'}

def numbers(name):
    body = source.split(name+'[',1)[1].split('=',1)[1].split(';',1)[0]
    return list(map(int,re.findall(r'-?\d+',body)))

def convert(g):
    prefix = f'prop_g{g}_'
    idx, uv, mat, flags = [numbers(prefix+n) for n in ('triangles','uv','materials','flags')]
    return encode(idx,uv,mat,flags,True)

def encode(idx,uv,mat,flags,compact):
    assert len(idx)==len(mat)*3 and len(uv)==len(idx)*2 and len(flags)==len(mat)
    words = []
    cost = strips = singles = 0
    for (tex,mode),indices in groupby(range(len(mat)),lambda i:(mat[i],flags[i])):
        faces = [tuple((idx[k],uv[2*k],uv[2*k+1]) for k in range(i*3,i*3+3)) for i in indices]
        # Preserve the order of blended surfaces. Never join across UV,
        # material, alpha-test or lighting boundaries.
        batches = [(False,[v for t in faces for v in t])] if mode&8 else runs(faces)
        check = []
        for strip,path in batches:
            cost += len(path)
            words.extend((tex*16+mode,len(path) if strip else -len(path)))
            for index,u,v in path:
                if compact:
                    assert 0<=u<=255 and 0<=v<=255
                    words.extend((index,u+(v<<8)))
                else:
                    # Dynamic models already carry signed DS texture coordinates.
                    words.extend((index,u,v))
            if strip:
                strips += 1
                for j in range(len(path)-2):
                    a,b,c = path[j:j+3]
                    check.append((b,a,c) if j%2 else (a,b,c))
            else:
                singles += len(path)//3
                check.extend(zip(*[iter(path)]*3))
        assert Counter(min(rotations(t)) for t in check)==Counter(min(rotations(t)) for t in faces)
    print(len(mat),len(idx),cost,strips,singles)
    return cost,words

def wide_streams():
    # Keep partially transparent glass, blood and flare glow faces in order.
    result = []
    entries = []
    for i in range(19):
        power = i==18
        prefix = 'disp_power_' if power else f'debris_{i}_'
        text = (root/('dispersion_assets.h' if power else 'vortex_debris.h')).read_text()
        def field(name):
            body = text.split(prefix+name+'[',1)[1].split('=',1)[1].split(';',1)[0]
            return list(map(int,re.findall(r'-?\d+',body)))
        mat = field('material')
        flags = [8 if ((power and not m) or (not power and (1<=i<=11 or i==13 or m))) else 0 for m in mat]
        print(i,'Power' if power else 'Debris',end=' ')
        cost,words = encode(field('triangles' if power else 'tri'),field('uv'),mat,flags,False)
        result.append(f'static const unsigned short dynamic_{i}[]={{')
        for j in range(0,len(words),16):
            result.append(','.join(str(v&65535) for v in words[j:j+16])+',')
        result.append('};')
        entries.append(f'{{dynamic_{i},{len(words)},{cost}}}')
    result.append('static const CharacterStream debris_streams[]={'+','.join(entries[:-1])+'};')
    result.append('static const CharacterStream power_stream='+entries[-1]+';')
    return result

bindings = source.index('static const PropMesh prop_meshes')
head,tail = source[:bindings],source[bindings:]
ids = [int(g) for g in re.findall(r'prop_g(\d+)_triangles',tail.split('};',1)[0])]
assert set(ids)==set(groups) and len(ids)==60 and all(numbers('prop_full_detail'))
extra = ['typedef struct {const unsigned short *data; unsigned short words,vertices;} CharacterStream;']
costs = {}
for g in groups:
    print(g,groups[g],end=" ")
    cost,words = convert(g)
    costs[g] = cost
    # The original geometry is now unreferenced and drops out at link time.
    tail = re.sub(rf'prop_g{g}_(triangles|uv|materials|flags)\b','0',tail)
    extra.append(f'static const unsigned short character_{g}[]={{')
    for j in range(0,len(words),16):
        extra.append(','.join(str(v&65535) for v in words[j:j+16])+',')
    extra.append('};')
extra.append('static const CharacterStream character_streams[]={')
for g in ids:
    extra.append(f'{{character_{g},sizeof(character_{g})/2,{costs[g]}}},' if g in groups else '{0},')
extra.append('};')
extra.extend(wide_streams())
# Drop obsolete pointers from the dynamic mesh descriptors, keeping poses.
debris = (root/'vortex_debris.h').read_text()
start = debris.index('static const PropMesh debris_meshes')
extra.extend(['#ifdef HAVE_DEBRIS',debris[:start],
              re.sub(r'debris_\d+_(tri|uv|material)\b','0',debris[start:]),'#endif'])
(root/'character_strips.h').write_text(head+tail+'\n'+'\n'.join(extra)+'\n')

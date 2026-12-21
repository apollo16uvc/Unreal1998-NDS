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

# These retail character groups are tied to the export digest checked above.
# Only opaque, consistently paired interior triangles may be rejected.
characters={9,10,13,14,15,18,21,23,25}
# Interior faces exposed through mesh openings, even when every cutout
# is fully transparent. Store original vertex triples, independent of strip
# order. See verification/vortex52/coverage.c and exceptions.py.
exposed={
    14: {(177, 178, 179)},
    18: {(222, 223, 228), (235, 240, 241), (225, 241, 242), (234, 235, 240), (234, 239, 240), (235, 236, 241), (223, 239, 240), (222, 227, 228), (224, 225, 241)},
    21: {(235, 240, 241), (225, 241, 242), (234, 235, 240), (235, 236, 241)},
    25: {(121, 130, 133), (132, 139, 140), (132, 140, 163), (64, 119, 120), (121, 122, 141), (128, 134, 135), (128, 130, 134), (117, 118, 119), (125, 132, 141), (126, 128, 129), (119, 121, 130), (132, 133, 141), (132, 135, 163), (67, 118, 122), (118, 121, 122), (124, 125, 132), (107, 108, 116), (132, 134, 135), (116, 117, 118), (137, 138, 163), (137, 139, 140), (149, 212, 213), (130, 133, 134), (120, 126, 129), (137, 140, 163), (64, 117, 119), (67, 116, 118), (118, 119, 121), (135, 138, 163), (119, 120, 130), (65, 108, 117), (120, 129, 130), (121, 133, 141), (108, 116, 117)},
}
run_counts=[]
def backface_mask(g,words):
    prefix=f'prop_g{g}_'
    idx=numbers(prefix+'triangles')
    flags=numbers(prefix+'flags')
    triangles=list(zip(*[iter(idx)]*3))
    def edges(t):return [(a,b) for a,b,_ in rotations(t)]
    # The sole opaque two-sided Skaarjw triangle is a degenerate sentinel.
    opaque=[t for t,f in zip(triangles,flags) if not f and len(set(t))==3]
    counts=Counter(e for t in opaque for e in edges(t))
    rim={a for e,n in counts.items() if n!=1 or counts[e[::-1]]!=1 for a in e}
    protected=exposed.get(g,set())
    assert protected.issubset({tuple(sorted(t)) for t in opaque})
    safe={min(rotations(t)) for t in opaque
          if not rim.intersection(t) and tuple(sorted(t)) not in protected}
    result=[]
    at=commands=0
    while at<len(words):
        commands+=1
        key,count=words[at:at+2]
        at+=2
        verts=words[at:at+2*abs(count):2]
        at+=2*abs(count)
        if count<0:
            result.extend([0]*(-count//3))
            continue
        assert count<256
        for j in range(count-2):
            a,b,c=verts[j:j+3]
            t=(b,a,c) if j%2 else (a,b,c)
            result.append(int(not (key&15) and min(rotations(t)) in safe))
    run_counts.append(commands)
    assert len(result)==len(flags)
    return [sum(bit<<n for n,bit in enumerate(result[k:k+8])) for k in range(0,len(result),8)]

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
    if g in characters:
        mask=backface_mask(g,words)
        extra.append(f'static const unsigned char backface_{g}[]={{'+','.join(map(str,mask))+'};')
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
extra.append('static const unsigned char *const backface_masks[]={'+
             ','.join(f'backface_{g}' if g in characters else '0' for g in ids)+'};')
extra.append(f'#define CHARACTER_MAX_RUNS {max(run_counts)}')
extra.extend(wide_streams())
# Drop obsolete pointers from the dynamic mesh descriptors, keeping poses.
debris = (root/'vortex_debris.h').read_text()
start = debris.index('static const PropMesh debris_meshes')
extra.extend(['#ifdef HAVE_DEBRIS',debris[:start],
              re.sub(r'debris_\d+_(tri|uv|material)\b','0',debris[start:]),'#endif'])
(root/'character_strips.h').write_text(head+tail+'\n'+'\n'.join(extra)+'\n')

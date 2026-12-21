"""Repack the R59 camera-cell data into indexed DS textures and strip commands."""
from collections import defaultdict, Counter
from pathlib import Path
import struct

def palettes(src):
    # Entry zero is transparent. Keep all 32 opaque logo intensities, even black.
    images=list(struct.iter_unpack('<1024H',src[:27*2048]))
    banks=[[0]+[0x8000|(i<<5) for i in range(32)]]
    slots=[None]*len(images)
    for i in sorted(range(len(images)),key=lambda i:-len(set(images[i]))):
        needed=set(images[i])
        choices=[(len(needed-set(p)),k) for k,p in enumerate(banks) if len(needed.union(p))<=256]
        if not choices:banks.append([0])
        k=min(choices)[1] if choices else len(banks)-1
        banks[k]+=sorted(needed-set(banks[k]))
        slots[i]=k
    indexed=bytearray()
    for image,k in zip(images,slots):
        lookup={c:i for i,c in enumerate(banks[k])}
        indexed.extend(lookup[c] for c in image)
    for p in banks:
        indexed+=struct.pack('<256H',*(p+[0]*(256-len(p))))
    return indexed,slots,len(banks)

def stripify(ids,faces,quad):
    # Match exact vertex IDs, which include texture coordinates and baked RGB.
    # Rotate quads by half turns only to retain the original diagonal.
    edge=defaultdict(list)
    starts={}
    for i in ids:
        f=faces[i][:(4 if quad else 3)]
        starts[i]=[]
        for r in ((0,2) if quad else (0,1,2)):
            q=f[r:]+f[:r]
            code=(r<<12)|i
            starts[i].append((code,q))
            edge[q[:2]].append((code,q))
    remaining=set(ids)
    assert len(remaining)==len(ids)
    def chain(item):
        code,q=item
        used={code&4095}
        result=[code]
        while True:
            tail=(q[3],q[2]) if quad else ((q[2],q[1]) if len(result)%2 else (q[0],q[2]))
            nxt=next((x for x in edge[tail] if (x[0]&4095) in remaining and (x[0]&4095) not in used),None)
            if nxt is None:return result
            code,q=nxt
            used.add(code&4095)
            result.append(code)
    # Start with longest paths, then batch the unpaired faces together.
    runs=[]
    for path in sorted((chain(item) for i in ids for item in starts[i]),key=len,reverse=True):
        if len(path)<2:break
        if not all((c&4095) in remaining for c in path):continue
        remaining.difference_update(c&4095 for c in path)
        runs.append([path[0]|0x8000]+[c|0x4000 for c in path[1:]])
    loose=[i for i in ids if i in remaining]
    if loose:runs.append(loose)
    return runs

def convert(src):
    art,slots,banks=palettes(src)
    frames,n,span,nv,groups,_=struct.unpack_from('<6I',src,214728)
    assert n<=4096 and banks<=16
    start=214752+frames*20+nv*12
    faces=list(struct.iter_unpack('<4H',src[start:start+n*8]))
    end=start+n*8
    offsets=struct.unpack_from('<%dI'%groups,src,end)
    stream=[v[0] for v in struct.iter_unpack('<H',src[end+groups*4:])]
    hist=[Counter(),Counter()]
    output=[];new=[];peak=0;total=0;peak_vertices=0
    cache={}
    for i in offsets:
        new.append(len(output))
        cost=vertices=0
        while stream[i]:
            fmt,count=stream[i:i+2];i+=2
            tex=fmt&31;quad=(fmt>>8)&1
            ids=tuple(stream[i:i+count]);i+=count
            key=quad,ids
            if key not in cache:cache[key]=stripify(ids,faces,quad)
            runs=cache[key]
            output.extend([fmt|(slots[tex]<<9),count])
            cost+=3 # texture and palette
            for run in runs:
                if run[0]&0x8000:
                    hist[quad][len(run)]+=1
                    size=2+(1+quad)*len(run)
                else:size=(3+quad)*len(run)
                cost+=3+size*5 # begin, mode, end and vertex commands
                vertices+=size
                output.extend(run)
        output.append(0)
        peak=max(peak,cost);total+=vertices;peak_vertices=max(peak_vertices,vertices)
    print('shared banks',banks,'texture bytes',len(art)-512*banks,'palette bytes',512*banks)
    print('triangle and quad strip lengths',hist)
    print('vertices',total,'peak',peak_vertices,'peak words',peak)
    data=bytearray(struct.pack('<6I',frames,n,span,nv,groups,peak))
    data+=src[214752:end]+struct.pack('<%dI'%groups,*new)+struct.pack('<%dH'%len(output),*output)
    data+=bytes(-len(data)%4)
    header=f'''#define INTRO_WORDS {len(data)//4}u
#define INTRO_BATCH_WORDS {peak+2}u
#define INTRO_TEXTURE_BYTES {len(slots)*1024}u
#define INTRO_PALETTE_BYTES {banks*512}u
'''
    return src[98304:214724]+art+struct.pack('<I',len(data)//4)+data,header

if __name__=='__main__':
    data,header=convert(Path('prebuilt/menu59.bin').read_bytes())
    Path('prebuilt/menu60.bin').write_bytes(data)
    Path('prebuilt/intro60_sizes.h').write_text(header)

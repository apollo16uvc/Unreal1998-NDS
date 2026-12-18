"""Audit agreement of the serialized animation weights at DS BSP corners."""
import argparse
from collections import defaultdict
from pathlib import Path
import struct
import gzip
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from bake_lighting import match_world,unpack_model

def audit(faces,surfaces,data,include_static=False):
    if data.startswith(b'LIT1'):
        _,n,count,words = struct.unpack_from('<4sIHH',data)
        offset,indices = 12,0
    else:
        magic,n,count,words,indices = struct.unpack_from('<4sIHHI',data)
        assert magic in (b'LIT2',b'LIT3')
        offset = 16
    assert n==len(faces)
    arr = struct.unpack_from('<%dH'%(n+indices+words),data,offset+count*8)
    def weights(tag):
        if tag<32768:
            return ()
        j=n+indices+(tag&32767)+1
        pairs=[]
        while True:
            slot,delta=arr[j:j+2]
            pairs.append((slot&32767,delta))
            if slot&32768:
                return tuple(sorted(pairs))
            j+=2
    by_corner=defaultdict(list)
    for i,(flags,parts,points) in enumerate(faces):
        pf,_,normal,_,_,lm=surfaces[parts[0][0]]
        if flags&2 or pf&0x00400000 or lm<0:
            continue
        plane=tuple(round(x*4096) for x in normal)
        for v,p in enumerate(points):
            tag=arr[i]
            if indices and tag&32768:
                tag=arr[n+(tag&32767)+v]
            value=weights(tag)
            if include_static:
                base=arr[n+indices+(tag&32767)] if tag&32768 else tag
                value=(base,value)
            by_corner[plane,p].append(value)
    shared=[group for group in by_corner.values() if len(group)>1 and any(group)]
    failed=sum(len(set(group))>1 for group in shared)
    print(data[:4].decode(),len(shared),'shared corners,',failed,'disagreements')
    return len(shared),failed

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('map',type=Path)
    args=parser.parse_args()
    tri,surfaces,*_=unpack_model(args.map)
    _,faces=match_world(Path('build/nitrofs/maps/vortex.uds').read_bytes(),tri)
    old=Path('history/14/prebuilt/vortex.lit.gz')
    if old.exists():
        audit(faces,surfaces,gzip.decompress(old.read_bytes())[32:])
    n,failed=audit(faces,surfaces,Path('build/nitrofs/maps/vortex.lit').read_bytes())
    assert n and not failed
    n,failed=audit(faces,surfaces,Path('build/nitrofs/maps/vortex.lit').read_bytes(),True)
    assert n and not failed

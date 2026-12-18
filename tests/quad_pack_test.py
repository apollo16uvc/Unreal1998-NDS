"""Lossless quad conversion and deliberate non-merge boundaries."""
import pathlib,struct,sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from pack_world_quads import compact,pair
tri=[(0,0,0,0,0),(10,0,0,10,0),(10,10,0,10,10)]
other=[tri[0],tri[2],(0,10,0,0,10)]
q=pair(tri,other);assert q and all(q[3][k]==q[0][k]-q[1][k]+q[2][k] for k in range(5))
assert pair(tri,[other[0],other[1],(0,10,1,0,10)]) is None
assert pair(tri,list(reversed(other))) is None

def fixture(material=False,zone=False,skew=False,pan=False):
    chunks=[]
    def put(k,fmt,rows):chunks.append((k,struct.calcsize('<'+fmt),[struct.pack('<'+fmt,*r) for r in rows]))
    second=other if not skew else [other[0],other[1],(-2,10,0,0,10)]
    put(1,'9h',[[v for p in t for v in p[:3]] for t in (tri,second)])
    put(2,'H',[(123,),(123,)])
    put(3,'6h3H',[(0,0,0,10,10,0,0,2,0)])
    put(5,'6h',[[v for p in t for v in p[3:]] for t in (tri,other)])
    put(6,'B',[(0,),(int(material),)]);put(7,'B',[(0,),(0,)])
    put(8,'4h',[(0,0,16384,0)]*2);put(9,'6h',[(0,0,0,10,10,0)]*2)
    put(24,'h',[(0,),(70 if pan else 0,)])
    put(16,'2B',[(1,1),(2,2) if zone else (1,1)]);put(18,'Q',[(6 if zone else 2,)])
    raw=bytearray(128+len(chunks)*16)
    for i,(k,stride,rows) in enumerate(chunks):
        while len(raw)%(8 if k==18 else 4):raw.append(0)
        struct.pack_into('<4I',raw,128+i*16,k,len(raw),len(rows),stride);raw.extend(b''.join(rows))
    words=[0]*32;words[:6]=[0x4d534455,1,len(raw),len(chunks),2,1];struct.pack_into('<32I',raw,0,*words)
    return raw

packed,report=compact(fixture());assert report['quad_primitives']==1 and report['render_primitives']==1
assert struct.unpack_from('<I',packed,4)[0]==2
assert compact(fixture(material=True))[1]['quad_primitives']==0
assert compact(fixture(zone=True))[1]['quad_primitives']==0
assert compact(fixture(pan=True))[1]['quad_primitives']==0
packed,report=compact(fixture(skew=True));assert report['quad_primitives']==1 and report['stored_fourths']==1
print('PASS: oriented triangle/UV preservation, exact planar quads, winding/material/zone boundaries')

"""Losslessly pair adjacent coplanar world triangles into convex DS quads.

DS quads use the original shared diagonal. Material, flags, face, zone pair
and per-vertex UVs must match. Convexity and exact integer coplanarity are
required. The complete oriented textured-triangle multiset is checked.
"""
import collections,json,pathlib,struct,sys

def pair(a,b):
    shared=set(a)&set(b)
    if len(shared)!=2:return None
    edges={}
    for tri in (a,b):
        for i in range(3):
            x,y=tri[i],tri[(i+1)%3]
            if (y,x) in edges:del edges[y,x]
            else:edges[x,y]=1
    if len(edges)!=4:return None
    start=min(shared);out=[start]
    for _ in range(3):
        following=[y for x,y in edges if x==out[-1]]
        if len(following)!=1:return None
        out.append(following[0])
    if len(set(out))!=4 or (out[-1],start) not in edges or out[2] not in shared:return None
    def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
    def sub(a,b):return tuple(a[i]-b[i] for i in range(3))
    def dot(a,b):return sum(x*y for x,y in zip(a,b))
    normal=cross(sub(out[1],out[0]),sub(out[2],out[0]))
    if not any(normal) or dot(normal,sub(out[3],out[0])):return None
    for i in range(4):
        if dot(normal,cross(sub(out[(i+1)%4],out[i]),sub(out[(i+2)%4],out[(i+1)%4])))<=0:return None
    return out

def compact(raw):
    raw=bytes(raw)
    words=list(struct.unpack_from('<32I',raw));assert words[1]==1
    chunks={}
    for i in range(words[3]):
        kind,offset,count,stride=struct.unpack_from('<4I',raw,128+i*16)
        chunks[kind]=(count,stride,[raw[offset+j*stride:offset+(j+1)*stride] for j in range(count)])
    n=words[4];vertices=[]
    for i in range(n):
        p=struct.unpack('<9h',chunks[1][2][i]);uv=struct.unpack('<6h',chunks[5][2][i])
        vertices.append([tuple(p[j*3:j*3+3]+uv[j*2:j*2+2]) for j in range(3)])
    pan={}
    if 24 in chunks:
        count,stride,rows=chunks[24]
        if stride==4:pan=dict(struct.unpack('<Hh',row) for row in rows)
        else:pan={i:struct.unpack('<h',row)[0] for i,row in enumerate(rows) if struct.unpack('<h',row)[0]}
    def key(i):return tuple(chunks[k][2][i] for k in (2,6,7,8,16) if k in chunks)+(struct.pack('<h',pan.get(i,0)),)
    replacements={};consumed=set();edges=collections.defaultdict(list)
    for i,tri in enumerate(vertices):
        for at in range(3):edges[key(i),tuple(sorted((tri[at],tri[(at+1)%3])))].append(i)
    for i,tri in enumerate(vertices):
        if i in consumed:continue
        candidates=set(j for at in range(3) for j in edges[key(i),tuple(sorted((tri[at],tri[(at+1)%3])))] if j>i and j not in consumed)
        for j in sorted(candidates):
            q=pair(tri,vertices[j])
            if q is not None:
                replacements[i]=q;consumed.add(j);break
    heads=[i for i in range(n) if i not in consumed]
    boxes={i:([min(v[j] for v in replacements.get(i,vertices[i])) for j in range(3)],[max(v[j] for v in replacements.get(i,vertices[i])) for j in range(3)]) for i in heads}
    tree=[];order=[]
    def build(indices):
        index=len(tree);tree.append(None)
        low=[min(boxes[i][0][j] for i in indices) for j in range(3)];high=[max(boxes[i][1][j] for i in indices) for j in range(3)]
        if len(indices)<=12:first=len(order);order.extend(indices);tree[index]=(*low,*high,first,len(indices),0)
        else:
            axis=max(range(3),key=lambda j:high[j]-low[j]);indices.sort(key=lambda i:boxes[i][0][axis]+boxes[i][1][axis]);middle=len(indices)//2
            left=build(indices[:middle]);right=build(indices[middle:]);tree[index]=(*low,*high,left,0,right)
        return index
    build(heads);heads=order
    def canonical(v):return min(tuple(v[i:]+v[:i]) for i in range(3))
    before=collections.Counter((key(i),canonical(vertices[i])) for i in range(n));after=collections.Counter()
    for i in heads:
        q=replacements.get(i,vertices[i]);after[key(i),canonical(q[:3])]+=1
        if len(q)==4:after[key(i),canonical([q[0],q[2],q[3]])]+=1
    assert before==after,'Pairing changed oriented triangles or UVs'
    for k in (1,2,5,6,7,8,9,16):
        if k in chunks:
            count,stride,rows=chunks[k];chunks[k]=(len(heads),stride,[rows[i] for i in heads])
    extra=[]
    for at,i in enumerate(heads):
        q=replacements.get(i,vertices[i])
        chunks[1][2][at]=struct.pack('<9h',*(x for v in q[:3] for x in v[:3]))
        chunks[5][2][at]=struct.pack('<6h',*(x for v in q[:3] for x in v[3:]))
        chunks[9][2][at]=struct.pack('<6h',*(min(v[j] for v in q) for j in range(3)),*(max(v[j] for v in q) for j in range(3)))
        if len(q)==4:
            flags=chunks[7][2][at][0]|16
            if not all(q[3][k]==q[0][k]-q[1][k]+q[2][k] for k in range(5)):
                flags|=32;extra.append(struct.pack('<H5h',at,*q[3]))
            chunks[7][2][at]=bytes([flags])
    chunks[23]=(len(extra),12,extra)
    if 24 in chunks:
        rows=[struct.pack('<Hh',j,pan[i]) for j,i in enumerate(heads) if i in pan]
        chunks[24]=(len(rows),4,rows);words[31]=len(rows)
    chunks[3]=(len(tree),18,[struct.pack('<6h3H',*node) for node in tree])
    if 18 in chunks:
        masks=[0]*len(tree)
        for i in range(len(tree)-1,-1,-1):
            first,count,right=tree[i][6:]
            if count:
                for zones in chunks[16][2][first:first+count]:
                    for zone in zones:masks[i]|=1<<zone
            else:masks[i]=masks[first]|masks[right]
        chunks[18]=(len(tree),8,[struct.pack('<Q',v) for v in masks])
    words[1]=2;words[3]=len(chunks);words[4]=len(heads);words[5]=len(tree);words[29]=len(extra)
    payload=bytearray(128+len(chunks)*16)
    for at,(kind,(count,stride,rows)) in enumerate(chunks.items()):
        while len(payload)%(8 if kind==18 else 4):payload.append(0)
        struct.pack_into('<4I',payload,128+at*16,kind,len(payload),count,stride);payload.extend(b''.join(rows))
    words[2]=len(payload);struct.pack_into('<32I',payload,0,*words)
    return payload,dict(source_triangles=n,render_primitives=len(heads),quad_primitives=len(replacements),stored_fourths=len(extra),map_bytes_saved=len(raw)-len(payload))

if __name__=='__main__':
    path=pathlib.Path(sys.argv[1]);packed,report=compact(path.read_bytes());path.write_bytes(packed)
    print(json.dumps(report))
    report_path=path.parent/'bsp_report.json'
    if report_path.exists():
        old=json.loads(report_path.read_text());old.update(report);old['viewer']='Lossless mixed triangle/quad native campaign; equipped-viewmodel polygon and vertex reservations';report_path.write_text(json.dumps(old,indent=2)+'\n')

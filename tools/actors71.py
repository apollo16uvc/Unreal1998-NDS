"""Pack the original intro actor meshes and a deterministic DS flight timeline."""
from pathlib import Path
import math,struct,sys
import numpy as np
from game_assets import Package,AssetLibrary,Reader,property_reader
from mesh_assets import mesh,point,rotate
from mover_assets import mover_assets
from intro61 import ds,BASE
root=Path('build/disc')
p=Package(root/'maps/Unreal.unr')
q=Package(sys.argv[1])
lib=AssetLibrary(root/'packages')
src=Path('prebuilt/menu67.bin').read_bytes()
cams=np.frombuffer(src,'<i2',1558*12,BASE+24).reshape(-1,4,3).astype(float)
import ctypes,subprocess
from export_bsp import export
from intro61 import table
tri,ids,surf,*_=export(p.path,raw_world='intro')
world=np.array([v for i,v in enumerate(tri) if not surf[ids[i]][1]&0x0400008f and max(x[1] for x in v)<7500])
world=np.ascontiguousarray(ds(world-[0,0,4096])*4,'f')
world[:,1:]-=world[:,:1]
eye=table(Path('prebuilt/menu60.bin').read_bytes())[0][:,:3].astype('f')
subprocess.run(['cc','-O3','-shared','-fPIC','tools/sight71.c','-o','build/sight71.so'],check=True)
visible=ctypes.CDLL('./build/sight71.so').visible
visible.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int]
definitions,brush=mover_assets(p,lambda v:v,4)
classes={'bird1':'Bird','Nali':'Nali1','Flag1':'Flag1M','Barrel':'BarrelM','Sconce':'sconceM'}
def props(o):return property_reader(o,p.names)[0]
def vec(d):return np.array(struct.unpack('<3f',d['Location']))
def tag(d,k):return p.names[Reader(d[k]).index()].lower() if k in d else ''
patrol={tag(props(o),'Tag'):props(o) for o in p.exports if p.reference(o['cls'])[-1:]==['PatrolPoint']}
def nali(t,start):
    a=start;key='p1'
    while True:
        d=patrol[key];b=vec(d);delta=b-a
        duration=np.linalg.norm(delta)/120
        if t<duration:return a+delta*t/duration,math.atan2(delta[1],delta[0]),262+int(t*15)%20
        t-=duration
        anim=tag(d,'PatrolAnim')
        f,n,hz={'cough':(38,25,15),'breath':(30,8,6),'':(30,0,6)}[anim]
        wait=n/hz+struct.unpack('f',d.get('pausetime',bytes(4)))[0]
        if t<wait:
            yaw=struct.unpack('3i',d['Rotation'])[1]*math.tau/65536
            return b,yaw,f+int(t*hz) if t<n/hz else 30+int((t-n/hz)*6)%8
        t-=wait;a=b;key=tag(d,'Nextpatrol')
def bird(t,start,r,phase):
    # Bird1.Circle increments destination angle by one sixth turn.
    h=t*300/r
    def dst(j):
        if not j:return start
        return start+[-r*math.sin(j*1.0484),r*math.cos(j*1.0484),15*math.sin(j*4+phase)]
    a,b=dst(int(h)),dst(int(h)+1)
    return a+(b-a)*(h%1),math.atan2(b[1]-a[1],b[0]-a[0]),7+int(t*30+phase)%24
textures={}
def texture(key,tex,mask=False):
    if key not in textures:
        idx=np.frombuffer(tex['pixels'],'u1')
        rgb=np.array(tex['palette'])[idx]|32768
        if mask:rgb[idx==0]=0
        textures[key]=rgb.astype('<u2').tobytes()
    return list(textures).index(key)
frames={};faces=[];points=[];draws=[[] for _ in cams]
for ix,o in enumerate(p.exports,1):
    kind=p.reference(o['cls'])[-1:]
    if not kind or kind[0] not in [*classes,'Mover']:continue
    kind=kind[0];d=props(o);pos=vec(d)
    angle=struct.unpack('3i',d.get('Rotation',bytes(12)))[1]*math.tau/65536
    scale=struct.unpack('f',d.get('DrawScale',struct.pack('f',1)))[0]
    key=(kind,scale,ix if kind=='Mover' else 0)
    if key not in frames:
        first=len(faces)
        if kind=='Mover':
            # No tower-glass trigger in Path. Intro disables camera bump events.
            m=next(v for v in definitions if v['export_index']==ix)
            pts=[]
            for tri in brush[m['first']:m['first']+m['count']]:
                ref=p.reference(tri['texture']) or ['NaliCast','Trim','METWALL']
                tex=lib.texture(ref,32)
                slot=texture(tuple(ref),tex)
                uv=np.array(tri['uv'])/[tex['width'],tex['height']]
                uv=np.rint((uv-np.floor(uv.min(0)))*512).astype(int)
                faces.append((len(pts),len(pts)+1,len(pts)+2,slot,*uv.flatten()))
                pts.extend(tri['points'])
            poses={0:ds(np.array(pts))}
        else:
            name=classes[kind]
            m=mesh(q,next(i for i,v in enumerate(q.exports,1) if v['name']==name and q.reference(v['cls'])[-1:]==['Mesh']))
            masked=any(t[9]&2 for t in m['triangles'])
            slot=texture(name,q.texture(m['textures'][-1],32,masked=masked),masked)
            for t in m['triangles']:
                if not t[9]&1:faces.append((*t[:3],slot,*[v*2 for v in t[3:9]]))
            seq={'Nali':['walk','breath','cough'],'bird1':['flight'],'Flag1':['wave']}.get(kind,['all'])
            poses={}
            for anim in seq:
                s=m['sequences'][anim]
                for f in range(s['start'],s['start']+s['frames']):
                    raw=np.array([point(v) for v in np.frombuffer(m['vertices'],'<u4',m['frame_vertices'],f*m['frame_vertices']*4).tolist()])
                    local=(raw-m['origin'])*m['scale']*scale*4
                    poses[f]=np.rint(ds(np.array([rotate(v,m['rotation']) for v in local]))).astype(int)
        offsets={}
        for f,pts in poses.items():
            offsets[f]=len(points)
            points.extend(pts)
        frames[key]=(first,len(faces)-first,poses,offsets)
    first,count,poses,offsets=frames[key]
    hits=[]
    print('geometry',o['name'],first,count,min(offsets.values()),max(offsets.values()),'bounds',poses[min(poses)].min(0),poses[min(poses)].max(0))
    for j,cam in enumerate(cams):
        t=j/30
        loc,yaw,f=pos,angle,0
        if kind=='Nali':loc,yaw,f=nali(t,pos)
        elif kind=='bird1':loc,yaw,f=bird(t,pos,struct.unpack('f',d['CircleRadius'])[0],ix%24)
        elif kind=='Flag1':f=1+int(t*21)%13
        c,s=math.cos(yaw),math.sin(yaw)
        xyz=np.rint(ds(loc-[0,0,4096])*4).astype(int)
        local=poses[f]@np.array([[c,0,s],[0,1,0],[-s,0,c]])
        view=(local+xyz)@cam[:3]/4096+cam[3]
        x,y,z=view.T
        if z.min()>-64 or max((x-z).max(),0)==0 or (x+z).min()>0 or (y-.75*z).max()<0 or (y+.75*z).min()>0:continue
        samples=np.ascontiguousarray(local[::max(1,len(local)//32)]+xyz,'f')
        if not visible(world.ctypes.data,len(world),eye[j].ctypes.data,samples.ctypes.data,len(samples)):continue
        color={'Nali':(24,22,18),'Flag1':(23,23,27),'bird1':(22,22,26),'Sconce':(29,22,16),'Barrel':(21,19,17),'Mover':(15,15,19)}[kind]
        draws[j].append((first,count,offsets[f],*xyz,round(c*4096),round(s*4096),color[0]+32*color[1]+1024*color[2]))
        hits.append(j)
    print(o['name'],count,'triangles',len(hits),'candidate frames',hits[:1],hits[-1:])
offsets=np.cumsum([0]+list(map(len,draws)))
pack=lambda fmt,rows:b''.join(struct.pack('<'+fmt,*row) for row in rows)
assert offsets[-1]<65536 and len(points)<65536
art=offsets.astype('<u2').tobytes()+pack('3H5hH',[a for row in draws for a in row])+pack('4H6h',faces)+pack('3h',points)
print('art',len(art),'textures',len(textures),'peak triangles',max(sum(a[1] for a in row) for row in draws))
Path('prebuilt/menu71.bin').write_bytes(src+art+b''.join(textures.values()))
Path('prebuilt/actors71_sizes.h').write_text(f"""#define ACTOR_TEXTURE_BYTES {2048*len(textures)}u
#define ACTOR_ART_BYTES {len(art)}u
#define ACTOR_DRAWS {offsets[-1]}u
#define ACTOR_FACES {len(faces)}u
#define ACTOR_POINTS {len(points)}u
""")

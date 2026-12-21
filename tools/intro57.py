"""Compile the retail intro BSP and Path into the DS menu pack."""
from pathlib import Path
import math, struct,sys
import numpy as np
from game_assets import Package,AssetLibrary
from export_bsp import property_reader,export,Reader

def actors(p,kind):
    for o in p.exports:
        if p.reference(o['cls'])[-1:]==[kind]:
            props=property_reader(o,p.names)[0]
            yield np.array(struct.unpack('3f',props['Location'])),props

def cameras(p):
    # Intro.Timer sets PhysRate=1. UnScript.cpp physPathing normalizes
    # four Splerp weights and linearly blends adjacent rate modifiers.
    keys={}
    for pos,d in actors(p,'InterpolationPoint'):
        if p.names[Reader(d['Tag']).index()].lower()!='path':continue
        i=int.from_bytes(d.get('Position',b''),'little')
        keys[i]=[*pos,*struct.unpack('3i',d.get('Rotation',bytes(12))),
                 struct.unpack('f',d.get('RateModifier',struct.pack('f',1)))[0]]
    path=np.array([keys[i] for i in range(len(keys))])
    frames=[]
    t=0
    while t<len(path):
        i=int(t)
        a=t-i
        j=np.arange(-1,3)
        f=path[(i+j)%len(path)]
        w=(1-(a-j)**2/4)**2
        frames.append(w@f[:,:6]/w.sum())
        rate=(1-a)*f[1,6]+a*f[2,6]
        assert rate>0
        t+=rate/30
    return np.array(frames)

root=Path(sys.argv[1])
p=Package(root/'maps/Unreal.unr')
tri,ids,surf,points,vectors,zones,_,planes,pz=export(p.path,raw_world='intro')
cam=cameras(p)
print(len(tri),len(surf),len(cam),cam.min(0),cam.max(0))
import ctypes,subprocess
subprocess.run(['cc','-shared','-fPIC','-O3','tools/intro_visibility.c','-o','build/visibility.so','-lm'],check=True)
visible=ctypes.CDLL('./build/visibility.so').visible
visible.argtypes=[ctypes.c_int,ctypes.c_void_p,ctypes.c_void_p]
visible.restype=None
keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
world=np.array(tri)[keep]
print(world.min((0,1)),world.max((0,1)))
# Unreal FRotationMatrix axes, converted to DS Y-up at serialization.
pitch,yaw,roll=(cam[:,3:]*math.tau/65536).T
cp,cy,cr=np.cos([pitch,yaw,roll])
sp,sy,sr=np.sin([pitch,yaw,roll])
forward=np.array([cp*cy,cp*sy,sp]).T
up=np.array([-cr*sp*cy-sr*sy,-cr*sp*sy+sr*cy,cr*cp]).T
right=np.cross(up,forward)
basis=np.stack([right,up,forward],axis=2)
span=12
from castle59 import visibility,compile_pack
portals=np.array([tri[k] for k,j in enumerate(ids) if surf[j][1]&0x04000000 and set(zones[k])=={1,3}])
mask=visibility(world,[zones[k] for k in keep],portals,cam,basis,planes,pz,span,visible)
np.save('build/vis59.npy',mask)
import colorsys
pack=bytearray(Path('prebuilt/menu56.bin').read_bytes())
pack[:98304]=bytes(98304)
lib=AssetLibrary(root/'packages')
refs=sorted({surf[ids[i]][0] for i in keep})
textures={}
for slot,ref in enumerate(refs):
    name=p.reference(ref)
    if name[-1].lower()=='flames1':
        # The retail FireTexture contains procedural sparks, no stored mip.
        y,x=np.mgrid[0:32,0:32]
        height=(31-y)/32
        heat=1-height-np.abs(x-15.5-2*np.sin(.4*y))/12+np.sin(x*1.8+y*.51)*.13
        index=np.clip((heat*31).astype(int),0,31)
        palette=[min(31,i*4)|(min(i*2,31)<<5)|(max(0,i-15)<<10) for i in range(32)]
        tex=dict(width=128,height=128,pixels=index.astype('u1').tobytes(),palette=palette)
    else:
        tex=lib.texture(name,32)
    textures[ref]=tex
    rgb=np.array(tex['palette'])[list(tex['pixels'])]
    rgb=rgb|32768
    if name[-1].lower().startswith(('flames','torches','grate','straw')):
        rgb[np.array(list(tex['pixels']))==0]=0
    pack[slot*2048:(slot+1)*2048]=rgb.astype('<u2').tobytes()
assert len(refs)<=32
def ds(v):
    return v[..., [1,2,0]]*[1,1,-1]
def vertex(v):
    return np.rint(ds(v-[0,0,4096])*4).astype(int)
views=np.column_stack([vertex(cam[:,:3]),ds(forward)*16384,ds(up)*16384,np.zeros(len(cam))])
lights=[]
for x,d in actors(p,'Light'):
    bright,h,s,r=[d.get('Light'+k,bytes([default]))[0] for k,default in zip(('Brightness','Hue','Saturation','Radius'),(64,0,255,64))]
    lights.append((x,25*r,np.array(colorsys.hsv_to_rgb(h/256,1-s/255,bright/255))*(.21 if r>200 else 1.65)))
selection=sorted(np.flatnonzero(mask.any(0)),key=lambda j:surf[ids[keep[j]]][0])
words=[]
for j in selection:
    t=world[j]
    ref,flags,base,u,v,pu,pv,normal=surf[ids[keep[j]]]
    tex=textures[ref]
    uv=((t-points[base])@np.array([vectors[u],vectors[v]]).T+[pu,pv])/[tex['width'],tex['height']]
    uv=np.rint((uv-np.floor(uv.min(0)))*512).astype(int)
    light=np.tile([.24,.25,.31],(3,1))
    for loc,r,color in lights:
        delta=loc-t
        dist=np.linalg.norm(delta,axis=1)
        angle=np.abs(delta@vectors[normal])/(1+dist)
        light+=((.35+.65*angle)*np.maximum(0,1-dist/max(r,1))**2)[:,None]*color
    if flags&0x400000:light[:]=1
    words.append(refs.index(ref)*256|3<<16|2<<20|2<<23|7<<26)
    for (x,y,z),(a,b),(r,g,blue) in zip(vertex(t),uv,np.clip(light*31,0,31).astype(int)):
        words.extend([0x232220,r|g<<5|blue<<10,(a&65535)|(b&65535)<<16,(x&65535)|(y&65535)<<16,z&65535])
compile_pack(pack,views,words,mask,selection,keep,ids,surf,zones,span)

# Flightcastle uses signed, uncompressed IT PCM. Match the ARM7 half-rate mixer.
from prepare_sfx import decimate
module=(next(x for x in (root/'packages').iterdir() if x.name.lower()=='flyby.umx')).read_bytes()
b=bytearray(module[module.index(b'IMPM'):])
orders,instruments,samples=struct.unpack_from('<3H',b,32)
for at in struct.unpack_from('<%dI'%samples,b,192+orders+4*instruments):
    if not at or not b[at+18]&1:continue
    flags=b[at+18]
    assert not flags&~19 and b[at+46]==1
    n,start,end=struct.unpack_from('<3I',b,at+48)
    offset=struct.unpack_from('<I',b,at+72)[0]
    width=2 if flags&2 else 1
    pcm=b[offset:offset+n*width]
    if width==1:pcm=bytes(x^128 for x in pcm)
    result=bytes(x^128 for x in decimate(pcm,width*8))
    b[offset:offset+n*width]=result+bytes(n*width-len(result))
    b[at+18]=flags&~2
    struct.pack_into('<3I',b,at+48,len(result),start//2,end//2)
Path('prebuilt/flight.it').write_bytes(b)

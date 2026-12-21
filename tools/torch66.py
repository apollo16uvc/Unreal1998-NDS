"""Pack flyby fire textures, corona sightlines and local light weights."""
from intro62 import BASE, table, ds, export, Package, AssetLibrary, property_reader
from bake_lighting import unpack_model, shadow_sampler, sub, dot, attenuation
from pathlib import Path
import numpy as np
import struct
root=Path('build/disc')
p=Package(root/'maps/Unreal.unr')
lib=AssetLibrary(root/'packages')
tri,ids,surf,*_=export(p.path,raw_world='intro')
keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
refs=sorted({surf[ids[k]][0] for k in keep})
assert [p.reference(refs[i])[-1] for i in (10,15)]==['flames1','TORCHES2']
data=Path('prebuilt/menu65.bin').read_bytes()
frames,_,_,nv,_,_=struct.unpack_from('<6I',data,BASE)
m=np.frombuffer(data,'<i2',frames*12,BASE+24).reshape(-1,4,3).astype(float)
views=table(Path('prebuilt/menu60.bin').read_bytes())[0]
eye=views[:,[2,0,1]]*[-.25,.25,.25]+[0,0,4096]
_,surfaces,maps,bits,lights,actors=unpack_model(p.path,'Model118')
lamps=[i for i in actors if property_reader(p.exports[i-1],p.names)[0].get('bCorona')==b'\1']
assert lamps==[20,21,23,25,28,29,33]
# Segment/triangle intersections exclude masked fire sheets and portals.
a,b,c=np.array([tri[i] for i in keep if not surf[ids[i]][1]&0x0400000f]).transpose(1,0,2)
e=b-a;f=c-a;n=np.cross(e,f)
mask=np.zeros(frames,dtype='u1')
header=[]
for j,i in enumerate(lamps):
 loc=np.array(actors[i][3])
 pos=np.rint(ds(loc-[0,0,4096])*4).astype(int)
 size=30 if i in (20,21,29) else 20
 header.append('    {%d,%d,%d,%d},'%(*pos,size))
 cam=pos@m[:,:3]/4096+m[:,3]
 d=loc-a;q=np.cross(d,e)
 numer=(n*d).sum(1)
 for k in np.flatnonzero((cam[:,2]<-64)&(abs(cam[:,0])<-1.5*cam[:,2])&(abs(cam[:,1])<-1.3*cam[:,2])):
    ray=eye[k]-loc
    h=np.cross(ray,f);det=(e*h).sum(1)
    inv=np.divide(1.,det,out=np.zeros_like(det),where=abs(det)>1e-8)
    t=numer*inv;u=(d*h).sum(1)*inv;v=(q*ray).sum(1)*inv
    if not np.any((t>.001)&(t<.99999)&(u>=0)&(v>=0)&(u+v<=1)):mask[k]|=1<<j
 print('corona',i,'frames',np.count_nonzero(mask&(1<<j)))
Path('prebuilt/torch66.h').write_text('\n'.join(header)+'\n')
# Recover each packed vertex's BSP light contribution by position and
# original colour. Only warm, already lit stone receives the variation.
start=BASE+24+24*frames
keys=np.frombuffer(data,'<u4',nv*2,start).reshape(-1,2)
lut=np.frombuffer(data,'<i2',4378,start+8*nv)
xyz=np.column_stack([lut[off+((keys[:,0]>>(10*j))&1023)] for j,off in enumerate((0,832,1371))])
colors=lut[2194+(keys[:,1]&1023)]
vis=shadow_sampler(bits)
weights={}
for i in keep:
 flags,origin,normal,u,v,lm=surfaces[ids[i]]
 if lm<0 or flags&0x400000:continue
 off,x0,y0,w,h,du,dv,li=maps[lm]
 j=li
 while j>=0 and lights[j]:
    ix=lights[j]
    if ix in lamps+[18,19]:
        loc,radius,color,fx=actors[ix][3:]
        for pt in tri[i]:
            gain=attenuation(fx,sub(loc,pt),normal,radius)
            if gain:
                delta=sub(pt,origin)
                x=np.clip((dot(delta,u)-x0)/du,0,w-1)
                y=np.clip((dot(delta,v)-y0)/dv,0,h-1)
                gain*=color[0]*vis(off+(j-li)*((w+7)//8)*h,w,h,x,y)
                key=tuple(np.rint(ds(np.array(pt)-[0,0,4096])*4).astype(int))
                weights[key]=max(weights.get(key,(0,0)),(gain,ix))
    j+=1
gain=np.zeros(nv+(nv%4 and 4-nv%4),dtype='u1')
for k,(pt,col) in enumerate(zip(xyz,colors)):
 strength,ix=weights.get(tuple(pt),(0,0))
 if (col&31)>((col>>10)&31) and strength>.01:
    gain[k]=(int(ix not in [20,21])<<7)|min(31,round(75*strength))
print('lit vertices',np.count_nonzero(gain))
# Match the shared R65 indexed palette. Preserve transparent index zero.
pal=np.frombuffer(data,'<u2',256,116420+27648).astype(int)
rgb=(pal[:,None]>>np.array([0,5,10]))&31
def match(colors):
 dist=((np.array(colors)[:,None]-rgb[None])**2).sum(2)
 dist[:,:33]=10000
 result=dist.argmin(1).astype('u1');result[0]=0
 return result
torch=lib.texture(p.reference(refs[15]),32,animate=True)
assert len(torch['animation_pixels'])==16 and torch['animation_rate']==10
mapping=match(np.minimum(31,np.rint(np.array(torch['palette_rgb'])*1.65/8)))
small=b''.join(b.translate(mapping.tobytes()) for b in torch['animation_pixels'])
# Cyclic turbulent plumes for the procedural FireTexture, with a fixed base.
y,x=np.mgrid[0:32,0:32];z=(31-y)/31
large=bytearray()
ramp=match([[min(31,4*i),min(31,1.9*i),max(0,i-18)] for i in range(32)])
for phase in np.arange(16)*np.pi/8:
 dx=x-15.5-z*(3*np.sin(y*.28-2*phase)+2*np.sin(phase+y*.33))
 heat=1-z-abs(dx)/12+.12*np.sin(x*1.6+y*.52+phase*2)+.09*np.sin(x*.71+y*.41+phase)+.055*np.cos(x*2-y*.92-phase*3)
 large+=ramp[np.clip(np.rint(heat*34),0,31).astype(int)].tobytes()
lens=lib.texture(p.reference(-60),32)
value=np.array(lens['palette_rgb'])[list(lens['pixels'])].mean(1)
alpha=np.rint(31*(value/value.max())**.75).astype('u1')
print('lens alpha',alpha.min(),alpha.max(),alpha.reshape(32,32)[16])
extra=large+small+((alpha<<3)|7).tobytes()+gain.tobytes()+mask.tobytes()+bytes(2)
assert len(extra)==42248
Path('prebuilt/menu66.bin').write_bytes(data+extra)

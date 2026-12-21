"""Pack the high-detail sky zone and the original decoration mesh for the DS."""
import math,struct,sys
from pathlib import Path
import numpy as np
from PIL import Image
from export_bsp import export,property_reader
from game_assets import Package,AssetLibrary
from intro61 import ds,BASE

def actor(o,p):
    return property_reader(o,p.names)[0]
def vec(d,key):
    return np.array(struct.unpack('<3f',d[key]))
def rgb15(a):
    r,g,b=np.asarray(a,dtype='u2').T
    return ((r>>3)|((g>>3)<<5)|((b>>3)<<10)).astype('<u2').tobytes()

def pack(folder,models):
    p=Package(folder/'maps/Unreal.unr')
    lib=AssetLibrary(folder/'packages')
    tri,ids,surfs,points,vectors,zones,*_=export(p.path,raw_world='intro')
    actors=[(p.reference(o['cls'])[-1],o) for o in p.exports if o['cls']]
    sky,=[d for kind,o in actors if kind=='SkyZoneInfo' and (d:=actor(o,p)).get('bHighDetail')==b'\1']
    eye=vec(sky,'Location')
    zone=sky['Region'][-1]
    pan=[struct.unpack('<f',sky['Tex'+a+'PanSpeed'])[0]*35 for a in 'UV']
    print('Sky zone',zone,eye,'pan source texels/s',pan)
    # The source textures are tiled in world space. Keep the original UV basis.
    names=['GenFluid.Sky.NghSky3','GenFluid.Sky.Ntskyt','GenFluid.cloud1a']
    texels=bytearray();pal=bytearray();triangles=bytearray();counts=[]
    for n,name in enumerate(names):
        tex=lib.texture(name.split('.'),128)
        dims=np.array([tex['width'],tex['height']])
        pixels=np.array(tex['palette_rgb'])[list(tex['pixels'])]
        if n<2:
            # Preserve the sparse star highlights with a non-linear 4-bit ramp.
            value=pixels.mean(1)
            ramp=np.array([0,8,16,24,32,40,56,72,88,104,128,152,176,200,224,255])
            indices=abs(value[:,None]-ramp).argmin(1)
            texels+=(indices[::2]+16*indices[1::2]).astype('u1').tobytes()
            pal+=rgb15(np.repeat(ramp[:,None],3,1))
        else:
            assert tuple(dims)==(256,256)
            # DS A5I3 approximates UE translucent blending. Dark holes reveal stars.
            value=pixels.mean(1)
            alpha=np.clip(np.rint((value-4)*.122),0,26).astype(int)
            level=np.minimum(7,(value/24).astype(int))
            texels+=((alpha<<3)|level).astype('u1').tobytes()
            palette=np.array([[45,52,54],[55,65,66],[64,76,77],[76,90,90],
                              [90,104,103],[105,120,117],[120,137,132],[140,157,150]])
            pal+=rgb15(palette)
        count=0
        for i,j in enumerate(ids):
            ref,flags,base,u,v,pu,pv,_=surfs[j]
            if zone not in zones[i] or '.'.join(p.reference(ref))!=name:continue
            if n==2:assert flags&0x600==0x600
            q=np.array(tri[i])
            xyz=np.rint(ds(q-eye)*8).astype(int)
            st=((q-points[base])@np.array([vectors[u],vectors[v]]).T+[pu,pv])/dims
            st=np.rint((st-np.rint((st.min(0)+st.max(0))*0.5))*2048).astype(int)
            assert abs(xyz).max()<32768 and abs(st).max()<=32768,(name,xyz,st)
            triangles+=np.column_stack([xyz,np.minimum(st,32767)]).astype('<i2').tobytes()
            count+=1
        counts.append(count)
    assert counts==[70,6,6]
    print('Sky triangles',counts)
    # Source model is 11:11:10 signed XYZ. UE scales Z by twice X and Y.
    data=(models/'moon_d.3d').read_bytes()
    anim=(models/'moon_a.3d').read_bytes()
    assert struct.unpack_from('<HH',data)==(224,114) and struct.unpack_from('<HH',anim)==(1,342)
    w=np.frombuffer(anim,'<i4',offset=4)
    xyz=np.column_stack(((w<<21)>>21,(w<<10)>>21,(w>>22)*2)).astype(float)
    uvfaces=bytearray()
    for i in range(224):
        a,b,c,_,_,u,v,s,t,x,y,_,_=struct.unpack_from('<3H10B',data,48+16*i)
        assert max(a,b,c)<114
        uvfaces+=bytes([a,b,c,u,v,s,t,x,y])
    moons=bytearray()
    for kind,filename in [('Moon','moon.pcx'),('Moon2','moon2.pcx'),('Moon3','moon3.pcx')]:
        o,=[o for k,o in actors if k==kind]
        props=actor(o,p)
        loc=vec(props,'Location')-eye
        scale=struct.unpack('<f',props['DrawScale'])[0]
        pitch,yaw,roll=struct.unpack('<3i',props.get('Rotation',bytes(12)))
        dp,rate,dr=struct.unpack('<3i',props['RotationRate'])
        assert not (pitch or yaw or dp or dr)
        # Mesh import roll 7 (in 256ths), then the actor's initial roll.
        angle=(7/256+roll/65536)*math.tau
        c,s=math.cos(angle),math.sin(angle)
        rot=np.array([[1,0,0],[0,c,s],[0,-s,c]])
        if kind=='Moon3':
            assert not rate
            loc+=rot@np.array([0,-10000,0])*(scale*.1)
        centre=np.rint(ds(loc)*8).astype(int)
        vertices=np.rint(ds(xyz@rot.T)*scale*.8).astype(int)
        radius=math.ceil(np.linalg.norm(vertices,axis=1).max())
        print(kind,o['name'],'DS centre',centre,'radius',radius,'yaw/s',rate)
        moons+=struct.pack('<5h',*centre,radius,rate)
        moons+=vertices.astype('<i2').tobytes()
        im=Image.open(models/filename).convert('RGB').resize((64,64),Image.Resampling.BOX).quantize(colors=256)
        texels+=im.tobytes()
        pal+=rgb15(np.array(im.getpalette()).reshape(-1,3))
    assert len(texels)==45056 and len(pal)==1616
    geo=triangles+moons+uvfaces+struct.pack('<2H',*(round(v*256) for v in pan))
    assert len(geo)==6562
    source=Path('prebuilt/menu62.bin').read_bytes()
    Path('prebuilt/menu63.bin').write_bytes(source+texels+pal+geo)
    print('Sky upload bytes',len(texels),len(pal),'geometry',len(geo))
if __name__=='__main__':pack(Path('build/disc'),Path(sys.argv[1]))

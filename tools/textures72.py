"""64px castle materials for banks C and D. Preserve the R71 camera/mesh streams."""
from pathlib import Path
import numpy as np,sys,struct
from intro62 import Package,AssetLibrary,export,palettes
from mesh_assets import mesh
from mover_assets import mover_assets
from game_assets import Reader,property_reader
src=Path('prebuilt/menu71.bin').read_bytes()
root=Path('build/disc')
p=Package(root/'maps/Unreal.unr')
lib=AssetLibrary(root/'packages')
tri,ids,surf,*_=export(p.path,raw_world='intro')
keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
refs=sorted({surf[ids[i]][0] for i in keep})
slots=palettes(Path('prebuilt/menu59.bin').read_bytes())[1]
pal=np.frombuffer(src,'<u2',768,116420+27648).astype(int).reshape(3,256)
def match(colors,slot=0):
 rgb=(pal[slot,:,None]>>np.array([0,5,10]))&31
 dist=((np.array(colors)[:,None]-rgb[None])**2).sum(2)
 dist[:,:1 if slot else 33]=10000
 return dist.argmin(1).astype('u1')
world=bytearray(27*4096)
for i,r in enumerate(refs):
 if i in (1,10,15):continue
 name=p.reference(r)
 masked=name[-1].lower().startswith(('grate','straw'))
 tex=lib.texture(name,64,masked=masked)
 lut=match(np.minimum(31,np.rint(np.array(tex['palette_rgb'])*1.65/8)),slots[i])
 if masked:lut[0]=0
 world[i*4096:(i+1)*4096]=tex['pixels'].translate(lut.tobytes())
torch=lib.texture(p.reference(refs[15]),64,animate=True)
assert len(torch['animation_pixels'])==16 and torch['animation_rate']==10
mapping=match(np.minimum(31,np.rint(np.array(torch['palette_rgb'])*1.65/8)))
mapping[0]=0
small=b''.join(b.translate(mapping.tobytes()) for b in torch['animation_pixels'])
# Cyclic turbulent plumes for the procedural FireTexture, with a fixed base.
y,x=np.mgrid[0:64,0:64]*.5;z=(31-y)/31
large=bytearray()
ramp=match([[min(31,4*i),min(31,1.9*i),max(0,i-18)] for i in range(32)])
ramp[0]=0
for phase in np.arange(16)*np.pi/8:
 dx=x-15.5-z*(3*np.sin(y*.28-2*phase)+2*np.sin(phase+y*.33))
 heat=1-z-abs(dx)/12+.12*np.sin(x*1.6+y*.52+phase*2)+.09*np.sin(x*.71+y*.41+phase)+.055*np.cos(x*2-y*.92-phase*3)
 large+=ramp[np.clip(np.rint(heat*34),0,31).astype(int)].tobytes()
lens=lib.texture(p.reference(-60),64)
value=np.array(lens['palette_rgb'])[list(lens['pixels'])].mean(1)
alpha=np.rint(31*(value/value.max())**.75).astype('u1')
torch_art=large+small+((alpha<<3)|7).tobytes()+src[447234+33792:447234+42248]
pkg=lib.package('Liquids')
obj=next(o for o in pkg.exports if o['name'].lower()=='liquid2')
props=property_reader(obj,pkg.names)[0]
name=pkg.reference(Reader(props['SourceTexture']).index())
tex=lib.texture(name,256)
base=np.array(tex['palette_rgb'])[list(tex['pixels'])].reshape(256,256,3)
drops=[props['Drops' if i==0 else f'Drops[{i}]'] for i in range(struct.unpack('<i',props['NumDrops'])[0])]
assert len(drops)==3 and all(d[0]==12 and d[6]==8 for d in drops)
# As in WaterRedrawDrops, drive both time slices along each wrapped line.
# Settle the periodic field before capturing one full rotation of ByteC.
field=np.zeros((128,128))
prev=field.copy()
y,x=np.indices((256,256))
frames=[]
for tick in range(512):
    for typ,phase,u,v,_,_,speed,size in drops:
        col=(u+np.arange(1+size//2))%128
        field[v,col]=prev[v,col]=127.5*np.sin((phase+speed*tick)*np.pi/128)
    wave=sum(np.roll(field,d,axis) for axis in (0,1) for d in (-1,1))*.5-prev
    prev,field=field,wave*.985
    if tick<480:continue
    # WetTexture shifts source texels horizontally. Keep the 256px source
    # until after refraction so small ripples survive the DS downsample.
    slope=np.roll(field,-1,1)-np.roll(field,1,1)
    shift=slope*props['WaveAmp'][0]/512
    distorted=base[y,(x+np.rint(shift[y//2,x//2]).astype(int))%256]
    color=distorted.reshape(64,4,64,4,3).mean((1,3))
    # Directional glints compensate for the DS's low modulation precision.
    normal=slope.reshape(64,2,64,2).mean((1,3))
    frames.append(color+np.clip(normal/25,-1,1)[:,:,None]*[12,18,24])
rgb=np.array(frames)
lum=rgb@[.25,.55,.2]
# Bright ripples obscure more of the bed. Never write opaque or zero alpha.
alpha=np.clip(np.rint(8+lum*.26),9,26).astype('u1')
cuts=np.percentile(lum,np.arange(1,8)*12.5)
index=np.searchsorted(cuts,lum).astype('u1')
palette=np.array([rgb[index==i].mean(0) for i in range(8)])
palette=np.clip(np.rint(palette*2.15/8),0,31).astype(int)
pixels=(alpha<<3)|index
water_art=(palette@[1,32,1024]).astype('<u2').tobytes()+pixels.tobytes()
q=Package(sys.argv[1])
defs,brush=mover_assets(p,lambda v:v,4)
classes={'bird1':'Bird','Nali':'Nali1','Flag1':'Flag1M','Barrel':'BarrelM','Sconce':'sconceM'}
actors={}
for ix,o in enumerate(p.exports,1):
 kind=p.reference(o['cls'])[-1:]
 if kind and kind[0] in classes:
    key=classes[kind[0]]
    if key in actors:continue
    m=mesh(q,next(i for i,v in enumerate(q.exports,1) if v['name']==key and q.reference(v['cls'])[-1:]==['Mesh']))
    masked=any(t[9]&2 for t in m['triangles'])
    actors[key]=(q.texture(m['textures'][-1],64,masked=masked),masked)
 elif kind==['Mover']:
    m=next(v for v in defs if v['export_index']==ix)
    for t in brush[m['first']:m['first']+m['count']]:
        ref=p.reference(t['texture']) or ['NaliCast','Trim','METWALL']
        actors[tuple(ref)]=(lib.texture(ref,64),False)
actor_tex=bytearray();actor_pal=bytearray()
for tex,masked in actors.values():
 idx=np.frombuffer(tex['pixels'],'u1').copy()
 colors=np.array(tex['palette'],dtype='<u2')
 if not masked:
    rgb=(colors[:,None]>>np.array([0,5,10]))&31
    idx[idx==0]=1+np.argmin(((rgb[1:]-rgb[0])**2).sum(1))
 actor_tex+=idx.tobytes()
 actor_pal+=colors.tobytes()
# Layout follows Flight's reads. Reuse the R71 gain/visibility and pose data.
out=src[:116420]+world+src[144068:447234]+torch_art+water_art+src[-227438:-20480]+actor_tex+actor_pal
Path('prebuilt/menu72.bin').write_bytes(out)

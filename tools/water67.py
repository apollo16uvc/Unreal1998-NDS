"""Bake the 32-tick Liquids.liquid2 oscillator cycle into DS A5I3."""
from pathlib import Path
import struct
import numpy as np
from game_assets import AssetLibrary, Package, Reader, property_reader
from export_bsp import export

root=Path('build/disc')
p=Package(root/'maps/Unreal.unr')
tri,ids,surf,*_=export(p.path,raw_world='intro')
keep=[i for i,j in enumerate(ids) if not surf[j][1]&0x81 and max(x[1] for x in tri[i])<7500]
refs=sorted({surf[ids[i]][0] for i in keep})
ref=refs[1]
assert p.reference(ref)==['Liquids','liquid2']
water=[i for i in keep if surf[ids[i]][0]==ref]
assert all(surf[ids[i]][1]&4 and all(pt[2]==1712 for pt in tri[i]) for i in water)
lib=AssetLibrary(root/'packages')
pkg=lib.package('Liquids')
obj=next(o for o in pkg.exports if o['name'].lower()=='liquid2')
props=property_reader(obj,pkg.names)[0]
name=pkg.reference(Reader(props['SourceTexture']).index())
tex=lib.texture(name,256)
base=np.array(tex['palette_rgb'])[list(tex['pixels'])].reshape(256,256,3)
drops=[props['Drops' if i==0 else f'Drops[{i}]'] for i in range(struct.unpack('<i',props['NumDrops'])[0])]
assert len(drops)==3 and all(d[0]==12 and d[6]==8 for d in drops)
print(name,len(water),'water triangles',len(drops),'horizontal oscillators')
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
    color=distorted.reshape(32,8,32,8,3).mean((1,3))
    # Directional glints compensate for the DS's low modulation precision.
    normal=slope.reshape(32,4,32,4).mean((1,3))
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
print('palette',palette.tolist(),'alpha',alpha.min(),alpha.max())
print('changed texels per frame',np.sum(pixels!=np.roll(pixels,1,0),(1,2)))
assert len({a.tobytes() for a in pixels})==32
art=(palette@[1,32,1024]).astype('<u2').tobytes()+pixels.tobytes()
Path('prebuilt/menu67.bin').write_bytes(Path('prebuilt/menu66.bin').read_bytes()+art)

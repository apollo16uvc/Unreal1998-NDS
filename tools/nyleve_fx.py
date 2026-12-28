"""Bake NyLeve's six HubEffects surfaces from HubEffects.utx and GenFluid.utx."""
from pathlib import Path
import gzip, hashlib, random, struct, sys
import numpy as np
from ny64 import indexed,world_tiles
from PIL import Image
from game_assets import AssetLibrary, Package, Reader, property_reader
from ds_texture import translucent_set
from vortex_materials import fire_frames

def emit(props, sparks, w, h):
    # SPARK_Emit creates DriftSlow particles. Match the engine's chance,
    # signed movement and heat loss, with a deterministic 8-frame window.
    rng=random.Random(1998)
    limit=struct.unpack('<i',props['SparksLimit'])[0]
    heat=np.zeros((h,w),np.float32)
    decay=(255-props['RenderHeat'][0])/16-1
    particles=[]
    frames=[]
    for tick in range(160):
        for kind,power,x,y,a,b,c,d in sparks:
            assert kind==13
            if len(particles)+len(sparks)<limit and rng.randrange(256)<64:
                particles.append((power,x,y,a if a<128 else a-256,b if b<128 else b-256,d))
        live=[]
        for power,x,y,a,b,d in particles:
            if power<=d*2:continue
            heat[y,x]=power-d
            if rng.randrange(128)<abs(a):x=(x+(1 if a>0 else -1))%w
            if rng.randrange(128)<abs(b):y=(y+(1 if b>0 else -1))%h
            live.append((power-d,x,y,a,b,d))
        particles=live
        heat=np.clip(sum(np.roll(heat,step,axis) for step in (1,-1) for axis in (0,1))*.25-decay,0,255)
        if tick>=128 and tick%4==0:
            frames.append(Image.fromarray(heat.astype('uint8')).resize((64,64),Image.Resampling.BOX).tobytes())
    return frames

def ripples(props,w,h,base):
    # Wrapped half-resolution wave grid. WetTexture refracts the source
    # indices; WaveTexture lights the slope through its own falloff palette.
    drops=[props['Drops' if not i else f'Drops[{i}]'] for i in range(struct.unpack('<i',props['NumDrops'])[0])]
    height=np.zeros((h//2,w//2),np.float32)
    prev=height.copy()
    y,x=np.indices((64,64))
    frames=[]
    if base:src=np.frombuffer(base['pixels'],np.uint8).reshape((64,64))
    for tick in range(128):
        wave=sum(np.roll(height,d,axis) for d in (1,-1) for axis in (0,1))*.5-prev
        prev,height=height,wave*.979
        for kind,phase,u,v,a,b,c,speed in drops:
            assert kind in (1,2)
            height[v,u]=prev[v,u]=(7 if kind==1 else 3.5)*np.sin((phase+tick*speed)*np.pi/128)
        if tick>=96 and tick%4==0:
            sx,sy=x*w//128,y*h//128
            gx=(np.roll(height,-1,1)-height)[sy,sx]
            gy=(np.roll(height,-1,0)-height)[sy,sx]
            if base:
                scale=props['WaveAmp'][0]/128
                pixels=src[(y+np.rint(gy*scale).astype(int))%64,(x+np.rint(gx*scale).astype(int))%64]
            else:
                angle=props['BumpMapAngle'][0]*np.pi/128
                slope=gx*np.cos(angle)+gy*np.sin(angle)
                pixels=np.clip(180-props['BumpMapLight'][0]*slope,0,255).astype('uint8')
            frames.append(pixels.tobytes())
    return frames

def bake(path,packages):
    package=Package(path)
    lib=AssetLibrary(packages)
    data=bytearray()
    for material,name in [(50,'WaterRings'),(58,'Smoke1'),(59,'WaterRings2'),(60,'WaterFall2'),(69,'SmallFireH3'),(86,'Pond2')]:
        obj=package.exports[package.find([name],'Texture')-1]
        props,r=property_reader(obj,package.names)
        pal=Reader(props['Palette']).index()
        if 'NumDrops' in props and 'SourceTexture' in props:
            base=lib.texture(package.reference(Reader(props['SourceTexture']).index()),64)
            palette=base['palette']
        else:
            base=None
            _,p=property_reader(package.exports[pal-1],package.names)
            assert pal>0 and p.index()==256
            palette=[(a>>3)|((b>>3)<<5)|((c>>3)<<10) for a,b,c,_ in struct.iter_unpack('4B',p.read(1024))]
        assert r.index()==1 and r.index()==0
        w,h,_,_=r.unpack('iiBB')
        if 'NumDrops' in props:
            frames=ripples(props,w,h,base)
        else:
            sparks=[tuple(r.read(8)) for _ in range(r.index())]
            frames=emit(props,sparks,w,h) if sparks[0][0]==13 else fire_frames(sparks,props,w,h,64)
        if material not in (50,59):
            frames,palette=translucent_set([dict(pixels=f,palette=palette) for f in frames])
            palette.extend([0]*248)
        print(material,name,len(set(frames)),min(map(min,frames)),max(map(max,frames)))
        assert len(frames)==8 and len(set(frames))>1 and all(len(f)==4096 for f in frames)
        if material in (50,59):
            pixels,palette=indexed(b''.join(frames),palette)
            frames=[pixels[i:i+2048]+bytes(2048) for i in range(0,len(pixels),2048)]
            palette.extend([0]*240)
        data+=struct.pack('<256H',*palette)+b''.join(frames)
    data+=world_tiles(lib)
    world=Path('build/nitrofs/maps/nyleve.uds').read_bytes()
    Path('prebuilt/nyleve.fx.gz').write_bytes(gzip.compress(hashlib.sha256(world).digest()+data,mtime=0))

if __name__=='__main__':bake(Path(sys.argv[1]),Path(sys.argv[2]))

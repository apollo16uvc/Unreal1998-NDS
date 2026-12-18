"""Bake the authored rising OzHasSpoken steam subset of UE200 FireTexture.

Uses the original emitter fields, DriftSlow heat decay, probabilistic signed
movement, wrapping four-neighbor rising filter and RenderHeat lookup formula.
A deterministic RNG and a 16-frame loop replace the PC's global random stream.
Other spark types are deliberately unsupported.
"""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import random,struct
from PIL import Image

def bake_steam(props,reader,width,height,palette,size=TEXTURE_SIZE):
    count=reader.index();sparks=[list(reader.read(8)) for _ in range(count)]
    if not sparks or any(s[0]!=5 for s in sparks) or props.get('bRising',b'\0')!=b'\1':
        from vortex_materials import fire_frames
        frames=fire_frames(sparks,props,width,height,size)
        colors=[(palette[i]>>3)|((palette[i+1]>>3)<<5)|((palette[i+2]>>3)<<10) for i in range(0,1024,4)]
        return dict(width=width,height=height,pixels=frames[0],palette=colors,palette_rgb=[tuple(palette[i:i+3]) for i in range(0,1024,4)],animation_pixels=frames,animation_rate=12,procedural_mode='Baked retail spark emitters')
    heat=props.get('RenderHeat',bytes([255]))[0]
    limit=struct.unpack('<i',props.get('SparksLimit',struct.pack('<i',1024)))[0]
    table=[int(max(0,min(255,n/4+1-(255-heat)/16))) for n in range(1024)]
    rng=random.Random(0x554e524c);bitmap=bytearray(width*height);frames=[]
    def byte():return rng.randrange(256)
    def signed(n):return n-256 if n>=128 else n
    for tick in range(240+16*4):
        i=0
        while i<len(sparks):
            s=sparks[i]
            if s[0]==5:
                if len(sparks)<limit and byte()<128:sparks.append([129,s[1],s[2],s[3],((byte()&127)-63)&255,129,0,2])
            else:
                s[1]=(s[1]-s[7])&255
                if s[1]>s[7]:
                    bitmap[s[3]*width+s[2]]=s[1]
                    for coordinate,speed,mask in [(2,signed(s[4]),width-1),(3,signed(s[5]),height-1)]:
                        if byte()&127<abs(speed):s[coordinate]=(s[coordinate]+(1 if speed>=0 else -1))&mask
                else:sparks[i]=sparks[-1];sparks.pop()
            i+=1
        # Match the in-place top-to-bottom wrap filter, including its last rows.
        for y in range(height):
            below=bitmap[((y+1)%height)*width:((y+1)%height+1)*width]
            lower=bitmap[((y+2)%height)*width:((y+2)%height+1)*width]
            left=below[-1:]+below[:-1];right=below[1:]+below[:1]
            bitmap[y*width:(y+1)*width]=bytes(table[a+b+c+d] for a,b,c,d in zip(below,left,right,lower))
        if tick>=240 and (tick-240)%4==0:
            im=Image.frombytes('L',(width,height),bytes(bitmap)).resize((size,size),Image.Resampling.BOX)
            frames.append(im.tobytes())
    colors=[(palette[i]>>3)|((palette[i+1]>>3)<<5)|((palette[i+2]>>3)<<10) for i in range(0,1024,4)]
    return dict(width=width,height=height,pixels=frames[0],palette=colors,palette_rgb=[tuple(palette[i:i+3]) for i in range(0,1024,4)],animation_pixels=frames,animation_rate=10,procedural_mode='Authored OzHasSpoken steam; deterministic baked loop')

"""Upgrade the R72 menu glyphs and both fire streams without changing the map."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from game_assets import AssetLibrary
from pc_fonts import sheet

fonts=Path(sys.argv[1])/'Engine/Textures'
def glyphs():
    # The same green LargeFont cells as export_hud.py, with variable widths.
    image=Image.open(fonts/'LargeFont.pcx')
    letters=[]
    for y in range(1,166,33):
        edges=[x for x in range(image.width) if image.getpixel((x,y))==255]
        for a,b in zip(edges,edges[1:]):
            letters.append(image.crop((a+1,y,b,y+32)).convert('RGB').getchannel('G'))
    for ch in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ?':
        g=letters[ord(ch)-32]
        w=min(12,round(g.width*.68))
        pic=Image.new('L',(12,22))
        pic.paste(g.resize((w,22),Image.Resampling.LANCZOS))
        yield bytes([w])+shade(pic)
    med=sheet(fonts/'MedFont.pcx',10)
    for code in range(32,127):
        g=med[chr(code)].point(lambda v:min(255,round(v*1.6)))
        pic=g.resize((8,10),Image.Resampling.LANCZOS)
        yield shade(pic)

def shade(pic):
    # Seven green intensities shared by the five sub-screen palettes.
    tone=np.asarray(pic,dtype=float)
    return np.clip(np.rint(tone*7/220),0,7).astype('u1').tobytes()

def fire(heat):
    # DS texture samples are nearest-neighbour. Low-pass before A5I3
    # quantization, preserving low-coverage amber fringes and a white core.
    heat=gaussian_filter(heat,.85,mode='constant')
    heat[[0,-1],:]=0
    heat[:,[0,-1]]=0
    alpha=np.clip(np.rint(heat*35),0,31).astype('u1')
    index=np.clip(np.rint(heat*8),0,7).astype('u1')
    return ((alpha<<3)|index).tobytes()

def frames():
    # Reconstruct the procedural entrance FireTexture. Both waves rise
    # through a complete number of cycles before the animation wraps.
    y,x=np.indices((64,64))
    h=y/63
    for phase in np.arange(16)*np.pi/8:
        d=x-31.5-(1-h)*(2*np.sin(.18*y+phase)+1.4*np.sin(.3*y+2*phase))
        width=2.4+16*h**1.4
        noise=.12*np.sin(x*.72+y*.37+phase*2)+.08*np.sin(x*1.1-y*.26-phase)+.06*np.cos(x*.34+y*.56+phase*3)
        body=np.exp(-(d/width)**2*1.35)
        heat=(.16+1.12*h+noise)*body*np.clip((1-h)*4.5,0,1)*np.clip(h*6,0,1)
        heat+=np.maximum(0,noise)*np.exp(-(d/(width*1.65))**2)*h
        yield fire(heat)
    torch=AssetLibrary(Path('build/disc/packages')).texture(['NALIFX','SHANEFX','TORCHES2'],64,animate=True)
    assert torch['animation_rate']==10 and len(torch['animation_pixels'])==16
    for pixels in torch['animation_pixels']:
        rgb=np.array(torch['palette_rgb'])[np.frombuffer(pixels,'u1')].reshape(64,64,3)
        yield fire(rgb.max(2)/215)

old=Path('prebuilt/menu72.bin').read_bytes()
# Bound display-list expansion for ID changes across crossed fire surfaces.
import struct
intro=116420+27*4096+1536+4
count,templates,_,vertices,groups,_=struct.unpack_from('<6I',old,intro)
cells=intro+24+24*count+8*vertices+2*4378
runs=cells+28*groups+2*(templates+21373)
for i in range(groups):
    pos=runs+2*struct.unpack_from('<I',old,cells+28*i)[0]
    fire_runs=0
    while struct.unpack_from('<H',old,pos)[0]:
        fmt,n=struct.unpack_from('<HH',old,pos)
        if fmt&31==10:fire_runs+=n
        pos+=4+2*n
    assert fire_runs<=64
font=b''.join(glyphs())
assert len(font)==27*265+95*80
start=116420+27*4096+1536+4+62098*4+45056+1616+6562
assert len(old)-start==143624+131088+206958+40960+5120
# Replace R72's 28 hand-built capitals. Align the new MenuArt to u16.
art=old[:116420-28*105]+font+b'\0'
assert len(art)==128236
Path('prebuilt/menu73.bin').write_bytes(art+old[116420:start]+b''.join(frames())+old[start+32*4096:])

"""Pack the full-height DS TranslatorHUD3 and the proportional MedFont."""
import sys
from pathlib import Path
from PIL import Image, ImageFilter
from math import exp
src=Path(sys.argv[1])/'Source'
frame=Image.open(src/'Unreal/Models/tranhud3.pcx').convert('RGB').crop((0,0,256,136))
frame=frame.resize((256,192),Image.Resampling.BICUBIC)
# Keep the original case crisp while smoothing the reflection on the glass.
blur=frame.filter(ImageFilter.GaussianBlur(2.4))
font=Image.open(src/'Engine/Textures/MedFont.pcx')
glyphs=[]
for y in range(1,41,10):
    xs=[x for x in range(256) if font.getpixel((x,y))==255]
    for a,b in zip(xs,xs[1:]):
        glyphs.append(font.crop((a+1,y,b,y+9)).convert('RGB'))
glyphs=glyphs[:96]
def rgb(c):
    return sum(min(31,round(v*1.35/8))<<(5*i) for i,v in enumerate(c))
def distance(a,b):
    return sum((x-y)**2 for x,y in zip(a,b))
def nearest(c,pal):
    return min(range(len(pal)),key=lambda i:distance(c,pal[i]))
def pack(indices):
    return [sum(v<<(4*i) for i,v in enumerate(indices[j:j+4])) for j in range(0,len(indices),4)]
# Reserve eight inks for the PC gradient on the glass tiles.
glass=[(0,0,0),(5,9,6),(9,19,12),(12,26,15),(16,33,18),(21,42,22),(27,52,27)]
ink=[(63,80,63),(99,108,99),(183,187,183),(119,187,119),(79,187,79),(51,187,51),(27,187,27),(15,187,15)]
metal=[tuple(frame.quantize(15).getpalette()[i:i+3]) for i in range(0,45,3)]
# 4x4 ordered coverage keeps the low-bit gradient from forming hard rings.
bayer=(0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5)
def reflection(x,y):
    light=exp(-((x-29)/20)**2-((y-33)/25)**2)
    green=blur.getpixel((x,y))[1]
    # Fall to the existing glass brightness at the top and left rim.
    edge=min(1.,(x-16)/12,(y-24)/10)
    smooth=edge*edge*(3-2*edge)
    level=min(52,green+smooth*light*max(0,52-green))
    for k in range(1,len(glass)):
        hi=glass[k][1]
        if level<=hi:
            lo=glass[k-1][1]
            return k+int((level-lo)*16>(bayer[(y%4)*4+x%4]+.5)*(hi-lo))
    return len(glass)

tiles=[]
indices=[]
shared={}
for ty in range(24):
    for tx in range(32):
        inside=2<=tx<30 and 3<=ty<21
        writable=inside and (ty<18 or (ty==20 and tx>=22))
        pixels=[]
        for y in range(ty*8,ty*8+8):
            for x in range(tx*8,tx*8+8):
                pixels.append(reflection(x,y) if inside else 1+nearest(frame.getpixel((x,y)),metal))
        data=tuple(pack(pixels))
        if writable or data not in shared:
            index=len(tiles)//16
            if not writable:shared[data]=index
            tiles.extend(data)
        else:index=shared[data]
        # Skip the console, INV tab and both sub-screen maps.
        slot=108+index if index<148 else 384+index-148
        indices.append(slot|((15 if inside else 14)<<12))
print(len(tiles)//16,'unique tiles')
assert len(tiles)//16<=148+600
with Path('source/translator_data.h').open('w') as f:
    def emit(name,values,kind='u16'):
        print('static const '+kind+' '+name+'[]={',file=f)
        for i in range(0,len(values),16):print('    '+','.join(map(str,values[i:i+16]))+',',file=f)
        print('};',file=f)
    emit('tr_metal',[0]+list(map(rgb,metal)))
    emit('tr_glass',[0]+list(map(rgb,glass))+[sum((v>>3)<<(5*i) for i,v in enumerate(c)) for c in ink])
    emit('tr_map',indices)
    emit('tr_pixels',tiles)
    emit('tr_width',[g.width for g in glyphs],'u8')
    emit('tr_glyphs',[v for g in glyphs for v in pack([8+nearest(c,ink) if max(c)>32 else 0 for c in g.crop((0,0,8,9)).getdata()])])

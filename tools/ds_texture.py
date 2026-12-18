"""Convert Unreal screen-blended sprites to DS A5I3 textures.

Unreal's STY_Translucent makes black transparent regardless of palette index.
DS alpha blending approximates that with alpha=max(R,G,B), and unpremultiplied
RGB. The destination attenuation differs for colored light, but black contributes
nothing and edges retain authored intensity instead of becoming opaque black.
"""
from PIL import Image

def translucent_set(textures):
    colors=[];alphas=[]
    for texture in textures:
        for index in texture['pixels']:
            value=texture['palette'][index]
            rgb=[(value>>shift)&31 for shift in (0,5,10)]
            alpha=max(rgb);alphas.append(alpha)
            colors.append(tuple(round(channel*255/alpha) if alpha else 0 for channel in rgb))
    image=Image.new('RGB',(len(colors),1));image.putdata(colors)
    quantized=image.quantize(colors=8,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE)
    raw_palette=quantized.getpalette();palette=[]
    for i in range(8):
        r,g,b=raw_palette[i*3:i*3+3];palette.append((r>>3)|((g>>3)<<5)|((b>>3)<<10))
    # FASTOCTREE can send infrequent bright colours to the black bucket.
    # A5I3 stores opacity independently, so that would paint solid black
    # flecks. Preserve coverage and recover the closest nonblack RGB555.
    visible=[i for i,c in enumerate(palette) if c]
    fallback={}
    indices=bytearray(quantized.tobytes())
    for n,(a,index) in enumerate(zip(alphas,indices)):
        if a and not palette[index]:
            rgb=colors[n]
            if rgb not in fallback:
                if not visible:
                    palette[0]=32767
                    visible.append(0)
                fallback[rgb]=min(visible,key=lambda i:sum(
                    ((palette[i]>>shift & 31)-(c>>3))**2
                    for shift,c in zip((0,5,10),rgb)))
            indices[n]=fallback[rgb]
    encoded=bytes((a<<3)|index for a,index in zip(alphas,indices))
    count=len(textures[0]['pixels'])
    return [encoded[i:i+count] for i in range(0,len(encoded),count)],palette

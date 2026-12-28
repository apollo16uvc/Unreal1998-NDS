"""Pack 64-square PC art into DS 16-color tiles. Reserve index zero for cutouts."""
from PIL import Image
import struct
import numpy as np

def indexed(data,palette,masked=False):
    idx=np.frombuffer(data,dtype=np.uint8)
    colors=np.array(palette,dtype=np.uint16)
    rgb=np.stack([((colors>>j)&31)*8 for j in (0,5,10)],axis=1).astype('uint8')
    img=Image.fromarray(rgb[idx].reshape(-1,64,3))
    q=img.quantize(15 if masked else 16,dither=Image.Dither.NONE)
    pal=[0] if masked else []
    triples=q.getpalette()
    for r,g,b in zip(*[iter(triples)]*3):
        pal.append((r>>3)|((g>>3)<<5)|((b>>3)<<10))
    pixels=np.array(q).flatten()
    if masked:
        pixels+=1
        pixels[idx==0]=0
    return (pixels[::2]|(pixels[1::2]<<4)).tobytes(),(pal+[0]*16)[:16]

def tile(t,masked=False):
    p,c=indexed(t['pixels'],t['palette'],masked)
    assert len(p)==2048
    return p+struct.pack('<16H',*c)

def world_tiles(lib):
    import json
    from pathlib import Path
    names=json.loads(Path('build/campaign/nyleve/bsp_report.json').read_text())['material_names']
    assert len(names)==91
    data=bytearray()
    for i,name in enumerate(names):
        if i in (50,58,59,60,69,86) or 36<=i<=47 and i!=39:
            data+=bytes(2080)
            continue
        try:
            t=lib.texture(name.split('.'),64)
            data+=tile(t)
        except Exception as e:
            print(i,name,e)
            raise
    return data

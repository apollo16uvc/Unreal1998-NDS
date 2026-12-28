"""Verify R89 packed animation boundaries, alpha and atlas placement."""
from pathlib import Path
import re
def check(name,count,alpha,frames):
    data=Path(f'prebuilt/{name}64.bin').read_bytes()
    assert data==Path(f'build/nitrofs/textures/{name}64.bin').read_bytes()
    off=0
    for i in range(count):
        off+=32
        size=4096 if i in alpha else 2048
        images=set()
        for _ in range(frames.get(i,1)):
            pixels=data[off:off+size]
            assert len(pixels)==size
            images.add(pixels)
            off+=size
        assert len(images)==frames.get(i,1),(name,i,len(images))
    assert off==len(data)
check('vortex',100,{19,54,57,66,70,72,73,81,88,97},{41:8,45:8,57:16,70:8,72:8,73:8,98:16})
check('props',25,{1,16},{1:8,16:8})
check('doors',27,set(),{})
rects=re.findall(r'\{([0-9,]+)\}',Path('prebuilt/doors64.h').read_text())
assert len(rects)==55
used=set()
for rect in rects:
    p,x,y,w,h=map(int,rect.split(','))
    assert p<27 and x+w*32<=64 and y+h*32<=64
    for dx in range(w):
        for dy in range(h):
            k=p,x+32*dx,y+32*dy
            assert k not in used
            used.add(k)
print('PASS 100 materials, 25 skins, 9 animated sequences and 55 door patches on 27 pages')

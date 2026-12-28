"""Rebake from PC packages using the Vortex material and patch order."""
from pathlib import Path
from PIL import Image
from game_assets import AssetLibrary
from ds_texture import translucent_set
from ny64 import indexed
import json,struct,sys

def write_tile(out,t,alpha=False,mask=False):
    frames=t.get('animation_pixels',[t['pixels']])
    if alpha:
        frames,pal=translucent_set([dict(t,pixels=f) for f in frames])
        pixels=b''.join(frames)
    else:
        pixels,pal=indexed(b''.join(frames),t['palette'],mask)
    assert len(pixels)==len(frames)*(4096 if alpha else 2048)
    out.write(struct.pack('<16H',*(pal+[0]*16)[:16])+pixels)

def world(lib):
    report=json.loads(Path('build/campaign/vortex/bsp_report.json').read_text())
    with open('prebuilt/vortex64.bin','wb') as out:
        for i,name in enumerate(report['material_names']):
            t=lib.texture(name.split('.'),64,masked=i==8,animate=True)
            n=len(t.get('animation_pixels',[0]))
            assert n==({41:8,45:8,57:16,70:8,72:8,73:8,98:16}.get(i,1))
            write_tile(out,t,report['material_alpha'][i],i==8)

def doors(lib):
    # Half-width and quarter tiles share a palette and one texture ID.
    patches=json.loads(Path('tools/vortex_crops.json').read_text())['patches'][:55]
    pages=[];slots={};layout=[]
    for p in patches:
        x,w,y,h=p['bounds']
        sx,sy=(32 if w<=8 else 64),(32 if h<=8 else 64)
        slot=slots.setdefault((sx,sy),[])
        if not slot:
            page=len(pages)
            pages.append(Image.new('RGB',(64,64)))
            slot.extend((page,u,v) for u in range(0,64,sx) for v in range(0,64,sy))
        page,u,v=slot.pop()
        t=lib.texture(p['reference'].split('.'),256)
        im=Image.frombytes('P',(256,256),t['pixels'])
        im.putpalette([c for rgb in t['palette_rgb'] for c in rgb])
        im=im.convert('RGB')
        tile=Image.new('RGB',(768,768))
        for a in range(3):
            for b in range(3):tile.paste(im,(a*256,b*256))
        ox,oy=x%32*8+256,y%32*8+256
        crop=tile.crop((ox,oy,ox+w*8,oy+h*8)).resize((sx,sy),Image.Resampling.BOX)
        pages[page].paste(crop,(u,v))
        layout.append((page,u,v,sx//32,sy//32))
    with open('prebuilt/doors64.bin','wb') as out:
        for page in pages:
            q=page.quantize(16,dither=Image.Dither.NONE)
            pix=q.tobytes()
            colors=[(r>>3)|((g>>3)<<5)|((b>>3)<<10) for r,g,b in zip(*[iter(q.getpalette())]*3)]
            out.write(struct.pack('<16H',*(colors+[0]*16)[:16]))
            out.write(bytes(a|(b<<4) for a,b in zip(pix[::2],pix[1::2])))
    Path('prebuilt/doors64.h').write_text('#define DOOR_PAGES %d\nstatic const unsigned char door_uv64[][5]={\n'%len(pages)+''.join('    {%d,%d,%d,%d,%d},\n'%p for p in layout)+'};\n')

def props(textures):
    assert len(textures)==25
    with open('prebuilt/props64.bin','wb') as out:
        for i,t in enumerate(textures):
            if i in (1,16):
                assert len(t['animation_pixels'])==8
                out.write(struct.pack('<16H',*t['palette'][:16])+b''.join(t['animation_pixels']))
            else:write_tile(out,t,mask=True)

if __name__=='__main__':
    lib=AssetLibrary(Path(sys.argv[1]))
    world(lib)
    doors(lib)

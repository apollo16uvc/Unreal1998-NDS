"""Decode the indexed PC font sheets using their palette-255 delimiters."""
from PIL import Image

def sheet(path, step):
    image = Image.open(path)
    glyphs = {}
    for y in range(1, image.height, step):
        edges = [x for x in range(image.width) if image.getpixel((x, y)) == 255]
        for a,b in zip(edges,edges[1:]):
            glyphs[chr(32+len(glyphs))] = image.crop((a+1,y,b,y+step-1)).convert('L')
            if len(glyphs)==96:
                return glyphs
    raise ValueError(path)

def export(directory,output):
    small = sheet(directory/'SmallFont.bmp',9)
    medium = sheet(directory/'MedFont.pcx',10)
    with output.open('w') as f:
        f.write('/* Generated from Engine SmallFont and MedFont by export_hud.py. */\n')
        for name,font in [('small',small),('medium',medium)]:
            f.write('static const unsigned char pc_'+name+'[96][8]={\n')
            for g in font.values():
                g=g.crop((0,0,8,8))
                rows=[sum((g.getpixel((x,y))>48)<<x for x in range(8)) for y in range(8)]
                f.write('    {'+','.join(map(str,rows))+'},\n')
            f.write('};\n')
    return small

def label(image,font,x,y,text,colour):
    for ch in text:
        mask=font[ch].crop((0,1,6,8))
        image.paste(colour,(x,y,x+6,y+7),mask)
        x+=6

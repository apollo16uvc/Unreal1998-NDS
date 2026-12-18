"""Pack the original PC HUD artwork for the DS main and sub background engines."""
from pathlib import Path
import struct
import sys
from PIL import Image, ImageDraw
import pc_fonts

source = Path(sys.argv[1]) / 'Source'
textures = source / 'Unreal/Textures'
icons = textures / 'Hud'
output = Path('build/nitrofs/textures')
output.mkdir(exist_ok=True, parents=True)
box = Image.Resampling.BOX

def art(name):
    return Image.open(icons / (name + '.pcx')).convert('RGB')

def rgb15(rgb):
    r,g,b = rgb
    return (r>>3) | ((g>>3)<<5) | ((b>>3)<<10)

def weapon_icon(stem, skin):
    """Render a fixed side view of the original pickup mesh at build time."""
    import numpy as np
    models=source/'Unreal/Models'
    files={p.name.lower():p for p in models.iterdir()}
    data=files['data55.3d' if stem=='stinger' else stem+'_d.3d'].read_bytes()
    anim=files['aniv55.3d' if stem=='stinger' else stem+'_a.3d'].read_bytes()
    faces,vertices=struct.unpack_from('<HH',data)
    def signed(n,bits):
        return n-(1<<bits) if n&(1<<(bits-1)) else n
    points=[]
    for (v,) in struct.iter_unpack('<I',anim[4:4+vertices*4]):
        x,y,z=signed(v&2047,11),signed((v>>11)&2047,11),2*signed(v>>22,10)
        points.append((-y+.28*x,-z+.13*y+.21*x,x))
    pts=np.array(points)
    # Choose the long horizontal side of the weapon, viewed slightly from above.
    if np.ptp(pts[:,0])<np.ptp(pts[:,2]):
        pts[:,0],pts[:,2]=pts[:,2].copy(),-pts[:,0].copy()
    pts[:,:2]-=pts[:,:2].min(axis=0)
    pts[:,:2]*=min(88/max(1,np.ptp(pts[:,0])),48/max(1,np.ptp(pts[:,1])))
    pts[:,:2]+=(np.array((96,56))-pts[:,:2].max(axis=0))/2
    tex=np.asarray(Image.open(files[skin+'.pcx']).convert('RGB'))
    canvas=np.zeros((56,96,4),dtype='uint8')
    depth=np.full((56,96),-np.inf)
    for f in range(faces):
        rec=struct.unpack_from('<3HBB6BBB',data,48+16*f)
        if rec[3]&15 in (2,8):continue
        pos=pts[list(rec[:3])]
        left,top=np.maximum(pos[:,:2].min(axis=0).astype(int),0)
        right,bottom=np.minimum(np.ceil(pos[:,:2].max(axis=0)).astype(int)+1,(96,56))
        yy,xx=np.mgrid[top:bottom,left:right]
        (ax,ay),(bx,by),(cx,cy)=pos[:,:2]
        det=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
        if abs(det)<.001:continue
        a=((by-cy)*(xx+.5-cx)+(cx-bx)*(yy+.5-cy))/det
        b=((cy-ay)*(xx+.5-cx)+(ax-cx)*(yy+.5-cy))/det
        w=np.stack((a,b,1-a-b),axis=-1)
        z=w@pos[:,2]
        old=depth[top:bottom,left:right]
        mask=(w.min(axis=-1)>=0)&(z>old)
        uv=(w@np.array(rec[5:11]).reshape(3,2)).astype(int).clip(0,255)
        area=canvas[top:bottom,left:right]
        area[mask,:3]=tex[uv[:,:,1][mask]*tex.shape[0]//256,uv[:,:,0][mask]*tex.shape[1]//256]
        area[mask,3]=255;old[mask]=z[mask]
    return Image.fromarray(canvas).resize((48,28),box)

def model_thumbnail(stem,skin,size):
    render=weapon_icon(stem,skin)
    render=render.crop(render.getbbox())
    render.thumbnail(size,Image.Resampling.LANCZOS)
    # The pickup skins are unlit diffuse art. Lift dark texels so silhouettes
    # retain detail after the DS palette conversion at stylus-button size.
    lit=render.convert('RGB').point([round(255*(v/255)**0.57) for v in range(256)]*3)
    lit.putalpha(render.getchannel('A'))
    return lit

# Original large green Canvas font and UnrealHUD's low-value red variant.
# PCX glyphs have one blue separator around each 16 x 32 cell.
from PIL import ImageEnhance, ImageOps
def numerals(path,x,y):
    sheet=Image.open(path).convert('RGB')
    return [sheet.crop((x+17*i,y,x+17*i+16,y+32)) for i in range(10)]
large=numerals(source/'Engine/Textures/LargeFont.pcx',1,34)
warning=numerals(textures/'LRGRED.PCX',33,1)
rack=art('halfhud')
item_art=['i_tran','i_flare','i_flash','i_bigf','i_boots','i_scuba','i_seed',
          'i_invis','i_damp','i_amp','i_force','i_voice','i_suit']

# A 24-pixel badge and 40-pixel readout fit each 64-pixel instrument.
# Keep the PC bronze rim at native scale and recess the number field.
bronze=art('i_blank')
def plate(width):
    img=bronze.resize((width,32),box)
    d=ImageDraw.Draw(img)
    d.line((0,0,width-1,0),'#917957')
    d.line((0,1,width-1,1),'#403527')
    d.line((0,30,width-1,30),'#5f503a')
    d.line((0,31,width-1,31),'#0c0907')
    return img
def badge(name,inactive=False):
    base=plate(24)
    icon=art(name).crop((2,2,30,30)).resize((22,24),Image.Resampling.LANCZOS)
    if inactive:
        icon=ImageOps.colorize(icon.convert('L'),'#110e0a','#a89470')
    base.paste(icon,(1,4))
    return base
well=plate(40)
well.paste(ImageEnhance.Brightness(well.crop((1,2,39,30))).enhance(.50),(1,2))
d=ImageDraw.Draw(well)
d.line((0,2,0,29),'#100d09')
d.line((39,1,39,30),'#100d09')
standby=well.copy()
d=ImageDraw.Draw(standby)
for x in (8,22):
    d.rectangle((x,15,x+9,18),'#0a0906')
    d.rectangle((x,14,x+9,16),'#6b573c')
    d.line((x,14,x+9,14),'#aa9368')
parts={'well':[well], 'standby':[standby], 'health':[badge('i_health')], 'armor':[badge('i_armor')],
       'kevlar':[badge('i_kevlar')], 'unarmored':[badge('i_armor',True)],
       'disp':[badge('i_disp')], 'empty':[badge('i_blank')],
       'reticle':[art('chair1')], 'mag_icon':[badge('i_shell')]}
overlays={}
for name,file in [('tiny','tinyfont.pcx'),('white','TINYFON3.PCX'),('red','TINYFON2.PCX')]:
    font=Image.open(textures/file).convert('RGB')
    digits=[]
    for n in range(10):
        x,y=(37+6*n,1) if n<4 else (1+6*(n-4),9)
        digits.append(font.crop((x,y,x+5,y+7)))
    overlays[name]=digits
# The PC samples the first four columns and the first h rows of HudGreenAmmo.
bars=[]
meter=art('greenammo').convert('L')
for h in range(1,17):
    intensity=meter.crop((0,0,4,h))
    r,g=(255-h*30,min(255,h*30+40)) if h<8 else (0,255)
    bars.append(Image.merge('RGB',(intensity.point(lambda p:p*r//255),
                intensity.point(lambda p:p*g//255),Image.new('L',(4,h)))))
samples=[im for group in [*parts.values(),*overlays.values(),bars,large,warning] for im in group]+[rack]
# Quantize actual artwork texels, without adding blank swatch padding.
swatch=Image.new('RGB',(sum(im.width*im.height for im in samples),1))
swatch.putdata([pixel for im in samples for pixel in im.get_flattened_data()])
pal=swatch.quantize(colors=255,dither=Image.Dither.NONE)
colors=[0]+[rgb15(pal.getpalette()[i:i+3]) for i in range(0,765,3)]
from functools import lru_cache
@lru_cache(None)
def status_index(rgb):
    target=rgb15(rgb)
    def distance(i):
        return sum(((colors[i]>>shift&31)-(target>>shift&31))**2 for shift in (0,5,10))
    return min(range(1,256),key=distance)
tiles=bytearray(64)
defines=[]
for name,group in parts.items():
    defines.append(f'#define STATUS_{name.upper()} {len(tiles)//64}')
    if name=='mag_icon':common_bytes=len(tiles)
    for im in group:
        for ty in range(0,im.height,8):
            for tx in range(0,im.width,8):
                region=(tx,ty,tx+8,ty+8)
                for rgb in im.crop(region).get_flattened_data():
                    tiles.append(0 if name=='reticle' and rgb==(0,0,0) else status_index(rgb))
# Only the three numeral fields and the ten-column rack are writable.
(output/'hud-pickups.bin').unlink(missing_ok=True)
work_bytes=(3*20+32)*64
assert len(tiles)+work_bytes<=14336
(output/'hud.bin').write_bytes(tiles[:common_bytes])
(output/'mag-hud.bin').write_bytes(tiles[common_bytes:])
defines.extend([f'#define STATUS_BYTES {common_bytes}',f'#define STATUS_MAG_BYTES {len(tiles)-common_bytes}',f'#define STATUS_WORK_BYTES {work_bytes}'])
def indices(name,data):
    defines.append('static const unsigned char status_'+name+'[]={'+','.join(map(str,data))+'};')
indices('bars',[status_index(c) for im in bars for c in im.get_flattened_data()])
for name,glyphs in [('large',large),('warning',warning)]:
    indices(name,[0 if c==(0,0,0) else status_index(c) for im in glyphs for c in im.get_flattened_data()])
indices('rack',[status_index(c) for c in rack.get_flattened_data()])
for name,group in overlays.items():
    indices(name,[0 if c==(0,0,0) else status_index(c) for im in group for c in im.get_flattened_data()])

# The sub BG has its own 256-colour palette. Use the original RGB pickup
# art, with a separate selection marker so equipping never tints a skin.
panel='#211d16'
screen=Image.new('RGB',(256,192),'#100f0d')
# Etched aim guide. Mirror one 16 x 16 quadrant using BG flip bits.
# Align the inscriptions with character rows to leave room for every item.
pad=Image.new('RGB',(8,8))
brush=[(17,16,13),(20,18,14),(22,20,16),(15,14,12)]
for y in range(8):
    for x in range(8):
        pad.putpixel((x,y),brush[(y+x//4)%4 if y%2==0 else (3 if y%4==1 else 0)])
for y in range(0,104,8):
    for x in range(0,256,8):screen.paste(pad,(x,y))
draw=ImageDraw.Draw(screen)
pc_fonts.export(source/'Engine/Textures',Path('source/pc_font_data.h'))
# MedFont cells have a blue palette-255 separator and a dark drop shadow.
# Retain the source gradient and compact each caption into its touch cell.
sheet=Image.open(source/'Engine/Textures/MedFont.pcx')
medium={}
for y in range(1,41,10):
    edges=[x for x in range(sheet.width) if sheet.getpixel((x,y))==255]
    for a,b in zip(edges,edges[1:]):
        medium[chr(32+len(medium))]=sheet.crop((a+1,y,b,y+9)).convert('RGB')

def med_label(image,x,y,text,advance=8):
    for ch in text:
        glyph=medium[ch]
        mask=glyph.convert('L').point(lambda n:255 if n>45 else 0)
        bounds=mask.getbbox()
        if bounds:
            cell=glyph.crop(bounds)
            width=min(cell.width,advance-1)
            if width<cell.width:
                cell=cell.resize((width,cell.height),Image.Resampling.BOX)
                # Preserve one-pixel stems when seven columns fit into five.
                for v in range(cell.height):
                    for u in range(width):
                        r,g,b=cell.getpixel((u,v))
                        if g>53 and g<170:
                            cell.putpixel((u,v),(min(210,r*175//g),175,min(210,b*175//g)))
            alpha=cell.convert('L').point(lambda n:255 if n>40 else 0)
            image.paste(cell,(x+(advance-width)//2,y+bounds[1]-1),alpha)
        x+=advance
guide='#75603f'
brass='#bf9c5e'
draw.line((2,7,2,2,7,2),fill=guide)
draw.line((4,7,4,4,7,4),fill=brass)
draw.line((8,47,31,47),fill=guide)
draw.line((8,44,8,47),fill=brass)
draw.line((24,44,24,47),fill=guide)
draw.arc((115,35,140,60),180,270,fill=brass)
draw.arc((117,37,138,58),180,270,fill=guide)
draw.line((112,47,121,47),fill=brass)
draw.line((127,32,127,41),fill=brass)
draw.line((126,47,127,46),fill='#e8cc8a')
# Keep only the upper-left quarter. The other three use the same tiles.
for x in range(0,256,8):screen.paste(pad,(x,48))
draw.rectangle((0,104,255,119),fill='#30281d')
draw.line((0,104,255,104),fill='#957e52')
draw.line((0,106,255,106),fill='#19140e')
draw.line((0,119,255,119),fill='#594c35')
med_label(screen,3,109,'WEAPONS')
med_label(screen,99,109,'ITEMS')
for y in (120,144,168):
    for x in range(0,256,32):
        draw.rectangle((x,y,x+31,y+23),fill='#17150f',outline='#30281d')
        draw.line((x,y,x+31,y),fill='#080705')
        draw.line((x,y,x,y+23),fill='#080705')
weapons=[('dgunlo','dgun'),('pislow','pistol'),('stinger','spikegun'),('tazlo','asmd'),
         ('epick','eightbal'),('flakpi','flak'),('rapick','razor'),('napick','brifle'),
         ('ripick','rifle'),('minipi','smini')]
names=['Disp','Mag','Sting','ASMD','8Ball','Flak','Razor','Bio','Rifle','Mini',
       'Trans','Flare','Flash','Beam','Boots','Scuba','Seed','Invis','Damp','Amp','Field','Voice','Toxin']
buttons=[model_thumbnail(*w,(29,16)) for w in weapons]
# Trim the PC icon's ornamental border and use the whole icon area.
buttons.extend(art(name).crop((2,2,30,30)).resize((19,17),Image.Resampling.LANCZOS) for name in item_art)
def vibrant(im):
    color=ImageEnhance.Color(im.convert('RGB')).enhance(1.40)
    if im.mode=='RGBA': color.putalpha(im.getchannel('A'))
    return color
cards=[]
# Pixel font kept at native resolution for short, readable names.

for i,(icon,name) in enumerate(zip(buttons,names)):
    card=Image.new('RGB',(32,24),panel)
    d=ImageDraw.Draw(card)
    d.line((31,0,31,23),fill='#080705')
    icon=vibrant(icon)
    if name=='Flare':
        icon=icon.resize((16,17),Image.Resampling.LANCZOS)
    card.paste(icon,(0 if name=='Flare' else (31-icon.width)//2,(17-icon.height)//2),icon if icon.mode=='RGBA' else None)
    # The first weapon tile is reserved for the selection arrow.
    if i<10 and len(name)>4:
        name={'Sting':'Stng','8Ball':'8Bal','Razor':'Razr','Rifle':'Rifl'}[name]
    med_label(card,8 if i<10 else (32-6*len(name))//2,16,name,6)
    cards.append(card)

footer=Image.new('RGB',(88,8),panel)
for n in range(10):
    med_label(footer,n*8,0,str(n))
ImageDraw.Draw(footer).polygon([(81,1),(85,4),(81,7)],fill='#fff5a2')
# Give silhouette and caption colours their proportional share of the palette,
# independent of the large flat aim surface.
swatch=Image.new('RGB',(32,24*len(cards)+32),panel)
for n,card in enumerate(cards):swatch.paste(card,(0,24*n))
swatch.paste(screen.crop((0,104,32,120)),(0,24*len(cards)))
swatch.paste(screen.crop((0,120,8,128)),(24,24*len(cards)+16))
swatch.paste(footer.crop((64,0,88,8)),(0,24*len(cards)+16))
swatch.paste(screen.crop((110,72,142,80)),(0,24*len(cards)+24))
swatch.paste(screen.crop((112,32,128,48)),(8,24*len(cards)+8))
pal=swatch.quantize(colors=253,dither=Image.Dither.NONE)
touch_pal=[0]+[rgb15(pal.getpalette()[i:i+3]) for i in range(0,759,3)]+[rgb15((52,60,65)),32767]
tile_data=[]
unique={}
def tiled(im,quantity_meter=False):
    indexed=im.quantize(palette=pal,dither=Image.Dither.NONE)
    result=[]
    for y in range(0,im.height,8):
        for x in range(0,im.width,8):
            px=indexed.crop((x,y,x+8,y+8)).tobytes()
            data=bytes(min(253,n+1) for n in px)
            # Each consumable owns its meter scanline. Other rows and icons
            # may share tiles; never write a line into a deduplicated tile.
            private=quantity_meter and y==8
            if private or data not in unique:
                idx=len(tile_data)
                tile_data.append(data)
                if not private:unique[data]=idx
            else:idx=unique[data]
            result.append(idx)
    return result
tilemap=tiled(screen)
for y in range(6):
    for x in range(16):
        t=tilemap[y*32+x]
        tilemap[y*32+31-x]=t | 0x400
        if y>=4:
            tilemap[(11-y)*32+x]=t | 0x800
            tilemap[(11-y)*32+31-x]=t | 0xc00
for x in (0,31):
    tilemap[12*32+x]=tilemap[x]|0x800
for x in range(32):
    tilemap[8*32+x]=tilemap[32+x]
*digits,selected=tiled(footer)
slot_tiles=[tiled(card,quantity_meter=i>len(weapons)) if i!=1 else [] for i,card in enumerate(cards)]
common_tiles=len(tile_data)
slot_tiles[1]=tiled(cards[1])
defines.extend([f'#define TOUCH_MAG_BYTES {(len(tile_data)-common_tiles)*64}',f'#define TOUCH_SELECTED {selected}'])
assert len(tile_data)<=320, f'{len(tile_data)} tiles exceed free space in sub BG bank H'
(output/'touch.bin').write_bytes(b''.join(tile_data)[:common_tiles*64])
(output/'mag-touch.bin').write_bytes(b''.join(tile_data)[common_tiles*64:])
def array(name,data):
    return 'static const unsigned short '+name+'[] __attribute__((aligned(4)))={'+','.join(map(str,data))+'};\n'
Path('build/hud_assets.h').write_text('\n'.join(defines)+'\n'+array('status_palette',colors)+array('touch_palette',touch_pal)+
    array('touch_map',tilemap)+array('touch_buttons',[t for button in slot_tiles for t in button])+array('touch_digits',digits)+f'#define TOUCH_TILE_BYTES {common_tiles*64}\n')

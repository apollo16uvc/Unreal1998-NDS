"""Rebake the weapon skins and original UV crops against existing DS palettes."""
from pathlib import Path
import json,re,sys
from PIL import Image
from mesh_assets import mesh
from game_assets import AssetLibrary
lib=AssetLibrary(Path(sys.argv[1]))
p=lib.package('UnrealI')
patches=json.loads(Path(sys.argv[2]).read_text())['patches'][55:]
header=Path('build/weapons.h').read_text()
data=bytearray()
for i,name in enumerate(('DPistol','AutoMagR')):
    m=mesh(p,p.find([name],'Mesh'),reduce=False)
    skin=p.texture(m['textures'][1],64)
    pal=list(map(int,re.search('weapon_%d_palette.*?= [{]([^}]+)'%i,header)[1].strip(',').split(',')))
    assert pal==skin['palette']
    data+=skin['pixels']
assert len(patches)==11
t=p.texture(p.find(['Skins','DPistol1'],'Texture'),256)
im=Image.frombytes('P',(256,256),t['pixels'])
im.putpalette([c for rgb in t['palette_rgb'] for c in rgb])
rgb=im.convert('RGB')
for patch in patches:
    assert patch['reference']=='UnrealI.Skins.DPistol1'
    x,w,y,h=[v*8 for v in patch['bounds']]
    assert x>=0 and y>=0 and x+w<=256 and y+h<=256
    data+=rgb.crop((x,y,x+w,y+h)).resize((64,64),Image.Resampling.BOX).quantize(palette=im,dither=Image.Dither.NONE).tobytes()
assert len(data)==13*4096
Path('prebuilt/weapon64.bin').write_bytes(data)

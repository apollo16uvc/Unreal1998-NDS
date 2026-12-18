"""Import original animated effects with black-keyed, per-pixel DS alpha."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import json,pathlib,sys
from game_assets import AssetLibrary
from ds_texture import translucent_set
library=AssetLibrary(sys.argv[1]);out=['/* Generated original A5I3 effect textures. */'];report={}
upload=bytearray()
sets=[('explosion','MainEffect','e1_a'),('blue','DispExpl','dseb_A'),('smoke','SmokeGray','sp_A'),('smoke_alt','SmokeGray','sp1_A'),('blast_alt','MainEffect','e2_a')]
for label,group,prefix in sets:
    package=library.package('UnrealI')
    first=package.find([group,prefix+'00'],'Texture')
    textures=[package.texture(index) for index in package.animation_chain(first)]
    out.append(f'#define {label.upper()}_FRAMES {len(textures)}')
    pixels,palette=translucent_set(textures)
    out.append(f'#define {label.upper()}_TEXTURE_OFFSET {len(upload)}')
    upload.extend(b''.join(pixels));out.append('#ifndef ARM9')
    out.append(f'static const unsigned char {label}_pixels[][{TEXTURE_TEXELS}] __attribute__((aligned(4)))={{'+','.join('{'+','.join(map(str,p))+'}' for p in pixels)+'};')
    out.append('#endif')
    out.append(f'static const unsigned short {label}_palette[8] __attribute__((aligned(4)))={{'+','.join(map(str,palette))+'};')
    black=sum(t['palette'][p]==0 for t in textures for p in t['pixels'])
    zero=sum((p>>3)==0 for frame in pixels for p in frame)
    assert black==zero
    report[label]=dict(frames=len(textures),source=group+'.'+prefix,source_width=textures[0]['width'],black_pixels=black,transparent_pixels=zero,format='A5I3')
upload_dir=pathlib.Path('build/nitrofs/textures');upload_dir.mkdir(parents=True,exist_ok=True)
(upload_dir/'effects.bin').write_bytes(upload)
pathlib.Path('build/vortex_effects.h').write_text('\n'.join(out)+'\n')
pathlib.Path('build/vortex_effect_report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

"""Preserve the authored 128x128 duct-metal grain within the DS VRAM budget."""
import json,pathlib,struct,sys
from PIL import Image
from export_bsp import property_reader,Reader
from game_assets import AssetLibrary
library=AssetLibrary(sys.argv[1]);out=['/* Generated original detail texture content. */','#include "texture_detail.h"'];entries=[];report=[]
for map_index,folder in enumerate(['vortex','nyleve']):
    report_path=pathlib.Path('build/campaign')/folder/'bsp_report.json'
    data=json.loads(report_path.read_text())
    for material,name in enumerate(data['material_names']):
        if name.lower()!='playrshp.base.blakm_31' or data['material_alpha'][material]:continue
        original=library.texture(name.split('.'),128)
        assert original['width']==128 and original['height']==128
        low=library.texture(name.split('.'),32)
        assert original['palette']==low['palette']
        owner=library.package('PlayrShp');index=owner.find(['Base','Blakm_31'],'Texture')
        props,_=property_reader(owner.exports[index-1],owner.names)
        detail_ref=owner.reference(Reader(props['DetailTexture']).index())
        detail_owner=library.package(detail_ref[0]);detail_index=detail_owner.find(detail_ref[1:],'Texture')
        detail_props,_=property_reader(detail_owner.exports[detail_index-1],detail_owner.names)
        detail_scale=struct.unpack('<f',detail_props['DrawScale'])[0]
        detail=library.texture(detail_ref,256)
        colors=[]
        for y in range(128):
            for x in range(128):
                base=original['palette_rgb'][original['pixels'][y*128+x]]
                u=int((x+.5)/detail_scale)%256;v=int((y+.5)/detail_scale)%256
                grain=detail['palette_rgb'][detail['pixels'][v*256+u]]
                colors.append(tuple(min(255,round(a*b/128)) for a,b in zip(base,grain)))
        image=Image.new('RGB',(128,128));image.putdata(colors)
        indexed=image.quantize(colors=256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE)
        rgb=indexed.getpalette();palette=[(rgb[i]>>3)|((rgb[i+1]>>3)<<5)|((rgb[i+2]>>3)<<10) for i in range(0,768,3)]
        original=original|dict(pixels=indexed.tobytes(),palette=palette)
        # UVs are stored for the 32x32 baseline; the hardware path scales them.
        rom=pathlib.Path('build/campaign')/folder/('Vortex2.uds' if map_index==0 else 'NyLeve.uds')
        raw=rom.read_bytes();header=struct.unpack_from('<32I',raw);chunks={}
        for n in range(header[3]):
            kind,offset,count,stride=struct.unpack_from('<4I',raw,128+n*16);chunks[kind]=(offset,count,stride)
        mat_offset=chunks[6][0];uv_offset=chunks[5][0]
        for triangle in range(header[4]):
            if raw[mat_offset+triangle]==material:
                assert all(-32768<=value*4<=32767 for value in struct.unpack_from('<6h',raw,uv_offset+triangle*12))
        mover_offset,mover_count,mover_stride=chunks[15]
        for triangle in range(mover_count):
            at=mover_offset+triangle*mover_stride
            if raw[at+32]==material:
                assert all(-32768<=value*4<=32767 for value in struct.unpack_from('<6h',raw,at+18))
        label=f'detail_{map_index}_{material}'
        out.append(f'static const unsigned char {label}[16384] __attribute__((aligned(4)))={{'+','.join(map(str,original['pixels']))+'};')
        out.append(f'static const unsigned short {label}_palette[256] __attribute__((aligned(4)))={{'+','.join(map(str,original['palette']))+'};')
        entries.append('{'+f'{map_index},{material},128,{label},{label}_palette'+'}')
        report.append(dict(map=folder,material=material,texture=name,size=128,extra_vram=15360,detail_texture=".".join(detail_ref),detail_scale=detail_scale,detail_mode="Baked modulation; no distance fade"))
out.append('static const TextureDetail texture_details[]={'+','.join(entries)+'};\n#define TEXTURE_DETAIL_COUNT '+str(len(entries)))
pathlib.Path('build/texture_details.h').write_text('\n'.join(out)+'\n')
pathlib.Path('build/texture_detail_report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

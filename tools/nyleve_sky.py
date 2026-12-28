"""Rebake the high-detail sky using the PC material names and BSP UV scale."""
from pathlib import Path
import gzip, hashlib, json, struct, sys
from game_assets import AssetLibrary, Package
from export_bsp import properties
from ds_texture import translucent_set

def indexed_sky(t, count, masked):
    # Dither colour only. The original black-key mask stays binary.
    import numpy as np
    from PIL import Image
    idx=np.frombuffer(t['pixels'],dtype=np.uint8).reshape(128,128)
    visible=(idx!=0) if masked else np.ones_like(idx,dtype=bool)
    rgb=np.array(t['palette_rgb'],dtype=np.uint8)[idx]
    samples=Image.fromarray(rgb[visible].reshape(-1,1,3))
    pal=samples.quantize(colors=count-int(masked),dither=Image.Dither.NONE)
    colors=pal.getpalette()
    triples=list(zip(*[iter(colors)]*3))[:count-int(masked)]
    # Fill unused entries with a real colour to avoid a spurious black bucket.
    pal.putpalette(colors[:3*len(triples)]+list(triples[0])*(256-len(triples)))
    q=np.asarray(Image.fromarray(rgb).quantize(palette=pal)).copy()
    q[q>=len(triples)]=0
    q[visible]+=int(masked)
    q[~visible]=0
    values=([0] if masked else [])+[(r>>3)|((g>>3)<<5)|((b>>3)<<10) for r,g,b in triples]
    bits=2 if count==4 else 4
    pixels=np.bitwise_or.reduce([q[:,j::8//bits]<<(bits*j) for j in range(8//bits)])
    if masked:
        assert np.array_equal(q!=0,visible)
    return struct.pack('<%dH'%count,*(values+[0]*(count-len(values))))+pixels.tobytes()

def bake(pc, path):
    library=AssetLibrary(path)
    materials=json.loads(Path('build/campaign/nyleve/bsp_report.json').read_text())['material_names']
    data=bytearray()
    for i in [36,37,38,40,41,42,43,44,45,46,47]:
        size=128
        t=library.texture(materials[i].split('.'),size,masked=42<=i<=46)
        if i in (38,41,47):
            frames,pal=translucent_set([t])
            data+=struct.pack('<8H',*pal)+frames[0]
        else:
            data+=indexed_sky(t,16 if i==40 else 4,42<=i<=46)
    assert len(data)==84*1024+136
    raw=Path('build/nitrofs/maps/nyleve.uds').read_bytes()
    Path('prebuilt/nyleve.sky.gz').write_bytes(gzip.compress(hashlib.sha256(raw).digest()+data,mtime=0))
    # Export slots are stable only with this precise map. Include the
    # export number too, so no skill mask can attach to an unrelated actor.
    level=Package(pc)
    off,n,stride=next((o,n,s) for k,o,n,s in struct.iter_unpack('<4I',raw[128:128+16*struct.unpack_from('<I',raw,12)[0]]) if k==12)
    masks=[]
    for slot in range(n):
        export=struct.unpack_from('<H',raw,off+slot*stride+18)[0]
        p=properties(level.exports[export-1],level.names)
        mask=sum(1<<j for j in range(4) if p.get('bDifficulty'+str(j),bytes([1]))[0])
        if mask!=15:masks.append('    {%d,%d,%d},'%(slot,export,mask))
    Path('prebuilt/nyleve_skill.h').write_text('/* slot, export, enabled difficulties */\n'+'\n'.join(masks)+'\n')

if __name__=='__main__':bake(Path(sys.argv[1]), Path(sys.argv[2]))

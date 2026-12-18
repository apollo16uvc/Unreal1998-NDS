"""Pack map-local animation frames in NitroFS. Frame zero lives in the map."""
import json
from pathlib import Path
entries=[]
frames=bytearray()
for map_id,folder in enumerate(('vortex','nyleve')):
    root=Path('build/campaign')/folder
    animations=json.loads((root/'bsp_report.json').read_text())['procedural_animations']
    local=bytearray()
    for a in animations:
        assert 1<=a['frames']<=16
        entries.append((map_id,a['material'],a['frames'],a['rate'],len(frames)+len(local)))
        local.extend(bytes((a['frames']-1)*1024))
    if local:
        data=(root/'animation.bin').read_bytes()
        assert len(data)==len(local)
        frames.extend(data)
Path('build/nitrofs/textures/map-frames.bin').write_bytes(frames)
Path('build/procedural_textures.h').write_text('#include "procedural_texture.h"\nstatic const ProceduralTexture procedural_textures[]={'+','.join('{'+','.join(map(str,row))+'}' for row in entries)+'};\n#define PROCEDURAL_TEXTURE_COUNT '+str(len(entries))+'\n')

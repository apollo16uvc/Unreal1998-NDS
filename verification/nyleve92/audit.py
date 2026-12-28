"""From the project root run python3 qa/audit.py MAP PACKAGES ENGINE."""
import gzip,sys,runpy
from pathlib import Path
sys.path.insert(0,"tools")
import nyleve_pack

def audit(geometries, meshes, instances, textures, actors):
    content=gzip.decompress(Path('prebuilt/nyleve.models.gz').read_bytes())[32:]
    masked={m for g in geometries.values() for m,f in zip(g['materials'],g['flags']) if f&4}
    count=0
    for i in sorted(masked):
        data=content[i*2080:i*2080+2048]
        mask=[(byte>>shift)&15==0 for byte in data for shift in (0,4)]
        source=[v==0 for v in textures[i]['pixels']]
        assert len(source)==4096 and mask==source, textures[i]['name']
        count+=sum(mask)
        print(i, textures[i]['name'],sum(mask))
    print(len(masked),'masked skins,',count,'transparent texels confirmed')

nyleve_pack.pack=audit
sys.argv[1:1]=['--nyleve']
runpy.run_path("tools/export_vortex_meshes.py",run_name="__main__")

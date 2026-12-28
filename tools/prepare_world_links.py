"""Stage exact strip tables. Run with --bake to regenerate after editing a map."""
from pathlib import Path
import hashlib, os, subprocess, sys
root=Path(__file__).resolve().parents[1]
os.chdir(root)
maps=Path('build/nitrofs/maps')
bake='--bake' in sys.argv
if bake:
    subprocess.run([os.environ.get('HOST_CC','cc'),'-O2','-Isource','tools/bake_world_links.c',
                    'source/map_file.c','-o','build/bake_world_links'],check=True)
for name in ('vortex','nyleve'):
    if len(sys.argv)>1 and not bake and name!=sys.argv[1]:continue
    geometry=maps/(name+'.uds')
    lighting=maps/(name+'.lit')
    target=maps/(name+'.links')
    cache=Path('prebuilt')/(name+('86.links' if name=='nyleve' else '78.links'))
    digest=hashlib.sha256(geometry.read_bytes())
    if lighting:digest.update(lighting.read_bytes())
    digest.update(Path('source/world_strips.h').read_bytes())
    if bake:
        subprocess.run(['build/bake_world_links',geometry,lighting or '-',target],check=True)
        cache.write_bytes(digest.digest()+target.read_bytes())
    data=cache.read_bytes()
    if data[:32]!=digest.digest():
        raise SystemExit('Strip input changed. Run python3 tools/prepare_world_links.py --bake')
    target.write_bytes(data[32:])

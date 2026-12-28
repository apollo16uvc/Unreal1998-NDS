"""Stage the bake only for the exact world primitive order it was built for."""
from pathlib import Path
import gzip
import hashlib

root = Path(__file__).resolve().parents[1]
import sys

target = Path(sys.argv[1]) if len(sys.argv)>1 else root/'build/nitrofs/maps/vortex.lit'
world = target.with_suffix('.uds')
data = gzip.decompress((root/'prebuilt'/(target.name+'.gz')).read_bytes())
if hashlib.sha256(world.read_bytes()).digest() != data[:32]:
    raise SystemExit(f'Geometry changed. Regenerate {target.name} for {world.name}')
target.write_bytes(data[32:])

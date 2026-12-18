"""Stage the bake only for the exact world primitive order it was built for."""
from pathlib import Path
import gzip
import hashlib

root = Path(__file__).resolve().parents[1]
world = root/'build/nitrofs/maps/vortex.uds'
pack = root/'prebuilt/vortex.lit.gz'
data = gzip.decompress(pack.read_bytes())
if hashlib.sha256(world.read_bytes()).digest() != data[:32]:
    raise SystemExit('Geometry changed. Regenerate with tools/bake_lighting.py Vortex2.unr')
world.with_suffix('.lit').write_bytes(data[32:])

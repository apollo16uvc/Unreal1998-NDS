"""Stage the supplied retail visibility table or regenerate for changed Vortex geometry."""
from pathlib import Path
import gzip
import hashlib
import os
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[1]
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def prepare(force=False):
    maps=root/'build/nitrofs/maps'
    source=maps/'vortex.uds'
    target=maps/'vortex.pvs'
    retail=(sha(source)=='569c3f128e93e50ef86358542cfbdb1acf6c0c19ff27149c917d80c7f24f13be'
            and sha(root/'build/vortex_props.h')=='868897832bf15278304237974615f2d3558a157436ae4b2e3836a3bd1d97ca6c')
    digest='d2eaa2523e9a29a9bbe2aac62779d9b840e9d94f89fa4b2591feaab761fc72db'
    if retail and not force and target.exists() and sha(target)==digest:
        # Keep make from scheduling a Python recipe inside the minimal SDK.
        if target.stat().st_mtime_ns < max(source.stat().st_mtime_ns,
                                           (root/'build/vortex_props.h').stat().st_mtime_ns):
            target.touch()
        return
    with tempfile.TemporaryDirectory(dir=root/'build') as d:
        output=Path(d)/'vortex.pvs'
        if retail and not force:
            output.write_bytes(gzip.decompress((root/'prebuilt/vortex.pvs.gz').read_bytes()))
            if sha(output)!=digest:
                raise ValueError('Visibility data checksum mismatch')
        else:
            tool=Path(d)/'bake_visibility'
            subprocess.run([os.environ.get('HOST_CC','cc'),'-O3','-Isource','-Ibuild',
                            'tools/bake_visibility.c','source/map_file.c','source/scene.c',
                            '-lm','-o',tool],cwd=root,check=True)
            subprocess.run([tool,source,output],cwd=root,check=True)
        output.replace(target)
if __name__=='__main__':
    prepare('--bake' in sys.argv)

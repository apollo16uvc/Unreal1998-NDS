"""Measure DS model submissions on matched approaches. Run in the DS project root."""
import argparse
import ctypes
import gzip
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

def load_map():
    root = Path('build/campaign/vortex')
    names = {a['export_index']: a['name'] for a in json.loads((root / 'actors.json').read_text())['actors']}
    raw = Path('build/nitrofs/maps/vortex.uds').read_bytes()
    chunks = struct.unpack_from('<I', raw, 12)[0]
    directory = struct.iter_unpack('<4I', raw[128:128 + chunks * 16])
    offset, count, stride = next((o, n, s) for tag, o, n, s in directory if tag == 12)
    actors = {}
    for i in range(count):
        fields = struct.unpack_from('<4H3h3H16i', raw, offset + i * stride)
        actors[names[fields[9]]] = fields[1], fields[4:7]
    meshes = json.loads(Path('build/vortex_mesh_report.json').read_text())['meshes']
    return [(m['actor'], *actors[m['actor']]) for m in meshes]

def sight_test(folder):
    source = folder / 'sight.c'
    source.write_text('''#include "map_file.h"
static MapFile map;
int setup(void) { return map_file_load(&map, "build/nitrofs/maps/vortex.uds"); }
int sight(int32_t *from, int32_t *to) {
    SceneHit hit;
    return scene_open(&map.scene, from, 0) && !scene_trace(&map.scene, from, to, &hit);
}
''')
    library = folder / 'sight.so'
    subprocess.run(['cc', '-shared', '-fPIC', '-O2', '-Isource', 'source/scene.c',
                    'source/map_file.c', str(source), '-lm', '-o', str(library)], check=True)
    lib = ctypes.CDLL(str(library))
    if not lib.setup():
        raise RuntimeError('Could not load Vortex collision data')
    vec = ctypes.c_int32 * 3
    return lambda eye, target: bool(lib.sight(vec(*eye), vec(*target)))

def angles(eye, target):
    dx, dy, dz = (v-u for u, v in zip(eye, target))
    return [round(math.atan2(dx, -dz) * 32768 / math.tau),
            round(math.atan2(dy, math.hypot(dx, dz)) * 32768 / math.tau)]

def paths(meshes, sight, cameras):
    for index, (name, flags, target) in enumerate(meshes):
        if flags & 4 or name.startswith(('MaleBody', 'FemaleBody', 'DeadChairMale', 'SkaarjWarrior')):
            continue
        if cameras:
            views = sorted((math.dist(target, c), c) for c in cameras
                           if 280 < math.dist(target, c) < 1500 and sight(c, target))
            if not views:
                continue
            _, eye = views[len(views)//2]
            yaw, pitch = angles(eye, target)
            path = []
            for j in range(24):
                pos = [eye[0]+round(8*math.sin(j*.3)), eye[1], eye[2]]
                if sight(pos, target):
                    path.append(pos + [yaw + (j-12)*52, pitch])
        else:
            if not name.lower().startswith(('dispersionpistol','flare','health','clip','kevlarsuit','bandages','translator')):
                continue
            path = []
            for spoke in range(24):
                angle = math.tau * spoke / 24
                candidate = []
                for distance in range(150, 4900, 110):
                    pos = [target[0]+round(math.cos(angle)*distance), target[1]+106,
                           target[2]+round(math.sin(angle)*distance)]
                    if not sight(pos, target):
                        break
                    candidate.append(pos + angles(pos, target))
                if len(candidate) > len(path):
                    path = candidate
            path.reverse()
        if path:
            yield index, name, path

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rom', default='unreal-ds.nds')
    parser.add_argument('--symbols', type=Path, default=Path('build/symbols.txt'))
    parser.add_argument('--route', type=Path, help='Use a fixed walkthrough telemetry.json.gz for the lateral sweep instead of pickup approaches')
    args = parser.parse_args()
    sys.path.insert(0, str(Path('tools').resolve()))
    from libretro_session import Session
    symbols = {p[3]:int(p[0],16) for line in args.symbols.read_text().splitlines() if len(p:=line.split())==4}
    cameras = []
    if args.route:
        with gzip.open(args.route, 'rt') as stream:
            rows = json.load(stream)
        cameras = list(dict.fromkeys(tuple(x['camera'][:3]) for x in rows[::18] if x['map']==0))
        if not cameras:
            raise RuntimeError('No Vortex cameras in the reference run')
    meshes = load_map()
    with tempfile.TemporaryDirectory() as work:
        probes = list(paths(meshes, sight_test(Path(work)), cameras))
    if not probes:
        raise RuntimeError('No usable views')
    session = Session('tooling/desmume_libretro.so', args.rom, lambda *args:0)
    try:
        for _ in range(160):
            session.step()
        sequence = 0
        drawn = 0
        results = {}
        probe = symbols['renderer_probe']
        for index, name, path in probes:
            visible = []
            for pose in path:
                sequence += 1
                request = struct.pack('<8i', 0x4d495252, *pose, 0, sequence)
                ctypes.memmove(session.ram + probe - 0x02000000, request, len(request))
                for _ in range(90):
                    session.step()
                    ack, epoch = session.read(probe + 32, '2I')
                    if ack == sequence and not epoch % 2 and epoch == session.read(symbols['render_epoch'], 'I')[0]:
                        break
                else:
                    raise RuntimeError(f'No completed renderer snapshot at {name}, pose {sequence}')
                count = session.read(symbols['visible_prop_count'], 'I')[0]
                if count > len(meshes):
                    raise RuntimeError('ROM and symbols disagree on mesh count')
                shown = index in session.read(symbols['visible_props'], f'{len(meshes)}H')[:count]
                visible.append(shown)
                drawn += shown
            results[name] = dict(submitted=sum(visible), views=len(path),
                                 sequence=''.join('+' if v else '.' for v in visible))
        print(json.dumps(dict(submitted=drawn, views=sequence, actors=results), indent=2))
    finally:
        session.close()

if __name__ == '__main__':
    main()

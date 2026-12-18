"""Exercise the two observed UE200 geometry serialization layouts."""
import json
import pathlib
import subprocess
import sys
import tempfile
import struct

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from export_bsp import properties

names = ['None', 'Location', 'Vector', 'Rotation', 'Rotator', 'bHidden']
tagged = bytes([5, 0x83, 1, 0x3a, 2])+struct.pack('<3f', 12, 24, 36)
tagged += bytes([3, 0x3a, 4])+struct.pack('<3i', 0, 16384, 0)+bytes([0])
for flags, prefix in [(0, b''), (0x02000000, bytes(14))]:
    values = properties(dict(flags=flags, data=prefix+tagged), names)
    assert struct.unpack('<3f', values['Location']) == (12, 24, 36)
    assert struct.unpack('<3i', values['Rotation']) == (0, 16384, 0)
    assert values['bHidden'] == b'\x01'
print('PASS: player-start vector/rotator tags, inline booleans, execution-stack prefix')

root = pathlib.Path(__file__).resolve().parents[1]
fixtures = [
    (root.parent/'unreal-engine-reference/Engine/Maps/Entry.unr', 12),
    (root.parent/'unreal-assets/maps/Vortex2.unr', 21848),
    (root.parent/'unreal-assets/maps/NyLeve.unr', 15869),
]
for path, expected in fixtures:
    if not path.exists():
        print('SKIP optional geometry fixture:', path)
        continue
    with tempfile.TemporaryDirectory() as work:
        subprocess.run([sys.executable, str(root/'tools/export_bsp.py'), str(path)],
                       cwd=work, check=True, stdout=subprocess.DEVNULL)
        report = json.loads((pathlib.Path(work)/'build/bsp_report.json').read_text())
        assert report['triangles'] == expected
        header = (pathlib.Path(work)/'build/bsp_data.h').read_text()
        triangle_text = header.split('static const short bsp_triangles[][9] = {\n',1)[1].split('\n};',1)[0]
        lines = triangle_text.splitlines()
        assert len(lines) == expected
        for line in lines:
            values = [int(v) for v in line.strip('{},').split(',')]
            assert len(values) == 9 and all(-32768 <= v <= 32767 for v in values)
        print('PASS geometry:', path.name, expected, 'triangles fit DS vertex format')
        assert report['collision_planes'] > 0 and report['spatial_nodes'] > 0
        if path.name in ('Vortex2.unr','NyLeve.unr'):
            assert report['version']==(61 if path.name=='Vortex2.unr' else 60)
            assert report['movers']==(35 if path.name=='Vortex2.unr' else 23)
            assert report['mover_triangles']==(944 if path.name=='Vortex2.unr' else 420)
            raw=(pathlib.Path(work)/'build'/(path.stem+'.uds')).read_bytes()
            words=struct.unpack_from('<32I',raw)
            chunks={}
            for i in range(words[3]):
                identifier,offset,count,stride=struct.unpack_from('<4I',raw,128+i*16)
                assert offset%4==0 and offset+count*stride<=len(raw)
                chunks[identifier]=(offset,count,stride)
            assert chunks[14][1:]==(report['movers'],176)
            assert chunks[15][1:]==(report['mover_triangles'],34)
            assert chunks[20][1:]==(report['collision_hulls'],20)
            assert chunks[21][1:]==(report['hull_planes'],12)
            assert chunks[22][1:]==(report['collision_planes'],2)
            assert report['collision_hulls']>0 and report['hull_planes']>0
        if path.name == 'Vortex2.unr':
            assert report['collision_planes'] == 8559
            assert report['spatial_nodes'] == 4095 and report['player_starts'] == 5
            assert report['spawn_actor'] == 'PlayerStart5'

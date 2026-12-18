"""Compare the packed Vortex translator strings with a PC map export."""
from pathlib import Path
import gzip
import json
import struct

root = Path(__file__).resolve().parents[1] / 'build'
data = (root / 'nitrofs/maps/vortex.uds').read_bytes()
count = struct.unpack_from('<I', data, 12)[0]
tables = {}
for i in range(count):
    key, start, size, stride = struct.unpack_from('<4I', data, 128 + i * 16)
    tables[key] = start, size, stride

source = root / 'campaign/vortex/actors.json'
if source.exists():
    export = json.loads(source.read_text())
else:
    with gzip.open(root.parent / 'verification/vortex11/actors.json.gz') as reference:
        export = json.load(reference)
actors = {actor['export_index']: actor for actor in export['actors']}
seen = set()
offset, total, stride = tables[12]
actor_record = struct.Struct('<4H3h3H16i')
if stride != actor_record.size:
    raise ValueError(f'Unexpected actor stride {stride}')
for i in range(total):
    actor = actor_record.unpack_from(data, offset + i * stride)
    if actor[0] != 3:
        continue
    index = actor[9]
    props = actors[index]['properties']
    for j, field in enumerate(('Message', 'Hint', 'AltMessage')):
        pos = tables[13][0] + actor[10 + j]
        actual = data[pos:data.index(0, pos)].decode('cp1252')
        expected = props.get(field, {}).get('value', '')
        if actual != expected:
            raise ValueError(f'{index} {field} differs from PC export')
    seen.add(index)
if len(seen) != 12:
    raise ValueError(f'Expected 12 unique Vortex translator actors, found {len(seen)}')
print('PASS translator text, hints and alternate messages for', *sorted(seen))

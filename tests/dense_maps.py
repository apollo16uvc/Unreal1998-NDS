"""Recover dense v2 test fixtures from the two shipped indexed maps."""
from pathlib import Path
import hashlib
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from pack_map_planes import pack


# SHA-256 of the original v2 face and hull plane streams, in logical order.
# A consistent but incorrect index permutation would also survive repacking.
PLANES = {
    'nyleve.uds': (
        '67753e6035bf5bb0ea6c68b11a98f6b5d0eed4b7f39fe030bf5e11cb57a1ebb9',
        'd3f566f0fb7fb249a3640c9f721cd8511f61ced4b13c9be7f7161d9a1cea9c57',
    ),
    'vortex.uds': (
        'f98174f3580ee7ed7670669cf7233745bed95ef3642e09b02ddd5355f88250f3',
        '8da4dfba8390613638ad3ee9c501d7699b3c787f30597088d7a9f06683d03f62',
    ),
}


def expand(name, raw):
    header = list(struct.unpack_from('<32I', raw))
    assert header[1] == 3 and header[2] == len(raw)
    chunks = {}
    for kind, offset, count, stride in struct.iter_unpack('<4I', raw[128:128+16*header[3]]):
        assert kind not in chunks and offset+count*stride <= len(raw)
        chunks[kind] = (stride, raw[offset:offset+count*stride])
    for (kind, lookup), digest in zip(((8, 25), (21, 26)), PLANES[name], strict=True):
        stride, table = chunks[kind]
        width, indices = chunks.pop(lookup)
        assert width == 2
        records = [table[i:i+stride] for i in range(0, len(table), stride)]
        chunks[kind] = stride, b''.join(records[i] for i, in struct.iter_unpack('<H', indices))
        assert hashlib.sha256(chunks[kind][1]).hexdigest() == digest, (name, kind)
    header[1], header[3] = 2, len(chunks)
    dense = bytearray(128+16*len(chunks))
    for i, (kind, (stride, data)) in enumerate(chunks.items()):
        dense.extend(bytes(-len(dense) % (8 if kind == 18 else 4)))
        struct.pack_into('<4I', dense, 128+16*i, kind, len(dense), len(data)//stride, stride)
        dense.extend(data)
    header[2] = len(dense)
    struct.pack_into('<32I', dense, 0, *header)
    assert pack(bytes(dense)) == raw, 'Plane packing did not reproduce the ROM map'
    return dense


if __name__ == '__main__':
    dest = Path('build/test-maps')
    dest.mkdir(exist_ok=True)
    for name in PLANES:
        dense = expand(name, (Path('build/nitrofs/maps') / name).read_bytes())
        (dest / name).write_bytes(dense)
        print('PASS', name, 'dense to indexed byte-for-byte round trip')

"""Index repeated world face and collision planes in the DS resident map."""
import argparse
import pathlib
import struct


def pack(raw):
    header = list(struct.unpack_from('<32I', raw))
    if header[1] != 2:
        raise ValueError('Expected a quad-packed version 2 map')
    chunks = {}
    for kind, offset, count, stride in struct.iter_unpack('<4I', raw[128:128 + 16 * header[3]]):
        chunks[kind] = (stride, raw[offset:offset + count * stride])
    for kind, index_kind in ((8, 25), (21, 26)):
        if kind not in chunks:
            continue
        stride, data = chunks[kind]
        records = [data[i:i + stride] for i in range(0, len(data), stride)]
        unique = dict.fromkeys(records)
        if len(unique) > 65536 or len(unique) * stride + len(records) * 2 >= len(data):
            continue
        indices = {record: i for i, record in enumerate(unique)}
        chunks[kind] = (stride, b''.join(unique))
        chunks[index_kind] = (2, b''.join(struct.pack('<H', indices[r]) for r in records))
    if len(chunks) == header[3]:
        return raw
    header[1] = 3
    header[3] = len(chunks)
    result = bytearray(128 + 16 * len(chunks))
    for i, (kind, (stride, data)) in enumerate(chunks.items()):
        alignment = 8 if kind == 18 else 4
        result.extend(bytes(-len(result) % alignment))
        struct.pack_into('<4I', result, 128 + i * 16, kind, len(result), len(data) // stride, stride)
        result.extend(data)
    header[2] = len(result)
    struct.pack_into('<32I', result, 0, *header)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=pathlib.Path)
    parser.add_argument('destination', type=pathlib.Path)
    args = parser.parse_args()
    args.destination.write_bytes(pack(args.source.read_bytes()))

"""Pack every PC Tentacle pose losslessly in the NyLeve coordinate basis."""
from pathlib import Path
import struct
import sys
from combat127 import poses


def build(src):
    frames = b''.join(poses(src, 'tentcl', (0, 330, 0), .15, ['All'], 'Tentacle', full=True))
    assert len(frames) == 156 * 100 * 6
    # Match the original 8-pose clips before replacing playback.
    clips = [(141,15), (58,10), (78,15), (18,25), (93,30)]
    reference = bytearray()
    for start, count in clips:
        for i in range(8):
            offset = 600 * (start + round(i * (count - 1) / 7))
            reference.extend(frames[offset:offset+600])
    if reference not in Path('build/nitrofs/maps/nyleve.models').read_bytes():
        raise ValueError('Tentacle mesh mismatch')
    # bytes() also checks that the biased coordinates fit without clipping.
    packed = bytes(v + bias for xyz in struct.iter_unpack('<3h', frames)
                   for v, bias in zip(xyz, (125, 122, 64)))
    Path('prebuilt/tentacle136.bin').write_bytes(packed)


if __name__ == '__main__':
    build(Path(sys.argv[1]))

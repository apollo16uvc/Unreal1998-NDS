"""Stage half-rate PCM8 for the DS tracker. The ARM7 scales playback and Oxx."""
from pathlib import Path
import struct

from prepare_sfx import decimate


def convert(data):
    orders, instruments = struct.unpack_from('<HH', data, 32)
    if data[44:48] != b'SCRM' or struct.unpack_from('<H', data, 42)[0] != 2:
        raise ValueError('Expected unsigned S3M samples')
    out = bytearray(data)
    for i in range(instruments):
        at = struct.unpack_from('<H', data, 96 + orders + 2*i)[0] * 16
        if not at or not data[at]:
            continue  # Empty instrument or text
        length, start, end = struct.unpack_from('<III', data, at + 16)
        flags = data[at + 31]
        if data[at] != 1 or data[at + 30] or flags & ~5:
            raise ValueError(f'Instrument {i+1} requires unpacked mono PCM')
        if not length:
            continue
        if flags & 1 and not 0 <= start < end <= length:
            raise ValueError(f'Invalid loop in instrument {i+1}')
        address = (data[at+13] << 20) | (struct.unpack_from('<H', data, at+14)[0] << 4)
        width = 2 if flags & 4 else 1
        limit = address + width*length
        if not address or limit > len(data):
            raise ValueError(f'Truncated instrument {i+1}')
        pcm = bytearray(data[address:limit])
        if width == 2:
            # S3M stores unsigned words, the WAV filter takes signed PCM16.
            pcm[1::2] = bytes(x ^ 128 for x in pcm[1::2])
        result = decimate(pcm, width*8)
        # Keep the original file offsets, orders, pattern data and C2SPD.
        # mmutil packs only the declared frames. The ARM7 halves the final
        # mixer frequency so tracker pitch slides still use original periods.
        out[address:limit] = result + bytes(len(pcm)-len(result))
        out[at+31] = flags & ~4
        struct.pack_into('<III', out, at+16, len(result), start//2, end//2)
    return out


def prepare_music(build):
    target = build / 'music8'
    target.mkdir(exist_ok=True)
    inputs = sorted((build / 'audio').glob('*.s3m'))
    deps = [Path(__file__), Path(__file__).with_name('prepare_sfx.py'), *inputs]
    changed = max(p.stat().st_mtime_ns for p in deps)
    for src in inputs:
        dest = target / src.name
        if not dest.exists() or dest.stat().st_mtime_ns < changed:
            tmp = dest.with_suffix('.tmp')
            tmp.write_bytes(convert(src.read_bytes()))
            tmp.replace(dest)


if __name__ == '__main__':
    prepare_music(Path(__file__).resolve().parents[1] / 'build')

"""Stage the campaign WAVs as half-rate PCM8 for mmutil, keeping inputs intact."""
from array import array
from pathlib import Path
import re
import struct
import sys

# Non-zero taps of the symmetric 41-tap Kaiser half-band filter used for
# the listening test (firwin(41, 0.5, window=('kaiser', 5))). The centre
# tap is at the output instant, so filtering introduces no loop/cue delay.
CENTRE = 0.5002587352980301
SIDE = (0.31670034568030075, -0.10093019739773386, 0.05528828391185702,
        -0.03434017988174492, 0.022023120574074614, -0.01398997323843515,
        0.008556559002481406, -0.004894834339287572, 0.0025089668121477146,
        -0.0010514587726751215)


def decimate(data, bits):
    if bits == 16:
        samples = array('h', data)
        if sys.byteorder != 'little':
            samples.byteswap()
        scale = 1 / 256
    else:
        samples = array('h', (x - 128 for x in data))
        scale = 1
    # Zero extend both edges. Each pair of symmetric taps shares a multiply.
    pad = array('h', [0]) * 19
    x = pad + samples + pad
    result = bytearray()
    for i in range(19, 19 + len(samples), 2):
        value = x[i] * CENTRE
        offset = 1
        for weight in SIDE:
            value += weight * (x[i-offset] + x[i+offset])
            offset += 2
        result.append(max(0, min(255, round(value * scale + 128))))
    return result


def convert(wav):
    if wav[:4] != b'RIFF' or wav[8:12] != b'WAVE':
        raise ValueError('Expected RIFF/WAVE')
    out = bytearray(wav[:12])
    at = 12
    rate = bits = 0
    have_data = False
    while at + 8 <= len(wav):
        tag, size = struct.unpack_from('<4sI', wav, at)
        chunk = bytearray(wav[at+8:at+8+size])
        if len(chunk) != size:
            raise ValueError('Truncated WAV chunk')
        at += 8 + size + size % 2
        if tag == b'fmt ':
            fmt, channels, hz, _, _, bits = struct.unpack_from('<HHIIHH', chunk)
            if fmt != 1 or channels != 1 or bits not in (8, 16) or hz < 2:
                raise ValueError('Expected mono 8- or 16-bit PCM')
            rate = (hz + 1) // 2
            struct.pack_into('<IIHH', chunk, 4, rate, rate, 1, 8)
        elif tag == b'data':
            if not rate or have_data or not size:
                raise ValueError('Expected one PCM chunk after fmt')
            chunk = decimate(chunk, bits)
            have_data = True
        elif tag in (b'smpl', b'cue '):
            if tag == b'smpl':
                struct.pack_into('<I', chunk, 8, round(1e9 / rate))
                count_at, offsets = 28, (44, 48)  # inclusive loop bounds
            else:
                count_at, offsets = 0, (8, 24)  # cue position and sample offset
            count, = struct.unpack_from('<I', chunk, count_at)
            for i in range(count):
                for offset in offsets:
                    pos = offset + 24 * i
                    value, = struct.unpack_from('<I', chunk, pos)
                    struct.pack_into('<I', chunk, pos, value // 2)
        out += struct.pack('<4sI', tag, len(chunk)) + chunk
        if len(chunk) % 2:
            out.append(0)
    if not have_data:
        raise ValueError('Missing WAV data')
    struct.pack_into('<I', out, 4, len(out) - 8)
    return bytes(out)


def prepare(build):
    target = build / 'sfx8'
    target.mkdir(exist_ok=True)
    # The recovered input archive predates the Skaarj acquisition cue.
    source = Path(__file__).resolve().parents[1] / 'prebuilt/monster_alert.wav'
    alert = build / 'audio/monster_alert.wav'
    if not alert.exists() or alert.read_bytes() != source.read_bytes():
        alert.write_bytes(source.read_bytes())
    inputs = sorted((build / 'audio').glob('*.wav'))
    # All maps use FemaleOne. Replace the legacy voice inputs by name
    # before decimation, retaining the shared effects and sample IDs.
    voice = source.parent / 'female'
    inputs = [voice / f.name if (voice / f.name).is_file() else f for f in inputs]
    mapping = build / 'actor_sound_ids.h'
    # Make's grouped targets must all be newer than their prerequisites.
    dependencies = [Path(__file__), *inputs]
    if mapping.is_file():
        dependencies.append(mapping)
    changed = max(p.stat().st_mtime_ns for p in dependencies)
    for src in inputs:
        dest = target / src.name
        if not dest.exists() or dest.stat().st_mtime_ns < changed:
            tmp = dest.with_suffix('.tmp')
            tmp.write_bytes(convert(src.read_bytes()))
            tmp.replace(dest)
    if mapping.is_file():
        # Both the archived headers and the PC exporter use original WAV
        # lengths plus 1 KiB of allocation headroom. Keep the same margin.
        header = mapping.read_text()
        names = re.findall(r'SFX_(ACTOR_\d+)', header)
        if set(names) != {src.stem.upper() for src in inputs if src.stem.startswith('actor_')}:
            raise ValueError('Actor WAVs and sample IDs differ')
        sizes = [str((target / (name.lower() + '.wav')).stat().st_size + 1024)
                 for name in names]
        header, count = re.subn(r'actor_sound_bytes\[\]=\{[^}]*\}',
                                'actor_sound_bytes[]={' + ','.join(sizes) + '}', header)
        if not names or count != 1:
            raise ValueError('Unexpected actor sound mapping')
        dest = target / mapping.name
        if not dest.exists() or dest.stat().st_mtime_ns < changed or dest.read_text() != header:
            dest.write_text(header)


if __name__ == '__main__':
    prepare(Path(__file__).resolve().parents[1] / 'build')

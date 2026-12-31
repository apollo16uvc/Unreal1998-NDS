"""Verify the DS music records, including timing and loop alignment."""
from pathlib import Path
import re
import struct

bank = Path('build/audio/soundbank.bin').read_bytes()


def record(index):
    at, = struct.unpack_from('<I', bank, 12 + 4*index)
    length, = struct.unpack_from('<I', bank, at)
    return bank[at:at+length+8]


sample_count, songs = struct.unpack_from('<HH', bank)
ids = dict(re.findall(r'#define MOD_(\w+)\s+(\d+)', Path('build/audio/soundbank.h').read_text()))
assert songs == 3 and ids == {'VORTEX': '0', 'DUSK': '1', 'FLIGHT': '2'}
for number, title in enumerate(('vortex', 'dusk')):
    src = Path(f'build/audio/{title}.s3m').read_bytes()
    staged = Path(f'build/music8/{title}.s3m').read_bytes()
    orders, instruments, patterns = struct.unpack_from('<HHH', src, 32)
    ptrs = struct.unpack_from(f'<{instruments+patterns}H', src, 96+orders)
    module = record(sample_count+number)[8:]
    assert struct.unpack_from('<4H', module) == (orders, instruments, instruments, patterns)
    assert src[:96+orders] == staged[:96+orders]
    for ptr in ptrs[instruments:]:
        if ptr:
            at = 16*ptr
            end = at + struct.unpack_from('<H', src, at)[0]
            assert src[at:end] == staged[at:end]
    loops = active = 0
    used = set()
    for i, pointer in enumerate(ptrs[:instruments]):
        at = pointer*16
        info, = struct.unpack_from('<I', module, 284+4*(instruments+i))
        sample_id, = struct.unpack_from('<H', module, info+10)
        used.add(sample_id)
        if not pointer or not src[at]:
            continue
        active += 1
        length, start, end, rate = struct.unpack_from('<III4xI', src, at+16)
        loop = src[at+31] & 1
        loops += loop
        assert staged[at+31] == loop
        assert struct.unpack_from('<III4xI', staged, at+16) == ((length+1)//2, start//2, end//2, rate)
        rec = record(sample_id)
        before, span, fmt, mode = struct.unpack_from('<IIBB', rec, 8)
        assert fmt == 0 and mode == (1 if loop else 2), (title, i)
        # mmutil aligns loop boundaries to DS words and adjusts pitch slightly.
        tuning, = struct.unpack_from('<H', module, info+2)
        assert abs(4*tuning/rate - 1) < .002, (title, i, tuning, rate)
        if loop:
            assert abs(8*before - start) <= 16 and abs(8*span - (end-start)) <= 8, (title, i)
        else:
            assert abs(8*span - length) <= 8, (title, i)
    print(title, active, 'instruments,', loops, 'loops,',
          sum(len(record(j)) for j in used), 'sample bytes,', len(module)+8, 'module bytes')

# mmutil synthesizes an instrument per sample for sample-mode IT modules.
flight = Path('prebuilt/flight.it').read_bytes()
assert flight[:4] == b'IMPM'
orders, instruments, samples, patterns = struct.unpack_from('<4H', flight, 32)
module = record(sample_count+int(ids['FLIGHT']))[8:]
assert struct.unpack_from('<4H', module) == (orders, instruments or samples, samples, patterns)
print('flight', samples, 'samples,', patterns, 'patterns,', len(module)+8, 'module bytes')

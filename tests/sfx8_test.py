"""Check the staged WAVs and the DS records mmutil actually produced."""
from pathlib import Path
import re
import struct
import wave

audio = Path('build/audio')
staged = Path('build/sfx8')
bank = (audio / 'soundbank.bin').read_bytes()
ids = dict(re.findall(r'#define SFX_(\w+)\s+(\d+)', (audio / 'soundbank.h').read_text()))
inputs = sorted(audio.glob('*.wav'))
female = {p.name:p for p in Path("prebuilt/female").glob("*.wav")}
assert len(female)==6
inputs = [female.get(f.name,f) for f in inputs]
# Direct WAVs are appended after the staged campaign effects. Only the
# three sustained flyby ambience samples should loop.
direct = [Path('prebuilt', name+'.wav') for name in
          ('menu_move', 'menu_enter', 'thunder', 'flight_mflare2', 'flight_swmp10', 'flight_wind01')]
ny = sorted(Path('prebuilt/nyleve').glob('*.wav'))
assert len(ny) == 18
direct += ny + [Path('prebuilt/flight_call2b.wav'), Path('prebuilt/flight_cough1n.wav')]
names = [f.stem.upper() for f in inputs + direct]
samples, = struct.unpack_from('<H', bank)
assert inputs and len(names) == len(ids) == len(set(names))
assert ids == {name: str(index) for index, name in enumerate(names, samples-len(names))}
for path in direct:
    index = int(ids[path.stem.upper()])
    start, = struct.unpack_from("<I", bank, 12 + 4*index)
    fmt, loop, base = struct.unpack_from("<BBH", bank, start+16)
    ambient = path.stem in ('flight_mflare2', 'flight_swmp10', 'flight_wind01')
    with wave.open(str(path)) as wav:
        assert fmt == 0 and loop == (1 if ambient else 2), path
        assert abs(base - wav.getframerate()/32) <= 1, path
print(f'Validated {len(direct)} direct effects including {len(ny)} NyLeve effects')
header = (staged / 'actor_sound_ids.h').read_text()
names = re.findall(r'SFX_(ACTOR_\d+)', header)
sizes = list(map(int, re.search(r'actor_sound_bytes\[\]=\{([^}]+)', header)[1].split(',')))
assert len(names) == len(sizes) == len(list(audio.glob('actor_*.wav')))
for name, size in zip(names, sizes):
    assert (staged / (name.lower()+'.wav')).stat().st_size + 1024 == size, name


def chunks(path):
    wav = path.read_bytes()
    at = 12
    while at + 8 <= len(wav):
        tag, size = struct.unpack_from('<4sI', wav, at)
        yield tag, wav[at+8:at+8+size]
        at += 8 + size + size % 2


looped = 0
for original in inputs:
    dest = staged / original.name
    with wave.open(str(original)) as src, wave.open(str(dest)) as out:
        hz = (src.getframerate() + 1) // 2
        assert out.getsampwidth() == out.getnchannels() == 1, dest
        assert out.getframerate() == hz, dest
        assert out.getnframes() == (src.getnframes() + 1) // 2, dest
    expected_loop = False
    for (tag, old), (new_tag, new) in zip(chunks(original), chunks(dest), strict=True):
        assert tag == new_tag, dest
        if tag in (b'smpl', b'cue '):
            count_at, offsets = (28, (44, 48)) if tag == b'smpl' else (0, (8, 24))
            count, = struct.unpack_from('<I', old, count_at)
            assert struct.unpack_from('<I', new, count_at)[0] == count, dest
            if tag == b'smpl':
                expected_loop = bool(count)
            for i in range(count):
                for offset in offsets:
                    at = offset + 24*i
                    assert struct.unpack_from('<I', new, at)[0] == struct.unpack_from('<I', old, at)[0] // 2, dest
    index = int(ids[original.stem.upper()])
    start, = struct.unpack_from('<I', bank, 12 + 4*index)
    fmt, loop, base = struct.unpack_from('<BBH', bank, start+16)
    assert fmt == 0 and loop == (1 if expected_loop else 2), dest
    assert abs(base - hz/32) <= 1, dest
    if original.name in female:
        with wave.open(str(dest)) as f:
            pcm = bytes(v^128 for v in f.readframes(f.getnframes()))
        assert bank[start+24:start+24+len(pcm)] == pcm, original
    looped += expected_loop

print(f'Validated {len(inputs)} PCM8 effects, {looped} loops, {len(sizes)} cache estimates')

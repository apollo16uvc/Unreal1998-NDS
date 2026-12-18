"""Stationary DeSmuME fixture for the Vortex duct hiss and fan3 PCM loops."""
import ctypes
import json
import pathlib
import struct
import wave

import numpy as np
from scipy.signal import correlate

from libretro_session import Session


def check():
    symbols = {}
    for line in pathlib.Path('build/symbols.txt').read_text().splitlines():
        fields = line.split()
        if len(fields) == 4:
            symbols[fields[3].split('.')[0]] = int(fields[0], 16)
    raw = pathlib.Path('build/nitrofs/maps/vortex.uds').read_bytes()
    header = struct.unpack_from('<32I', raw)
    chunks = struct.iter_unpack('<4I', raw[128:128 + header[3] * 16])
    _, offset, count, stride = next(entry for entry in chunks if entry[0] == 12)
    actors = [struct.unpack_from('<4H3h3H16i', raw, offset + i * stride) for i in range(count)]
    records = json.loads(pathlib.Path('build/actor_sounds.json').read_text())
    session = Session('tooling/desmume_libretro.so', 'unreal-ds.nds', lambda *args: 0)

    def put(address, fmt, *values):
        data = struct.pack('<' + fmt, *values)
        ctypes.memmove(session.ram + address - 0x02000000, data, len(data))

    results = []
    try:
        for _ in range(220):
            session.step()
        states, = session.read(symbols['campaign'] + 4, 'I')
        eye = session.read(symbols['retail_camera'], '3i')
        for name in ('ambmodern.looping.fan3', 'ambmodern.looping.lhiss1'):
            record = next(entry for entry in records if entry['reference'] == name)
            sample = record['index']
            emitter = next(i for i, actor in enumerate(actors) if actor[22] == sample)
            for i, actor in enumerate(actors):
                if actor[22] or actor[0] == 10:
                    put(states + 44*i + 32, '3i', *(eye if i == emitter else (30000,)*3))
            put(symbols['music_muted'], 'I', 1)
            for _ in range(140):
                session.step()
            session.pcm.clear()
            handles = set()
            missing = 0
            started, = session.read(symbols['audio_started'], 'I')
            for frame in range(510):
                if frame in (84, 210, 315):
                    # Normal campaign queue and actor sound path, unrelated wave.
                    put(symbols['campaign'] + 2232, '3I', 1, emitter, 0)
                    put(symbols['campaign'] + 2616, 'I', 1)
                session.step()
                voices = session.read(symbols['actor_voices'], '120I')
                active = [voices[j+3] & 65535 for j in range(0,120,5)
                          if voices[j] == sample and voices[j+4] and voices[j+3] & 65535]
                missing += not active
                handles.update(active)
            serviced = session.read(symbols['audio_started'], 'I')[0] - started
            with wave.open('build/audio/' + record['file'] + '.wav') as wav:
                period = wav.getnframes() / wav.getframerate() * 64 / actors[emitter][24]
            # After the transients, compare captured PCM over one source loop
            # period, allowing for DS playback-rate quantization.
            pcm = np.frombuffer(session.pcm, dtype='<i2').reshape(-1, 2).mean(axis=1)
            rate = session.av.timing.sample_rate
            start = int(rate*6)
            block = pcm[start:start+int(rate*.35)]
            offset = round(rate * period)
            margin = max(64, round(offset*.025))
            target = pcm[start+offset-margin:start+offset+margin+len(block)]
            best = int(correlate(target-target.mean(), block-block.mean(), mode='valid', method='fft').argmax())
            score = float(np.corrcoef(block, target[best:best+len(block)])[0, 1])
            result = dict(sample=name, observed_handles=sorted(handles), missing_frames=missing,
                          serviced_foreground=serviced, pcm_loop_correlation=round(score, 3))
            print(result, flush=True)
            assert len(handles)==1 and missing==0 and serviced>=3 and score>.75, result
            results.append(result)
    finally:
        session.close()
    pathlib.Path('build/media-loop-test.json').write_text(json.dumps(results, indent=2)+'\n')


if __name__ == '__main__':
    check()

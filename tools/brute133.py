"""Pack NyLeve LesserBrute poses and sound effects from the local PC assets."""
from pathlib import Path
import struct
import sys
import wave
from combat127 import poses
from prepare_sfx import convert


def build(src):
    out = Path('prebuilt/brute133')
    out.mkdir(exist_ok=True)
    data = b''.join(poses(src, 'Brute', (-20,-160,-215), 0.1,
                          ['StillFire', 'T8', 'Charge', 'Fighter']))
    stride = 8*233*6
    base = Path('build/nitrofs/maps/nyleve.models').read_bytes()
    if len(data) != 4*stride or data[:stride] not in base:
        raise ValueError('Brute pose basis differs from the resident mesh')
    # Fighter is a single stance. Store just the first of its identical poses.
    (out/'poses.bin').write_bytes(data[stride:3*stride+stride//8])
    sounds = dict(br_ignite='Eightbal/ignite', br_fly='General/8blfly2',
                  br_blast='Flak/explode1', br_walk1='Brute/walk1a',
                  br_walk2='Brute/walk1b', br_pain2='Brute/injur2a',
                  br_die2='Brute/death2br', br_near='Brute/nearby2a',
                  br_hum='Brute/amb1br')
    for name, path in sounds.items():
        wav = convert((src/'Sounds'/(path+'.wav')).read_bytes())
        if name == 'br_hum':
            # UE loops AmbientSound. Maxmod needs a sampler loop.
            end = struct.unpack_from('<I', wav, wav.index(b'data')+4)[0]-1
            wav += struct.pack('<4s16I', b'smpl',60,0,0,round(1e9/5513),60,0,0,0,1,0,0,0,0,end,0,0)
            wav = wav[:4]+struct.pack('<I',len(wav)-8)+wav[8:]
        if name in ('br_hum','br_fly'):
            assert struct.unpack_from('<I',wav,wav.index(b'smpl')+36)[0]==1
        f = out/(name+'.wav')
        f.write_bytes(wav)
        with wave.open(str(f)) as w:
            print(name, path, w.getframerate(), w.getnframes())


if __name__ == '__main__':
    build(Path(sys.argv[1]))

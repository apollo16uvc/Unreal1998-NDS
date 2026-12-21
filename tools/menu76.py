"""Remove the player preview art and stage FemaleOne's inherited voice set."""
from pathlib import Path
import sys
import struct

def pack():
    data=Path('prebuilt/menu75.bin').read_bytes()
    # Title mask, panel tiles, preview tiles, preview banks and palettes, fonts.
    first=256*56+256*192//2
    tail=first+256*192//2+32*24+4*9*2
    out=data[:first]+data[tail:]
    assert struct.unpack_from('<II',out,53668+32*4096+1536)==(62952,1558)
    Path('prebuilt/menu76.bin').write_bytes(out)

def voices(engine):
    sounds=engine/'Source/Unreal/Sounds/Female'
    output=Path('prebuilt/female')
    output.mkdir(exist_ok=True)
    for cue,name in {'jump':'jump1','land_grunt':'lland1','pain1':'linjur2',
                     'pain2':'linjur3','pain3':'hinjur4','death':'death1d'}.items():
        data=(sounds/(name+'.wav')).read_bytes()
        assert data[:4]==b'RIFF'
        (output/('player_'+cue+'.wav')).write_bytes(data)

if __name__=='__main__':
    pack()
    if len(sys.argv)>1:voices(Path(sys.argv[1]))

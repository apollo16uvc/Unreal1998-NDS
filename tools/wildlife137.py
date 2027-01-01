"""Check the UE package scripts and pack NyLeve's fish skins and horsefly loop."""
from pathlib import Path
import struct
import sys
from combat127 import poses
from game_assets import Package
from mesh_assets import mesh
from ny64 import tile
from prepare_sfx import convert


def build(root):
    src = root/'Source/Unreal'
    path = root/'Unreal/Scripts/UNreal.u'
    package = Package(path)
    raw = path.read_bytes()
    print('UE package version', package.version)
    for name in ('HorseFly', 'HorseFlySwarm', 'BiterFish', 'BiterFishSchool'):
        prefix = 'class '+name+' expands'
        start = raw.index(prefix.encode())
        script = raw[start:raw.index(b'\0', start)].decode('latin1').replace('\r', '')
        uc = (src/'Classes'/(name+'.uc')).read_text(encoding='latin1')
        assert script.strip() == uc[uc.index(prefix):].split('defaultproperties')[0].strip()
        print(name, 'script matches compiled package text')
    models = Path('build/nitrofs/maps/nyleve.models').read_bytes()
    for name,model,origin,scale,clips,cls,yaw in (
            ('AmbientFish','fish1',(0,-20,0),.06,['Swim1','Bite'],'BiterFish',-16384),
            ('Firefly','firefl',(0,0,0),.006,['Flying'],'HorseFly',16384)):
        m = mesh(package, package.find([name]))
        assert (src/'Models'/(model+'_a.3d')).read_bytes()[4:] == m['vertices']
        assert b''.join(poses(src,model,origin,scale,clips,cls,(0,yaw,0))) in models
        print(name, 'resident poses match', m['sequences'])
    out = Path('prebuilt/wildlife137')
    out.mkdir(exist_ok=True)
    skins = [tile(package.texture(package.find(['Skins','Jfish2'+str(i)]),64)) for i in range(1,7)]
    assert len(set(skins)) == 6
    (out/'fish.bin').write_bytes(b''.join(skins))
    sound = package.exports[package.find(['flies','flybuzz'])-1]['data']
    wav = convert(sound[sound.index(b'RIFF'):])
    end = struct.unpack_from('<I',wav,wav.index(b'data')+4)[0]-1
    assert b'smpl' not in wav
    wav += struct.pack('<4s16I', b'smpl',60,0,0,round(1e9/5513),60,0,0,0,1,0,0,0,0,end,0,0)
    (out/'flybuzz.wav').write_bytes(wav[:4]+struct.pack('<I',len(wav)-8)+wav[8:])
    print('6 unique 64-square skins, FlyBuzz loop samples',end+1)


if __name__ == '__main__':
    build(Path(sys.argv[1]))

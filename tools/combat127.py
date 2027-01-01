"""Pack additional NyLeve poses in the existing local-space mesh basis."""
from pathlib import Path
import re, struct, sys
from mesh_assets import point, rotate


def poses(src,model,origin,scale,clips,script_name=None,rotation=(0,16384,-16384),full=False):
    raw = (src/'Models'/f'{model}_a.3d').read_bytes()
    script = (src/'Classes'/f'{script_name or model.title()}.uc').read_text(encoding='latin1')
    frames,stride = struct.unpack_from('<HH',raw)
    assert len(raw)==4+frames*stride
    for clip in clips:
        seq = re.search(r'SEQ='+clip+r'\s+STARTFRAME=(\d+)\s+NUMFRAMES=(\d+)',script,re.I)
        first,count = map(int,seq.groups())
        for sample in range(count if full else 8):
            f = first+(sample if full else round(sample*(count-1)/7))
            for pos in range(4+f*stride,4+(f+1)*stride,4):
                v = point(struct.unpack_from('<I',raw,pos)[0])
                xyz = tuple((v[j]-origin[j])*scale*(2 if j==2 else 1) for j in range(3))
                x,y,z = rotate(xyz,rotation)
                yield struct.pack('<3h',*(round(t*56129/65536) for t in (x,z,-y)))


def build(src):
    # The first clip is a reference. Check all eight poses byte-for-byte
    # against the current resident models before packing the additional ones.
    base = Path('build/nitrofs/maps/nyleve.models').read_bytes()
    bank = bytearray()
    for slot,model,origin,scale,clips in [
        (714,'Brute',(-20,-160,-215),0.1,['StillFire','Gutshot','Punch','WalkFire']),
        (880,'manta',(0,-50,100),0.07,['Sting','Whip'])]:
        begin = 41*2080
        models = struct.iter_unpack('<II8H',base[begin:begin+215*24])
        descriptor = next(m for m in models if m[2]==slot)
        size = descriptor[7]*8*6
        offset = begin+215*24+44004+descriptor[1]+2*size
        data = b''.join(poses(src,model,origin,scale,clips))
        assert data[:size]==base[offset:offset+size] and len(data)==size*len(clips)
        bank.extend(data[size:])
        print(model,descriptor[7],'vertices, reference poses match, packed',clips[1:])
    Path('prebuilt/combat127.bin').write_bytes(bank)


if __name__=='__main__':
    build(Path(sys.argv[1]))

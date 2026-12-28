"""Append one-shot campaign effects without changing the existing IDs."""
from pathlib import Path
import sys
from prepare_sfx import convert

def bake(root):
    out=Path('prebuilt/nyleve')
    out.mkdir(exist_ok=True)
    sounds={
        'Brute':['yell1a','injur1a','death1a','pwhip1a'],
        'Tentacle':['yell1','injured1','death2a','TenSht1'],
        'Manta':['call1a','injur1a','death2c','sting1a'],
        'Nali':['fear1a','injur1a','death1na','cringe2a'],
        'General':['Expl02'],'Impact':['TenImp2']
    }
    for key,names in sounds.items():
        for i,name in enumerate(names):
            src=root/('Tentacle' if key=='Impact' else key)/(name+'.wav')
            dest=out/('ny_'+key.lower()+str(i)+'.wav')
            dest.write_bytes(convert(src.read_bytes()))

if __name__=='__main__':bake(Path(sys.argv[1]))

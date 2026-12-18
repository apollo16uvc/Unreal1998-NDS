"""Audit all exported A5I3 impact, projectile and explosion pixels."""
from pathlib import Path
import json
import re
import zipfile

def arrays(text, name):
    return [int(n) for n in re.findall(r'\d+',re.search(r'\b'+name+r'\[.*?=(.*?);',text)[1])]

def audit(get):
    disp=get('dispersion_assets.h').decode()
    effects=get('vortex_effects.h').decode()
    blob=get('nitrofs/textures/effects.bin')
    counts={}
    def check(label,px,pal):
        assert len(pal)==8 and len(px)%1024==0
        counts[label]=sum(1 for c in px if c>>3 and not pal[c&7])
    for name in ('blue','explosion','blast_alt','smoke','smoke_alt'):
        pixels=bytes(arrays(effects,name+'_pixels'))
        off=int(re.search(name.upper()+r'_TEXTURE_OFFSET (\d+)',effects)[1])
        assert pixels==blob[off:off+len(pixels)]
        check(name,pixels,arrays(effects,name+'_palette'))
    for kind,n in [('fx',10),('hit',3)]:
        for i in range(n):
            key='disp_'+kind+'_'
            check(key+str(i),arrays(disp,key+'pixels_'+str(i)),arrays(disp,key+'palette_'+str(i)))
    return counts

with zipfile.ZipFile('inputs.zip') as archive:
    manifest=json.loads(archive.read('index.json'))['3']
    before=audit(lambda name:archive.read('files/'+manifest[name]))
after=audit(lambda name:Path('build',name).read_bytes())
assert before['blue']==28
assert sum(after.values())==0,after
print('Nontransparent black texels before correction', {k:n for k,n in before.items() if n})
print('PASS all',len(after),'effect sets have zero nontransparent black texels')

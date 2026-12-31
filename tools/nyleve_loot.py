import json,lzma,struct
from pathlib import Path
src=Path('build/campaign/nyleve')
actors={a['export_index']:a for a in json.load(lzma.open(src/'actors.json.xz'))['actors']}
d=Path('build/nitrofs/maps/nyleve.uds').read_bytes()
off,n,size=next((o,n,s) for k,o,n,s in struct.iter_unpack('<4I',d[128:128+16*struct.unpack_from('<I',d,12)[0]]) if k==12)
rows=list(struct.iter_unpack('<4H3h3H16i',d[off:off+n*size]))
bank=Path('build/nitrofs/maps/nyleve.models').read_bytes()
models={struct.unpack_from('<H',bank,41*2080+i*24+8)[0]:i for i in range(215)}
# PC defaults (health, collision radius, half-height). Steel props only move.
defaults={'WoodenBox':(20,29,26),'MedWoodBox':(15,20.3,18.2),'SmallWoodBox':(5,14.5,13),
          'Barrel':(10,24,29),'Vase':(0,22,28),'pottery0':(0,16,16),
          'StingerAmmo':(0,22,6),'ShellBox':(0,22,6)}
lines=['/* slot, export, damage threshold, radius, half-height, contents, model index, type */']
for i,r in enumerate(rows):
 a=actors[r[9]];cls=a['class_name'];p={k:v['value'] for k,v in a['properties'].items()}
 item=p.get('contents','').split('.')[-1]
 if cls not in defaults and not item:continue
 assert i in models
 health,radius,height=defaults.get(cls,(39,40,40))
 if cls in ('StingerAmmo','ShellBox'):item=cls
 name='LOOT_'+item.upper() if item else '0'
 # Flashlight has no separate mesh in this pack. Use the flare silhouette.
 model=next(j for slot,j in models.items() if actors[rows[slot][9]]['class_name']==('Flare' if item=='Flashlight' else item)) if item else 0
 radius,height=[round(x*56129/65536) for x in (radius,height)]
 actor_type='ACTOR_RESERVE_AMMO' if cls in ('StingerAmmo','ShellBox') else 'ACTOR_LOOT_BODY' if cls=='FemaleBody' else 'ACTOR_BREAKABLE'
 lines.append(f'    {{{i},{r[9]},{health},{radius},{height},{name},{model},{actor_type}}}, /* {a["name"]} */')
Path('prebuilt/nyleve_loot.h').write_text('\n'.join(lines)+'\n')

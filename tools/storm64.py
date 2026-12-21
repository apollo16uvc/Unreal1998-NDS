"""Extract the active level and high-detail sky lightning locations."""
from game_assets import Package,property_reader
from pathlib import Path
import struct
p=Package('build/disc/maps/Unreal.unr')
def actors(name):
    for o in p.exports:
        if p.reference(o['cls'])[-1:]==[name]:
            d=property_reader(o,p.names)[0]
            yield d,struct.unpack('<3f',d['Location'])
sky,=[loc for d,loc in actors('SkyZoneInfo') if d.get('bHighDetail')==b'\1']
rows=[]
for d,loc in actors('DistanceLightning'):
    zone=d['Region'][-1]
    if zone not in (1,12):continue
    origin=sky if zone==12 else (0,0,4096)
    scale=8 if zone==12 else 4
    x,y,z=[round((a-b)*scale) for a,b in zip(loc,origin)]
    radius=d.get('LightRadius',bytes([56]))[0]*25*scale
    rows.append((y,z,-x,radius,int(zone==12)))
assert len(rows)==18
Path('prebuilt/storm64.h').write_text('// Generated from Unreal.unr by storm64.py\n'+''.join('    {%d,%d,%d,%d,%d},\n'%r for r in rows))

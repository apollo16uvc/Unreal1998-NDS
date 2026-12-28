"""Measure finished rendering submissions per second of DS emulated time."""
import csv, gzip, sys
from pathlib import Path
HZ=59.8261
with gzip.open(Path(sys.argv[1]),'rt') as f:
    rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(f)]

def stats(name,data):
    frames=data[-1]['frame']-data[0]['frame']
    count=data[-1]['render_epoch']//2-data[0]['render_epoch']//2
    print(name, data[0]['frame'], data[-1]['frame'], 'frames submitted', count,
          'seconds', round(frames/HZ,2), 'fps',round(count*HZ/frames,2))
    print('lowest HUD reading',min(r['fps10'] for r in data)/10,
          'min free KiB',round(min(r['ram_free_bytes'] for r in data)/1024,1))
    for k in ('diagnostic_hw_polygons','diagnostic_hw_vertices','diagnostic_overflows',
              'diagnostic_underflows','world_omitted_triangles','skip_prop','visible_prop_count'):
        print(k,max(r[k] for r in data))
vortex=[r for r in rows if r['frame']>=350 and not r['current_map'] and not r['loading'] and r['wp']>0]
stats('Vortex',vortex)
for segment in [vortex,[r for r in rows if r['current_map'] and not r['loading'] and r['wp']>=1]]:
    for key in ('texture_vram_bytes','textures_ready','effect_texture_ready','vram_registry_failures','vram_address_errors','ny_ready'):
        print(key,sorted(set(r[key] for r in segment)))
start=next(r['frame'] for r in rows if r['current_map'] and r['wp']==0)
stats('NyLeve moving',rows[start+225:1+next(r['frame'] for r in rows if r['frame']>start and r['wp']==10)])
stats('NyLeve outdoors', [r for r in rows[start:] if 6<=r['wp']<10])
stats('NyLeve including idle',rows[start+180:])

import gzip,csv,statistics as st
from pathlib import Path
HZ=59.8261
def load(ver,mode):
 path=Path(ver)/f'{mode}.csv.gz'
 if not path.exists():path=Path('../fps'+ver[1:])/path.name
 a=[]
 try:
  with gzip.open(path,'rt') as f:
   for row in csv.DictReader(f):
    if None in row.values(): continue
    r={k:int(v) for k,v in row.items()}
    if r['current_map']==0 and not r['loading'] and r['frame']>=350:a.append(r)
 except EOFError:print('Incomplete capture',path)
 return a
with open('comparison.csv','w') as f,open('dips.csv','w') as dips:
 w=csv.writer(f);d=csv.writer(dips)
 w.writerow('revision emulator segment start_refresh end_refresh submission_fps min_reported_fps seconds_sub20_full_windows mean_sim_ms mean_vis_ms mean_draw_ms peak_polygons peak_vertices overflow underflow min_free_KiB'.split())
 d.writerow('revision emulator wp end_refresh seconds fps sim_ms vis_ms draw_ms x y z yaw pitch'.split())
 for ver in ['R84','R85']:
  for mode in ('DeSmuME','melonDS'):
   a=load(ver,mode)
   for tag,lo,hi in [('run',0,999),('duct',41,41),('corridor',95,96),('medical',109,109),('lift',139,139)]:
    l=[r for r in a if lo<=r['wp']<=hi]
    if len(l)<2:continue
    wins=[r for i,r in enumerate(l) if i and r['fps_start']!=l[i-1]['fps_start']]
    fps=(l[-1]['render_epoch']//2-l[0]['render_epoch']//2)*HZ/(l[-1]['frame']-l[0]['frame'])
    mins=min([r['fps10'] for r in l if r['fps10']] or [0])/10
    n=0
    for p,r in zip(wins,wins[1:]):
     if 0<r['fps10']<200:
      elapsed=r['fps_start']-p['fps_start']
      n+=elapsed
      if tag=='run':
       subset=[q for q in l if p['frame']<=q['frame']<r['frame']]
       d.writerow([ver,mode,r['wp'],r['frame'],round(elapsed/HZ,3),r['fps10']/10,*[round(st.mean(q[k] for q in subset)/10,2) for k in ('sim10','vis10','draw10')],*[r[k] for k in ('x','y','z','yaw','pitch')]])
    line=[ver,mode,tag,l[0]['frame'],l[-1]['frame'],round(fps,2),mins,round(n/HZ,2),*[round(st.mean(r[k] for r in l)/10,2) for k in ('sim10','vis10','draw10')],*[max(r[k] for r in l) for k in ('diagnostic_hw_polygons','diagnostic_hw_vertices','diagnostic_overflows','diagnostic_underflows')],round(min(r['min_free'] for r in l)/1024,1)]
    print(*line);w.writerow(line)

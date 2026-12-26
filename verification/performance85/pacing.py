from collections import Counter
import csv,statistics
from analyze import load,HZ
with open('pacing.csv','w') as f,open('windows.csv','w') as t:
 w=csv.writer(f);win=csv.writer(t)
 w.writerow('revision core location total_gaps one_refresh two_refreshes three_refreshes four_plus max_refreshes'.split())
 win.writerow('revision core start_frame end_frame wp fps x y z yaw pitch sim_ms vis_ms draw_ms peak_polygons peak_vertices max_world_source_tris'.split())
 for ver in ('R84','R85'):
  for mode in ('DeSmuME','melonDS'):
   a=load(ver,mode)
   counts={}
   previous=None
   start=None
   for i,r in enumerate(a):
    if i and r['fps_start']!=a[i-1]['fps_start']:
     if start is not None:
      l=a[start:i]
      win.writerow([ver,mode,l[0]['frame'],r['frame'],r['wp'],r['fps10']/10,*[r[k] for k in ('x','y','z','yaw','pitch')],*[round(statistics.mean(q[k] for q in l)/10,2) for k in ('sim10','vis10','draw10')],*[max(q[k] for q in l) for k in ('diagnostic_hw_polygons','diagnostic_hw_vertices','world_source_triangles')]])
     start=i
    if i and r['render_epoch']//2!=a[i-1]['render_epoch']//2:
     if previous is not None:
      gap=r['frame']-previous
      loc={41:'duct',95:'corridor',96:'corridor',109:'medical',139:'lift'}.get(r['wp'],'other')
      for label in ('all',loc):
       counts.setdefault(label,Counter())[gap]+=1
     previous=r['frame']
   for key,c in counts.items():
    w.writerow([ver,mode,key,sum(c.values()),c[1],c[2],c[3],sum(y for x,y in c.items() if x>=4),max(c)])

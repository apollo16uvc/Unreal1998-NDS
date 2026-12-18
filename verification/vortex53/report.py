import json,statistics
from pathlib import Path
from collections import Counter
import csv
root=Path(__file__).parent
a,b=[json.loads((root/f'sync{r}.json').read_text()) for r in [51,53]]
for v in [a,b]:
 print('sums',[(i,sum(r[i] for r in v),max(r[i] for r in v)) for i in [0,1,5,6,7,8,9,10,11,12,13,15,16,17,18]])
 print('minfree',min(r[14] for r in v),'models',sum(len(r[3]) for r in v),'movers',sum(len(r[19]) for r in v))
print('models added',Counter(i for x,y in zip(a,b) for i in set(y[3])-set(x[3])))
print('models lost',Counter(i for x,y in zip(a,b) for i in set(x[3])-set(y[3])))
print('movers dropped',Counter(i for x,y in zip(a,b) for i in set(x[19])-set(y[19])))
print('worse world',[(i+1,x[8],y[8]) for i,(x,y) in enumerate(zip(a,b)) if y[8]>x[8]])
assert len(a)==len(b)==84
with open(root/'allocation.csv','w') as f:
 w=csv.writer(f)
 w.writerow(['view','revision','polygons','vertices','strip_savings','props','mover_faces','prop_faces','prop_skips','world_skips','world_triangles','overflow','underflow','visibility_ticks','submission_ticks','free_RAM','mover_skips','debris_skips','gpu_polygons','gpu_vertices','movers'])
 for i,(x,y) in enumerate(zip(a,b),1):
  for r,v in [(51,x),(53,y)]:
   w.writerow([i,r,*v[:4],*v[5:]])

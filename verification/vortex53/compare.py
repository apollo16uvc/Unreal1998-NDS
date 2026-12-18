import csv,json,gzip
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont,ImageChops
root=Path(__file__).parent
def read(name):return json.loads((root/(name+'.json')).read_text())
a,b,off,c,d=map(read,['sync51','sync53','visualoff','cold51','cold53'])
assert all(len(rows)==84 for rows in [a,b,off,c,d])
v,w=[json.load(gzip.open(root.parent/f'vortex{r}/views.json.gz')) for r in [51,53]]
assert len(v)==len(w)==84
for k in ['faces','sorted','movers','props']:
 print(k,[i+1 for i,(x,y) in enumerate(zip(v,w)) if x[k]!=y[k]])
print('Savings',sum(x[2] for x in a),sum(y[2] for y in b))
print('Gains',sum(y[2]>x[2] for x,y in zip(a,b)), 'losses',sum(y[2]<x[2] for x,y in zip(a,b)))
print('Vertex deltas outside strips',[(i+1,x[1]+x[2]-y[1]-y[2]) for i,(x,y) in enumerate(zip(a,b)) if x[1]+x[2]!=y[1]+y[2]])
print('off deltas',[(i+1,x[1]-y[1]-y[2]) for i,(x,y) in enumerate(zip(off,b)) if x[1]!=y[1]+y[2]][:10])
changes=[]
with (root/'comparison.csv').open('w') as f:
 out=csv.writer(f)
 out.writerow(['view','saved51','saved53','additional','visibility51','draw51','visibility53','draw53','pixel_diff_off_vs_on'])
 for i,(x,y) in enumerate(zip(a,b),1):
  delta=ImageChops.difference(Image.open(f'/tmp/r53off{i}.png'),Image.open(f'/tmp/v53_{i}.png'))
  changed=sum(any(px) for px in delta.get_flattened_data())
  changes.append(changed)
  out.writerow([i,x[2],y[2],y[2]-x[2],*c[i-1][0][:2],*d[i-1][0][:2],changed])
print('Same pixels',changes.count(0),'max',max(changes),'median',sorted(changes)[42])
best=sorted(range(84),key=lambda j:b[j][2]-a[j][2],reverse=True)[:3]
print('Top',[(j+1,a[j][2],b[j][2],changes[j]) for j in best])
image=Image.new('RGB',(1048,1056),'#11171d')
draw=ImageDraw.Draw(image)
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',16)
for row,j in enumerate(best):
 for k,(rev,data) in enumerate(((51,a),(53,b))):
  x=8+520*k;y=352*row
  draw.text((x+4,y+4),f'R{rev}    /    View {j+1}    /    {data[j][2]} vertices saved by strips',fill='#99ece4',font=font)
  image.paste(Image.open(f'/tmp/v{rev}_{j+1}.png').resize((512,320),Image.Resampling.NEAREST),(x,y+27))
image.save(root/'comparison.png')
image.thumbnail((524,528));image.save('/tmp/thumb53.png')

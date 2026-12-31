"""Compare the two probe runs. Run coverage.c on the world lists first."""
from pathlib import Path
import csv
from PIL import Image

def coverage(root):
    with (root/'coverage.csv').open() as f:
        return {r['view']:r for r in csv.DictReader(f)}

def core(root):
    with Image.open(root/'flash.png') as im:
        rgb=im.convert('RGB')
        return sum(min(rgb.getpixel((x,y)))>215 for y in range(55,119) for x in range(90,160))

root=Path(__file__).parent
before,after=root/'r114',root/'r121'
a,b=coverage(before),coverage(after)
assert a.keys()<=b.keys() and len(a)==28
for k in a:
    assert int(b[k]['near'])>=int(a[k]['near']),k
    assert int(b[k]['prominent_distant'])>=int(a[k]['prominent_distant']),k
for field in ('near','prominent_distant','world'):
    print(field,*(sum(int(data[k][field]) for k in a) for data in (a,b)))
print('shaft core',core(before),core(after))
assert core(after)>core(before)

"""Measure frame-to-frame change in fixed world rectangles, RGB units per channel."""
from pathlib import Path
from PIL import Image, ImageChops, ImageStat

def motion(directory,view,box):
    steps=[]
    last=None
    for i in range(10):
        with Image.open(Path(__file__).parent/directory/f'{view}{i}.png') as image:
            region=image.convert('RGB').crop(box)
        if last is not None:
            steps.append(sum(ImageStat.Stat(ImageChops.difference(region,last)).mean)/3)
        last=region
    return sum(steps)/len(steps)

for name,region in [('corridor',(53,20,203,99)),('mountain',(0,38,256,86)),
                    ('hall',(79,32,115,91)),('hall',(159,28,193,85)),
                    ('valley',(8,66,50,94)),('valley',(153,44,187,86))]:
    a,b=(motion(d,name,region) for d in ('r123','r124'))
    print(name,region,round(a,3),round(b,3),f'{100*(b-a)/a:+.1f}%')

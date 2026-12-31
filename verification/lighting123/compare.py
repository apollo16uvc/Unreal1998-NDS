"""Measure the unmodified emulator captures from probe.py."""
from pathlib import Path
from PIL import Image,ImageStat

root=Path(__file__).resolve().parent
def mean(run,name,box):
    with Image.open(root/run/(name+'.png')) as im:
        return ImageStat.Stat(im.crop(box)).mean

# These boxes avoid the reticle, HUD, and Automag muzzle sprite.
def report(run):
    slope=mean(run,'ridge',(0,72,76,108))
    water=mean(run,'pool',(0,60,78,115))
    barrel=mean(run,'shot',(151,115,223,160))
    actor=mean(run,'shot',(150,0,234,80))
    idle=mean(run,'actors',(150,0,234,80))
    gain=actor[0]-idle[0]
    print(run,'slope blue %.1f, pool blue %.1f, barrel red %.1f, actor red change %+.1f' %
          (slope[2],water[2],barrel[0],gain))
    return slope[2],water[2],barrel[0],gain

old=report('r122')
last=256
for mode in range(4):
    slope,water,barrel,gain=report('r123-'+str(mode))
    assert slope<last,mode
    assert water>old[1] and barrel>old[2] and gain>old[3],mode
    last=slope

"""Run from the project root after make symbols with PYTHONPATH=tools."""
from pathlib import Path
from libretro_session import Session
from PIL import Image
out=Path(__file__).parent
symbols={l.split()[-1]:int(l.split()[0],16) for l in Path('build/symbols.txt').read_text().splitlines() if l.strip()}
held=set()
pointer=None
def control(t,port,device,index,button):
    if port:return 0
    if device==1:return int(button in held)
    if device==6 and pointer:
        if button==2:return 1
        if button==0:return int((pointer[0]+.5)/256*65536-32768)
        if button==1:return int((192+pointer[1]+.5)/384*65536-32768)
    return 0
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',control)
def screens():
    im=Image.new('RGB',(516,192),(16,16,16))
    for j in range(2):im.paste(s.latest.crop((0,j*192,256,j*192+192)),(260*j,0))
    return im
def step(n):
    for i in range(n):
        s.step()
def press(k):
    held.add(k);step(6);held.clear();step(17)
def tap(x,y):
    global pointer
    pointer=(x,y);step(6);pointer=None;step(17)
def settings():return s.read(symbols['menu_settings'],'12i')
def epoch():return s.read(symbols['render_epoch'],'I')[0]
def ticks():return s.read(symbols['campaign']+2060,'I')[0]
def snap(name):
    print(name,s.frame,epoch(),ticks(),settings(),flush=True)
    screens().resize((1032,384),Image.Resampling.NEAREST).save(out/(name+'.png'))
A,B,START,UP,DOWN,LEFT,RIGHT=8,0,3,4,5,6,7
def camera():return s.read(symbols['retail_camera'],'6i')
def load_screen(x,y,name):
    global pointer
    pointer=(x,y);step(6);pointer=None
    for _ in range(120):
        if s.read(symbols['loading'],'I')[0]:
            step(10);snap(name);break
        step(1)
    step(100)
def mapid():return s.read(symbols['current_map'],'I')[0]
def travel(m):
    before=epoch()
    for i in range(90):
        step(10)
        if epoch()>before+4 and mapid()==m and not s.read(symbols['loading'],'I')[0] and ticks()>10:return
    snap('failed');raise AssertionError('map never resumed')
step(183)
snap('startup')
tap(210,179)
step(45)
snap('stats')
tap(210,179)
snap('menu')
tap(110,14)
snap('difficulty')
s.close()

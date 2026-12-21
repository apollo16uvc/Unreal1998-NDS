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
# Equip the pistol in a fixed view without requiring a campaign walkthrough.
import ctypes as C
step(390);press(START);step(125)
def put(addr,v):C.c_uint32.from_address(s.ram+addr-0x02000000).value=v
put(symbols['combat']+88,1);put(symbols['combat']+24,50);put(symbols['combat'],0)
step(30)
for shape in range(5):
    if shape:
        press(START);tap(100,103);tap(140,103);press(START);step(20)
    assert settings()[-1]==shape
    snap('sight%d'%shape)
    area=s.latest.crop((120,72,136,88))
    green=sum(g>130 and g>r*2 and g>b*2 for r,g,b in area.getdata())
    print('sight pixels',shape,green,flush=True)
    assert (green==0)==(shape==4)
for clip in [4800,7200,9600]:
    press(START);tap(100,103);tap(150,77);press(START)
    assert s.read(symbols['bsp_scene']+144,'i')[0]==clip
    print('clip',clip,flush=True)
def pin(point):
    player=symbols['campaign_player']
    for i in range(25):
        eye=s.read(player+40,'i')[0]
        for j,axis in enumerate(point):
            put(player+4*j,axis*65536-(eye if j==1 else 0))
            put(player+12+4*j,0)
        step(1)
    return s.read(symbols['reverb_zone'],'I')[0]
for zone,point in [(8,(-5462,-3553,353)),(13,(-2917,-3384,4075))]:
    for enabled in (1,0,1):
        if settings()[9]!=enabled:
            press(START);tap(100,80);tap(140,90);press(START)
        result=pin(point)
        print('reverb',zone,enabled,result,flush=True)
        assert result==zone*enabled
print('PASS',flush=True)

import os,ctypes,struct,sys
from pathlib import Path
src=Path(__file__).parent
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
out=w.args.out
mode=int(os.environ.get('MODE',2))
def step(n=1,keys=()):
 c.pointer=None;c.keys=set(keys)
 for i in range(n):s.step()
def read(k,fmt='I',off=0):return s.read(w.symbols[k]+off,fmt)
def info():
 m=read('current_map')[0]
 assert read('horizon_texture')[0] and read('textures_ready')[0] and (not m or read('ny_ready')[0])
 assert read('menu_settings','i',32)[0]==mode
 assert read('bsp_scene','3i',140)[1]==((4800,7200,9600,131072),(13500,20250,27000,131072))[m][mode]
 assert not any(read(k)[0] for k in ('vram_registry_failures','vram_address_errors','diagnostic_overflows','diagnostic_underflows'))
 print('frame',s.frame,'range',read('menu_settings','i',32),'map',read('current_map'),'near far scale',read('bsp_scene','3i',140),'live',read('vram_texture_live','4I'),'VRAM',*[read(k)[0] for k in ('texture_vram_bytes','vram_registry_failures','vram_address_errors','textures_ready','ny_ready','detail_uploads','diagnostic_overflows','diagnostic_underflows')],flush=True)
def snap(name):s.latest.save(out/(name+'.png'))
def press(*keys):
 for key in keys:step(4,[key]);step(7)
def enabled(slot):
 base=read('campaign','I',4)[0]
 return s.read(base+44*slot+8,'I')[0]
try:
 step(190)
 skill=int(os.environ['SKILL'])
 press(8)
 start=read('menu_settings','i',40)[0]
 press(*([5]*((skill-start)%4)),8)
 step(310)
 info()
 assert read('menu_settings','i',40)[0]==skill and read('current_map')[0]==0
 assert enabled(321)==enabled(325)==(skill<2)
 snap('vortex')
 step(6,[2,3]);step(240)
 info()
 assert read('current_map')[0]==1
 assert enabled(520)==(skill==0) and enabled(699)==(skill<2)
 assert enabled(660)==(skill>=1) and enabled(692)==(skill>=2)
 assert enabled(792)==(skill==3)
 print('PASS skill',skill,'Vortex and NyLeve',flush=True)
 snap('falls')
finally:s.close()

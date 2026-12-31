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
def pose(name,*v):
 a=s.ram+w.symbols['renderer_probe']-0x02000000
 ctypes.memmove(a,struct.pack('<8i',0x4d495252,*v,0,s.frame),32)
 step(14)
 assert read('fog_range','i')[0]==mode
 print(name,read('fog_zone'),read('fog_range','i'),read('renderer_probe','3I',40),read('diagnostic_hw_polygons'),read('diagnostic_hw_vertices'),flush=True)
 snap(name)
 ctypes.memset(a,0,32)
try:
 step(185)
 for k in [4,8,5,5,(6 if mode==1 else 7 if mode!=2 else -1),7 if mode==0 else -1]:
    step(3,[k]);step(5)
 assert read('flight_range','i')[0]==mode
 snap('settings');print('mode',read('menu_settings','14i'),flush=True)
 step(3,[0]);step(5)
 step(3,[2]);step(5)
 for j in range(12):
    step(48);snap('fly%d'%j);print('fly',j,read('diagnostic_hw_polygons'),read('diagnostic_hw_vertices'),flush=True)
 step(6,[3]);step(203);info();snap('vortex')
 pose('vx1',5440,-2770,965,8347,637)
 pose('vx2',3723,-3947,3468,7264,127)
 pose('vx3',2068,-3888,7344,25978,-82)
 pose('duct',-5757,-2131,2182,2012,1920)
 step(6,[2,3]);step(173);info()
 print('sky',read('world_texture_sizes','12B',36),flush=True)
 assert read('current_map')[0]==1
 combat=s.ram+w.symbols['combat']-0x02000000
 for _ in range(24):
    ctypes.memmove(combat+88,struct.pack('<I',3),4)
    ctypes.memmove(combat,struct.pack('<i',1),4)
    step()
 info()
 pose('outdoor',5400,180,-1590,2300,2100)
 pose('horizon',2542,207,326,17686,1400)
 pose('sky',245,-3722,2845,25168,4797)
 pose('falls',-2000,-3700,5100,15500,2400)
 pose('fire',2500,-3690,2830,12800,-400)
 pose('corridor',3000,1098,-8927,23557,-783)
 pose('valley',3000,1850,-9600,17000,-550)
 pose('ridge',3100,2650,9500,0,-550)
 pose('wide',11200,2850,9900,28700,-540)
 pose('look',-6600,2750,-9700,13000,-550)
 pose('south',1800,1890,10000,0,-400)
 pose('west',12000,2480,2400,24576,-550)
 pose('across',0,2870,12800,0,-550)
 info()
 step(6,[2,3]);step(185);info()
 assert read('current_map')[0]==0
finally:s.close()

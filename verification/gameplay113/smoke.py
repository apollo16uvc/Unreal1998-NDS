import os,ctypes,struct,sys
from PIL import ImageStat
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
def snap(name):
 s.latest.save(out/(name+'.png'))
 return ImageStat.Stat(s.latest.convert('L').crop((80,45,176,112))).mean[0]
def write(k,off,fmt,*v):
 x=struct.pack(fmt,*v)
 ctypes.memmove(s.ram+w.symbols[k]-0x02000000+off,x,len(x))
try:
 print('ROM',w.rom_hash,flush=True)
 step(190)
 for key in [5,5,8,4,8,5,8]:step(4,[key]);step(7)
 step(400)
 info()
 assert read('current_map')[0]==1
 write("campaign",12508,"H",800)
 step(16)
 off=snap('off')
 c.pointer=(176,130)
 for _ in range(7):s.step()
 step(65)
 print("after",read('campaign','14H',12504),read('retail_camera','6i'),read('flashes','3i'),flush=True)
 assert read('campaign','H',12508)[0] in range(785,793)
 on=snap('on')
 write("campaign",12508,"H",90)
 step(12);dim=snap('dim')
 print('wall luma',off,on,dim,flush=True)
 assert off<dim<on
 # Instrument the underwater pool at NyLeve actor 459 and grant SCUBA.
 write('campaign_player',0,'6i',6932<<16,-77<<16,-783<<16,0,0,0)
 write('campaign_player',28,'i',0)
 write('campaign',12514,'H',1200)
 step(70)
 snap('underwater')
 oxygen=read('campaign','H',12514)[0]
 y=read('campaign_player','i',4)[0]
 print('SCUBA',oxygen,'height',y,flush=True)
 assert 1170<oxygen<1200
 step(22,[0])
 rise=read('campaign_player','i',4)[0]-y
 print('B rise',rise/65536,flush=True)
 assert rise>0
 snap('rise')
 write("campaign_player",32,"i",0)
 step(40);snap('dead')
 step(125);snap('recovery')
 step(5,[8]);step(220);snap('restart')
 print('restart hp',read('campaign_player','i',32),flush=True)
 assert read('campaign_player','i',32)[0]>0
 info()
 # Save a distinctive health value, die, open recovery early with L
 # and choose the first occupied slot instead of restarting.
 write('campaign_player',32,'i',73)
 step(8)
 for key in [3,4,4,8,8]:step(5,[key]);step(12)
 step(45);snap('saved')
 for key in [0,0]:step(5,[key]);step(12)
 step(35)
 write('campaign_player',32,'i',0)
 step(76);step(5,[10]);step(16);snap('early')
 step(5,[5]);step(12);step(5,[8]);step(270)
 snap('loaded')
 print('loaded hp',read('campaign_player','i',32),flush=True)
 assert read('campaign_player','i',32)[0]==73
 info()
finally:s.close()

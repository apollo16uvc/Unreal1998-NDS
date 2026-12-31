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
 step(6,[3]);step(210);info()
 step(6,[2,3]);step(200);info()
 def set_ram(k,off,*values):
    ctypes.memmove(s.ram+w.symbols[k]-0x02000000+off,struct.pack('<%di'%len(values),*values),len(values)*4)
 states=read('campaign','I',4)[0]
 def state(i):return s.read(states+44*i,'11i')
 def visit(slot,offset,count,label):
    x,y,z=state(slot)[8:]
    set_ram('campaign_player',32,100,0)
    hp=[]
    for tick in range(60):
        set_ram('campaign_player',0,x*65536,y*65536,z*65536,0,0,0)
        set_ram('retail_camera',12,0,-200)
        step()
        hp.append(read('campaign_player','i',32)[0])
        if tick in (5,20,45,59):
            live=sum(state(946+offset+j)[2] for j in range(count))
            print(label,tick,'hp',hp[-1],'members',live,'leader',state(slot),'first',state(946+offset),flush=True)
            snap(f'{label}{tick}')
    assert live==count
    info()
    return min(hp)
 assert visit(841,33,7,'passive')==100
 assert visit(781,23,10,'hostile')<100
 visit(631,0,6,'swarm')
finally:s.close()

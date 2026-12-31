"""melonDS fixed camera and crowd test for R108/R109. Run from a built project."""
from pathlib import Path
import ctypes,sys,struct
src=Path(__file__).parent
sys.path.insert(1,'tools')
sys.argv.extend(['--fast-route','--route',str(src/'route.csv'),'--rooms',str(src/'required-rooms.json')])
import vortex_walkthrough as w
c=w.Controller()
s=w.Session(w.args.core,w.args.rom,c.input)
out=w.args.out
baseline=w.rom_hash=='856345cdbd7dbe729e2bcdbab26cfbdac95ecde3404eb8cb7817dee1416ee95a'
print('ROM',w.rom_hash,flush=True)
world=(out/'world.txt').open('w')

def step(n=1,keys=()):
    c.pointer=None;c.keys=set(keys)
    for _ in range(n):s.step()
def read(k,fmt='I',off=0):return s.read(w.symbols[k]+off,fmt)
def write(addr,fmt,*args):
    data=struct.pack('<'+fmt,*args)
    assert 0x02000000<=addr and addr+len(data)<=0x02400000
    ctypes.memmove(s.ram+addr-0x02000000,data,len(data))
def pose(name,v,actors=()):
    ny=read('current_map')[0]
    states=read('campaign','I',4)[0]
    req=w.symbols['renderer_probe']
    seq=s.frame
    write(req,'8i',0x4d495252,*v,0,seq)
    samples={}
    for _ in range(18):
        for slot,x,y,z in actors:
            write(states+44*slot,'11i',0,0,1,0,0,0,150,8192,x,y,z)
        step()
        info=read('renderer_probe','32I',32)
        if info[0]==seq:
            samples[info[1]]=info[30:32]
            if not baseline:
                assert sum(info[8:13])==info[30] and not info[12], (name,info)
    res=read('renderer_probe','32I',32)
    assert res[0]==seq
    if ny:
        ids=read('visible_triangles',str(res[2])+'H')
        assert len(set(ids))==res[2],name
        print(name,*v,len(ids),*ids,file=world,flush=True)
    assert len(samples)>1,name
    for eligible,missed in samples.values():
        assert missed==0,(name,eligible,missed)
        if name.startswith(('pan','hill','group')) or name in ('vpair','vdoor','vloaded','rear'):
            assert eligible>=max(1,len(actors)),(name,eligible,actors)
    protected=read('protected_faces')[0] if 'protected_faces' in w.symbols else -1
    assert res[2]>=protected
    assert read('diagnostic_hw_polygons')[0]<=2048 and read('diagnostic_hw_vertices')[0]<=6144
    print(name,'world',res[2],res[3],'pinned',protected,'models',res[20:22],'lod',res[23:26],'enemies',res[30:32],'tiers',res[8:13] if not baseline else 'n/a','frames',len(samples),
          'hardware',read('diagnostic_hw_polygons'),read('diagnostic_hw_vertices'),flush=True)
    for k in ['diagnostic_overflows','diagnostic_underflows','vram_registry_failures','vram_address_errors']:
        assert not read(k)[0],k
    s.latest.save(out/(name+'.png'))
    write(req,'8i',*([0]*8))

try:
    step(190)
    step(6,[3]);step(240)
    assert read('current_map')[0]==0
    pose('vortex',(3723,-3947,3468,7264,127))
    pose('vpair',(3723,-3947,3468,8192,0),[(573,4210,-3950,3318),(586,4210,-3950,3618)])
    pose('vloaded',(2068,-3888,7344,25978,-82),[(573,1768,-3890,7194),(586,1768,-3890,7364)])
    pose('vdoor',(6263,-3947,2452,24894,1620),[(573,5950,-3930,2352),(586,5950,-3930,2552)])
    step(6,[2,3]);step(220)
    assert read('current_map')[0]==1
    for _ in range(24):
        write(w.symbols['combat']+88,'I',3)
        write(w.symbols['combat'],'i',1)
        step()
    for name,v in [('corridor',(3000,1098,-8927,23557,-783)),('gap',(2768,1098,-8745,20507,-27)),('gap2',(2491,1098,-8194,24412,410)),('fire',(2500,-3690,2830,12800,-400))]:
        pose(name,v)
    for i,yaw in enumerate([15100,16500,17800,18443,19000,19900,20900]):
        pose('pan'+str(i),(3000,1098,-8927,yaw,0))
    pose('stair',(2491,1098,-8194,19899,0))
    pose('rear',(2768,1098,-8745,8192,0))
    pose('near',(3060,1098,-8745,24576,0))
    for n in [1,2,3,4]:
        pose('group'+str(n),(3000,1098,-8927,16384,0),[(714,2950,1095,-8755),(772,3060,1095,-8755),(690,3010,1200,-8745),(880,2900,1160,-8755)][:n])
    for n in [1,2,3,4,5]:
        pose('hill'+str(n),(11200,2850,9900,28700,-540),[(714,10850,2820,9550),(772,10950,2820,9450),(880,10750,2840,9650),(690,11050,2930,9420),(696,10650,2810,9770)][:n])
finally:
    world.close()
    s.close()

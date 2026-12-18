import ctypes,struct,sys,json
from pathlib import Path
from libretro_session import Session
rev=sys.argv[1]
root=Path(__file__).parent
sym={r[3]:int(r[0],16) for line in ((root if rev=='53' else root.parent/'vortex51')/'symbols.txt').read_text().splitlines() if len(r:=line.split())==4}
s=Session('tooling/desmume_libretro.so','unreal-ds.nds' if rev=='53' else f'history/{rev}/unreal-ds.nds',lambda *args:0)
def get(k):return s.read(sym[k],'I')[0]
def write(k,offset,data):ctypes.memmove(s.ram+sym[k]+offset-0x2000000,data,len(data))
for i in range(320):s.step()
from PIL import Image
out=Image.new("RGB",(768,160))
for n,(x,y,z,yaw,pitch) in enumerate([(-2987,-5683,206,313.3,5.4),(-3280,-5683,370,0,4),(-3570,-5683,212,44,5)],1):
    for j in range(24):
        write('renderer_probe',0,struct.pack('<8i',0x4d495252,x,y+85,z,round(yaw*32768/360),round(pitch*32768/360),1,n))
        s.step()
    out.paste(s.latest.crop((0,0,256,160)),((n-1)*256,0))
out.save(root/f'handle{rev}.png')
s.close()

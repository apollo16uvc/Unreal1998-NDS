"""Integration test only. Install a virtual block driver in the normal
homebrew DLDI reservation of a disposable ROM copy. The shipping file
remains unpatched. The DS filesystem code handles FAT and all files."""
import ctypes as C,struct,sys
from pathlib import Path
from libretro_session import Session
out=Path(__file__).parent
symbols={l.split()[-1]:int(l.split()[0],16) for l in Path('build/symbols.txt').read_text().splitlines() if l.strip()}
path=Path('build/test77.nds')
disk=Path('build/card77.img')
write=sys.argv[1]=='write'
card=bytearray(8192*512) if write else bytearray(disk.read_bytes())
if write:
    card[:11]=b'\xeb\x3c\x90TESTCARD'
    struct.pack_into('<HBHBHHBHHHII',card,11,512,1,1,1,512,8192,248,32,63,255,0,0)
    card[36]=128;card[38]=41;card[43:62]=b'UNREAL DS  FAT16   '
    card[510:516]=b'\x55\xaa\xf8\xff\xff\xff'
rom=bytearray(Path('unreal-ds.nds').read_bytes())
off=rom.index(b'\xed\xa5\x8d\xbf Chishm')
base=struct.unpack_from('<I',rom,off+64)[0]
assert rom[off+15]>=12
box=base+1024
struct.pack_into('<I',rom,off+68,base+4096)
struct.pack_into('<4s7I',rom,off+96,b'TEST',3,base+128,base+128,base+136,base+144,base+128,base+128)
# ARM DLDI entry points. startup/inserted/clear/shutdown return true.
# read/write publish sector index, count and buffer, then wait for the host.
ops=[0xe3a00001,0xe12fff1e,0xe3a03001,0xea000000,0xe3a03002,
     0xe59fc014,0xe88c000f,0xe59c000c,0xe3500000,0x1afffffc,0xe3a00001,0xe12fff1e,box]
struct.pack_into('<13I',rom,off+128,*ops)
rom[off+1024:off+1040]=bytes(16)
path.write_bytes(rom)
held=set();pointer=None
def control(t,port,device,index,button):
    if port:return 0
    if device==1:return int(button in held)
    if device==6 and pointer:
        if button==2:return 1
        if button==0:return int((pointer[0]+.5)/256*65536-32768)
        if button==1:return int((192+pointer[1]+.5)/384*65536-32768)
    return 0
s=Session('tooling/desmume_libretro.so',str(path),control)
counts=[0,0,0]
def val(name):return s.read(symbols[name],'I')[0]
def ticks():return s.read(symbols['campaign']+2060,'I')[0]
def settings():return s.read(symbols['menu_settings'],'12i')
def step(n):
    for _ in range(n):
        s.step()
        start,count,ptr,op=s.read(box,'4I')
        if op not in (1,2):continue
        assert 0x02000000<=ptr and ptr+count*512<=0x02400000 and start+count<=8192,(start,count,hex(ptr),op)
        counts[op]+=count
        i=start*512;j=i+count*512;buf=s.ram+ptr-0x02000000
        if op==1:C.memmove(buf,bytes(card[i:j]),j-i)
        else:card[i:j]=C.string_at(buf,j-i)
        C.memset(s.ram+box+12-0x02000000,0,4)
def snap(name):
    print(name,s.frame,counts,hex(val('root')),settings(),ticks(),flush=True)
    s.latest.save(out/(name+'.png'))
def tap(x,y,wait=25):
    global pointer
    pointer=x,y;step(6);pointer=None;step(wait)
step(425);snap('cardboot')
assert val('root')
tap(210,179)
if write:
    tap(100,116);tap(170,77);tap(170,103);tap(210,179,70)
    tap(100,90);tap(170,90);tap(210,179,70)
    tap(110,14);tap(110,90,145);snap('cardstart')
    assert settings()[8:]==(0,0,2,1) and ticks()>0
    held.add(3);step(6);held.clear();step(25)
    tap(100,126);tap(90,48,490);snap('cardsaved')
    assert counts[2]>50
    disk.write_bytes(card)
else:
    assert settings()[8:]==(0,0,2,1)
    tap(100,38,190);snap('cardload');tap(90,48,45);snap('cardrestoring');step(245);snap('cardresume')
    assert ticks()>110 and val('render_epoch')>0 and ticks()>val('render_epoch')+70
print('PASS',sys.argv[1],flush=True)
s.close();path.unlink()

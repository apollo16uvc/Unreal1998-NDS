"""Explicit RAM-assisted weapon bench, not a campaign walkthrough.

Relocates the player to the real pistol, then reuses that actor as four test
WeaponPowerUp pickups. Pickup handling, weapon simulation, animation, audio,
projectiles and rendering all execute inside the unmodified campaign ROM.
"""
import argparse,ctypes as C,json,pathlib,struct,subprocess,wave
from PIL import Image,ImageDraw
from libretro_session import Session
p=argparse.ArgumentParser();p.add_argument('--rom',default='unreal-ds.nds');p.add_argument('--symbols',default='build/symbols.txt');p.add_argument('--out',required=True);a=p.parse_args()
out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=True)
symbols={q[3].split('.')[0]:int(q[0],16) for line in pathlib.Path(a.symbols).read_text().splitlines() if len(q:=line.split())==4}
raw=pathlib.Path('build/campaign/vortex/Vortex2.uds').read_bytes();header=struct.unpack_from('<32I',raw)
chunks={}
for n in range(header[3]):
 k,o,count,stride=struct.unpack_from('<4I',raw,128+n*16);chunks[k]=(o,count,stride)
offset,count,stride=chunks[12]
index=next(i for i in range(count) if struct.unpack_from('<H',raw,offset+i*stride)[0]==25)
actor=list(struct.unpack_from('<4H3h3H16i',raw,offset+index*stride))
keys=set()
s=Session('tooling/desmume_libretro.so',a.rom,lambda t,port,device,idx,button:int(not port and device==1 and button in keys))
def write(address,fmt,*v):
 data=struct.pack('<'+fmt,*v);assert 0x02000000<=address<0x02400000-len(data);C.memmove(s.ram+address-0x02000000,data,len(data))
for _ in range(180):s.step()
base=s.read(symbols['loaded_map'],'I')[0];states=s.read(symbols['campaign']+4,'I')[0]
player=symbols['campaign_player'];camera=symbols['retail_camera'];combat=symbols['combat'];campaign=symbols['campaign']
write(player,'3i',*(x*65536 for x in actor[4:7]));write(player+12,'3i',0,0,0);write(player+32,'i',200)
write(camera+12,'3i',8192,0,0)
for _ in range(120):
 s.step()
 if s.read(combat+88,'I')[0]&1:break
assert s.read(combat+88,'I')[0]&1,'Real pistol pickup failed'
start=s.read(campaign+2060,'I')[0];stage=-1;records=[];last_tick=-1;preview=0
encoder=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','512x220','-r','15','-i','-','-an','-c:v','libx264','-preset','veryfast','-crf','22','-pix_fmt','yuv420p',str(out/'silent.mp4')],stdin=subprocess.PIPE)
s.pcm.clear()
while True:
 tick=s.read(campaign+2060,'I')[0]-start
 if tick>=5*16*60:break
 current=tick//960;phase=tick%960
 if current!=stage:
  stage=current
  if stage:
   pos=s.read(player,'3i');actor[0]=30;actor[2]=actor[3]=0;actor[4:7]=[v//65536 for v in pos];actor[7]=actor[8]=50;actor[10:]=[0]*16
   write(base+offset+index*stride,'4H3h3H16i',*actor);write(states+index*44,'3I',0,0,1)
  print('Testing stage',stage,flush=True)
 # Idle, primary, released charge, then full held charge for each form.
 keys={8} if 240<=phase<250 else {1} if 360<=phase<390 or 480<=phase<900 else set()
 s.step()
 if s.frame%4==0 and s.latest:
  image=Image.new('RGB',(512,220));image.paste(s.latest.crop((0,0,256,192)),(0,20));image.paste(s.latest.crop((0,192,256,384)),(256,20));draw=ImageDraw.Draw(image)
  action='select / upgrade / idle' if phase<240 else 'primary fire' if phase<360 else 'release secondary after 0.5s' if phase<480 else 'hold secondary: automatic full discharge'
  draw.text((4,3),f'Dispersion form {stage+1}/5 | {action}',fill='white');draw.text((4,211),'RAM-assisted weapon test; original pickup logic; no campaign additions',fill='white')
  encoder.stdin.write(image.tobytes())
  if preview<stage or phase in range(180,185):
   image.save(out/f'form-{stage}.png');preview=stage
 if tick!=last_tick and tick%30<2:
  b=s.read(combat,'40I');records.append(dict(tick=tick,stage=b[23],state=b[24],ammo=b[6],shots=b[8],charge=b[31],damage=b[36],tier=b[37],alt=b[38],free_ram=s.read(symbols['ram_free_bytes'],'I')[0],texture=s.read(symbols['texture_vram_bytes'],'I')[0],palette=s.read(symbols['palette_vram_bytes'],'I')[0]))
 last_tick=tick
encoder.stdin.close();assert encoder.wait()==0
with wave.open(str(out/'audio.wav'),'wb') as w:w.setparams((2,2,round(s.av.timing.sample_rate),0,'NONE',''));w.writeframes(s.pcm)
s.close();(out/'telemetry.json').write_text(json.dumps(records,indent=2))
subprocess.run(['ffmpeg','-y','-loglevel','error','-i',str(out/'silent.mp4'),'-i',str(out/'audio.wav'),'-c:v','copy','-c:a','aac','-b:a','64k','-shortest','-movflags','+faststart',str(out/'video.mp4')],check=True)

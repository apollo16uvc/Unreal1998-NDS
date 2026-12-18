"""Record 60 seconds of emulated DS play with stereo sound and RAM telemetry."""
import argparse
import array
import hashlib
import json
import math
import pathlib
import statistics
import subprocess
import time
import wave
from libretro_session import Session

parser=argparse.ArgumentParser()
parser.add_argument('--core',default='tooling/desmume_libretro.so')
parser.add_argument('--rom',default='unreal-ds.nds')
parser.add_argument('--symbols',default='build/symbols.txt')
parser.add_argument('--out',required=True)
args=parser.parse_args()
out=pathlib.Path(args.out);out.mkdir(parents=True,exist_ok=True)

def phase(t):
    for boundary,name in [(4,'startup/idle'),(9,'forward collision'),(14,'strafe and turn'),
                          (20,'dispersion firing'),(27,'automag firing'),(32,'touch aiming'),
                          (36,'pause and music toggles'),(40,'resume and move'),
                          (44,'chamber/package/return'),(49,'vertical movement'),
                          (53,'firing and rotation stress'),(56,'pause then reset'),(60.1,'final idle')]:
        if t<boundary:return name

def pulse(t,start,length=.20):
    return start<=t<start+length

def controls(t,port,device,index,button):
    if port:return 0
    keys=set()
    if 4<=t<9:keys.add(4)
    if 9<=t<11:keys.add(7)
    if 11<=t<14:keys.update((6,11))
    if 14<=t<20:keys.add(8)
    if pulse(t,20):keys.add(2)
    if 20.5<=t<27:keys.add(8)
    if 23<=t<26:keys.add(10)
    if pulse(t,32) or pulse(t,36):keys.add(3)
    if 32.5<=t<35.5:keys.update((4,8))
    if 36.5<=t<40:keys.update((4,11))
    if pulse(t,40) or pulse(t,43.5):keys.add(9)
    if pulse(t,41) or pulse(t,42):keys.add(8)
    if 44<=t<46:keys.add(1)
    if 46<=t<49:keys.add(0)
    if 49<=t<53:keys.update((8,11,7))
    if pulse(t,53):keys.add(3)
    if pulse(t,54):keys.update((10,11,2))
    if device==1:return int(button in keys)
    pointer=None
    if 27<=t<29:
        pointer=(int(100+(t-27)*25),int(120-(t-27)*15))
    elif 29.5<=t<31.5:
        pointer=(int(160-(t-29.5)*20),int(80+(t-29.5)*12))
    elif pulse(t,33) or pulse(t,34):
        pointer=(230,180)
    if device==6 and pointer:
        if button==2:return 1
        if button==0:return int((pointer[0]+.5)/256*65536-32768)
        if button==1:return int((192+pointer[1]+.5)/384*65536-32768)
    return 0

symbols={}
for line in pathlib.Path(args.symbols).read_text().splitlines():
    parts=line.split()
    if len(parts)==4:symbols[parts[3]]=int(parts[0],16)
def address(name):
    matches=[v for k,v in symbols.items() if k==name or k.startswith(name+'.')]
    if len(matches)!=1:raise RuntimeError('Expected one ELF symbol: '+name)
    return matches[0]
addresses={k:address(k) for k in ['retail_camera','combat','cached_stats','vblank_counter','fps','music_muted']}
session=Session(args.core,args.rom,controls)
fps= session.av.timing.fps
frames=math.ceil(60*fps)
encoder_log=(out/'encoder.log').open('w')
encoder=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','warning','-y','-f','rawvideo','-pixel_format','rgb24',
                          '-video_size','256x384','-framerate',str(fps),'-i','pipe:0',
                          '-vf','scale=512:768:flags=neighbor','-r','60','-t','60','-c:v','libx264',
                          '-preset','veryfast','-crf','18','-pix_fmt','yuv420p',str(out/'silent.mp4')],
                         stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=encoder_log)
telemetry=[];started=time.monotonic();last_phase=None;captured=set()
for index in range(frames):
    t=index/fps
    session.step()
    if session.latest is None:raise RuntimeError('Missing emulator video')
    encoder.stdin.write(session.latest.tobytes())
    cam=session.read(addresses['retail_camera'],'6i')
    combat=session.read(addresses['combat'],'22i')
    stats=session.read(addresses['cached_stats'],'3I')
    row=dict(t=round(t,4),phase=phase(t),position=cam[:3],yaw=cam[3],pitch=cam[4],paused=cam[5],
             weapon=combat[0],ammo=combat[6:8],shots=combat[8],drawn=stats[0],omitted=stats[1],visited=stats[2],
             fps=session.read(addresses['fps'],'I')[0],muted=session.read(addresses['music_muted'],'I')[0])
    telemetry.append(row)
    second=int(t)
    if second not in captured:
        session.latest.save(out/f'frame-{second:02d}.png');captured.add(second)
    if phase(t)!=last_phase:
        print(f'{t:05.1f}s {phase(t)}; fps={row["fps"]} pos={row["position"]} shots={row["shots"]}',flush=True)
        last_phase=phase(t)
encoder.stdin.close()
if encoder.wait()!=0:raise RuntimeError('Video encoding failed')
encoder_log.close()
samples=array.array('h',session.pcm)
with wave.open(str(out/'audio.wav'),'wb') as audio:
    audio.setnchannels(2);audio.setsampwidth(2);audio.setframerate(int(session.av.timing.sample_rate));audio.writeframes(session.pcm)
session.close()
subprocess.run(['ffmpeg','-hide_banner','-loglevel','warning','-y','-i',str(out/'silent.mp4'),'-i',str(out/'audio.wav'),
                '-c:v','copy','-c:a','aac','-b:a','160k','-t','60','-movflags','+faststart',str(out/'video.mp4')],check=True)
(out/'telemetry.json').write_text(json.dumps(telemetry,separators=(',',':')))
summary=dict(emulated_seconds=frames/fps,recording_seconds=60,frontend_fps=fps,frames=frames,
             ram_bytes=session.ram_size,
             wall_seconds=round(time.monotonic()-started,2),rom_sha256=hashlib.sha256(pathlib.Path(args.rom).read_bytes()).hexdigest(),
             max_drawn=max(r['drawn'] for r in telemetry),max_omitted=max(r['omitted'] for r in telemetry),
             audio_peak=max(map(abs,samples)),audio_rms=round(math.sqrt(sum(v*v for v in samples)/len(samples))),phases={})
for name in dict.fromkeys(r['phase'] for r in telemetry):
    rows=[r for r in telemetry if r['phase']==name]
    values=[r['fps'] for r in rows if r['fps']>0]
    summary['phases'][name]=dict(fps_min=min(values) if values else 0,fps_median=statistics.median(values) if values else 0,
                               shots_start=rows[0]['shots'],shots_end=rows[-1]['shots'],
                               position_start=rows[0]['position'],position_end=rows[-1]['position'])
(out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2),flush=True)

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

from campaign_controls import phase,controls

symbols={}
for line in pathlib.Path(args.symbols).read_text().splitlines():
    parts=line.split()
    if len(parts)==4:symbols[parts[3]]=int(parts[0],16)
def address(name):
    matches=[v for k,v in symbols.items() if k==name or k.startswith(name+'.')]
    if len(matches)!=1:raise RuntimeError('Expected one ELF symbol: '+name)
    return matches[0]
addresses={k:address(k) for k in ['retail_camera','combat','cached_stats','vblank_counter','fps','music_muted','current_map','campaign_player','mover_drawn','mover_omitted','submitted_geometry','profile_physics','profile_visibility','profile_submission','prop_polygons','prop_omitted','render_epoch']}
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
    player=session.read(addresses['campaign_player'],'10i')
    row.update(map=session.read(addresses['current_map'],'i')[0],health=player[8],armor=player[9],grounded=player[7],mover_polygons=session.read(addresses['mover_drawn'],'I')[0],mover_omitted=session.read(addresses['mover_omitted'],'I')[0],submitted_geometry=session.read(addresses['submitted_geometry'],'I')[0])
    row.update({key:session.read(addresses[key],'I')[0] for key in ('profile_physics','profile_visibility','profile_submission')})
    row['render_epoch']=session.read(addresses['render_epoch'],'I')[0]
    row.update(prop_polygons=session.read(addresses['prop_polygons'],'I')[0],prop_omitted=session.read(addresses['prop_omitted'],'I')[0])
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
             test_scope='Inputs only; debug map switch, not a completed campaign playthrough',
             max_combined_geometry=max(r['submitted_geometry'] for r in telemetry),
             max_mover_omitted=max(r['mover_omitted'] for r in telemetry),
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

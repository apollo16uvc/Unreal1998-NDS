"""Paused-camera renderer inspection. This is explicitly NOT a gameplay run.

Writes only the paused debug camera, visiting planned room viewpoints; leaves
inventory, actors, events and player position untouched. Initial campaign state.
"""
import ctypes as C,json,pathlib,struct,subprocess
from PIL import Image,ImageDraw,ImageFont
from libretro_session import Session

out=pathlib.Path('build/vortex-room-inspection');out.mkdir(exist_ok=True)
symbols={p[3]:int(p[0],16) for line in pathlib.Path('build/symbols.txt').read_text().splitlines() if len(p:=line.split())==4}
areas=[];seen=set()
for path in ['build/vortex-survey-r2-areas.json','build/vortex-cell-branch-areas.json']:
    for a in json.loads(pathlib.Path(path).read_text()):
        if a['name'] not in seen and not a['name'].startswith('Return'):
            areas.append(a);seen.add(a['name'])
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',11)
session=Session('tooling/desmume_libretro.so','unreal-ds.nds',lambda *args:0)
for _ in range(180):session.step()
fps=20;views=8;repeat=8
encoder=subprocess.Popen(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','rawvideo','-pixel_format','rgb24','-video_size','512x224','-framerate',str(fps),'-i','pipe:0','-vf','fps=20','-c:v','libx264','-preset','veryfast','-crf','20','-pix_fmt','yuv420p','-movflags','+faststart',str(out/'video.mp4')],stdin=subprocess.PIPE)
manifest=[]
for i,area in enumerate(areas):
    x,y,z=area['position'];manifest.append(dict(name=area['name'],t=i*views*repeat/fps,position=[x,y+85,z]))
    for view in range(views):
        camera=(x,y+85,z,view*32768//views,0,1)
        # A frontend frame can stop ARM9 midway through submission. Hold each
        # pose until culling and draw matrices have both settled at that pose.
        for _ in range(60):
            C.memmove(session.ram+symbols['retail_camera']-0x02000000,struct.pack('<6i',*camera),24)
            session.step()
        top=session.latest.crop((0,0,256,192));bottom=session.latest.crop((0,192,256,384))
        canvas=Image.new('RGB',(512,224),'#171b22');canvas.paste(top,(0,32));canvas.paste(bottom,(256,32));draw=ImageDraw.Draw(canvas)
        draw.text((5,2),'PAUSED CAMERA DIAGNOSTIC — NOT GAMEPLAY TRAVERSAL',font=font,fill='#ffcb70')
        draw.text((5,17),f'{i+1}/{len(areas)}  {area["name"]}',font=font,fill='white')
        for _ in range(repeat):encoder.stdin.write(canvas.tobytes())
        if view==2:canvas.save(out/f'room-{i:02}.png')
    print(area['name'],flush=True)
encoder.stdin.close();assert encoder.wait()==0;session.close()
(out/'manifest.json').write_text(json.dumps(dict(scope=__doc__,method='Eight settled cardinal/diagonal camera poses per room; edited silent slideshow, not a continuous flight',rooms=manifest,seconds=len(areas)*views*repeat/fps),indent=2)+'\n')

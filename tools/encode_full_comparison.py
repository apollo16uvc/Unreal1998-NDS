"""Encode a small full preview plus sharper, continuous chapter parts."""
import json,pathlib,subprocess
root=pathlib.Path('build/full-comparison');manifest=json.loads((root/'manifest.json').read_text());source=root/'master.mov'
def encode(output,bitrate,audio,start=0,duration=None):
    inputs=['-ss',str(start),'-i',str(source)]
    if duration is not None:inputs+=['-t',str(duration)]
    log=root/(output.stem+'-pass')
    base=['ffmpeg','-hide_banner','-loglevel','error','-y',*inputs,'-map','0:v:0','-c:v','libx264','-preset','slow','-profile:v','baseline','-pix_fmt','yuv420p','-b:v',str(bitrate)+'k','-passlogfile',str(log)]
    subprocess.run(base+['-pass','1','-an','-f','null','/dev/null'],check=True)
    subprocess.run(base+['-pass','2','-map','0:a:0','-c:a','aac','-b:a',str(audio)+'k','-movflags','+faststart',str(output)],check=True)
    assert output.stat().st_size<4700000,(output,output.stat().st_size)
    print(output.name,output.stat().st_size,flush=True)
encode(pathlib.Path('/workspace/unreal-ds-full-before-after.mp4'),84,32)
starts=[0,next(c['comparison_start'] for c in manifest['chapters'] if c['label']=='Steam duct'),next(c['comparison_start'] for c in manifest['chapters'] if c['label']=='Dispersion Pistol'),manifest['duration']]
parts=[]
for i,(start,end) in enumerate(zip(starts,starts[1:]),1):
    output=pathlib.Path(f'/workspace/unreal-ds-full-before-after-part-{i}.mp4');encode(output,240,48,start,end-start)
    parts.append(dict(file=str(output),comparison_start=start,comparison_end=end,bytes=output.stat().st_size))
manifest['deliverables']=dict(full='/workspace/unreal-ds-full-before-after.mp4',parts=parts)
(root/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')

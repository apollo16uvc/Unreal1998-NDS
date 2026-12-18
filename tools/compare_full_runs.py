"""Milestone-align two complete input-only runs, retaining all source time.

Each shorter chapter holds its final video frame with an explicit label while
the other run catches up. Comparison audio comes from AFTER, with silence for
its alignment holds. No gameplay is accelerated or intentionally removed.
"""
import argparse,array,hashlib,json,math,pathlib,statistics,subprocess,wave
p=argparse.ArgumentParser();p.add_argument('--before',required=True,type=pathlib.Path);p.add_argument('--after',required=True,type=pathlib.Path);p.add_argument('--out',required=True,type=pathlib.Path);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
def probe(path):
    return json.loads(subprocess.check_output(['ffprobe','-v','error','-show_entries','format=duration','-of','json',str(path)]))['format']
def load(folder):
    summary=json.loads((folder/'summary.json').read_text());assert summary['completed'] and not summary['failure'],summary
    validation=json.loads((folder/'validation.json').read_text());assert all(validation['checks'].values())
    rows=json.loads((folder/'telemetry.json').read_text());duration=float(probe(folder/'video.mp4')['duration'])
    events=[('Start',0.)]
    for label,check in [('Translator',lambda r:r.get('translator_visible')),('Ventilation',lambda r:r.get('waypoint',0)>=18),('Steam duct',lambda r:r.get('waypoint',0)>=34),('Medbay',lambda r:r.get('waypoint',0)>=62),('Dispersion Pistol',lambda r:r.get('weapon',-1)==0),('Cargo control',lambda r:r.get('waypoint',0)>=92),('Cargo boarding',lambda r:r.get('waypoint',0)>=97),('Upper cargo deck',lambda r:r.get('waypoint',0)>=99),('Emergency glass',lambda r:r.get('shots',0)>0),('NyLeve - real exit',lambda r:r['map']==1)]:
        t=next(r['t'] for r in rows if check(r));assert t>events[-1][1],(label,t,events[-1]);events.append((label,t))
    events.append(('End',duration));active=[r for r in rows if r['map']==0 and r.get('fps',0)>0 and r.get('render_epoch',1)%2==0]
    fps=[r['fps'] for r in active];peak=clip=energy=count=0
    with wave.open(str(folder/'audio.wav')) as w:
        while raw:=w.readframes(65536):
            v=array.array('h',raw);peak=max(peak,max(map(abs,v)));clip+=sum(abs(n)>=32767 for n in v);energy+=sum(n*n for n in v);count+=len(v)
    stats=dict(seconds=duration,exit_seconds=events[-2][1],rom_sha256=summary['rom_sha256'],ending_health=rows[-1]['health'],fps_median=statistics.median(fps),fps_min=min(fps),fps_below_30_percent=round(100*sum(n<30 for n in fps)/len(fps),1),minimum_free_ram=min(r['ram_free_bytes'] for r in active),maximum_world_omitted_source_triangles=max(r.get('world_omitted_triangles',r['world_omitted']) for r in active),maximum_candidate_prop_polygons_omitted=max(r['prop_omitted'] for r in active),audio_peak=peak,audio_clipped_samples=clip,audio_rms=round(math.sqrt(energy/count)),valid_counter_samples=len(active),profile_median_ms={key:round(statistics.median(r[key] for r in active)*1000/32768,2) for key in ['profile_physics','profile_visibility','profile_submission']})
    return events,stats
before,bstat=load(a.before);after,astat=load(a.after);assert [n for n,t in before]==[n for n,t in after]
manifest=dict(before=bstat,after=astat,method=__doc__,chapters=[]);time=0
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
for i in range(len(before)-1):
    label=before[i][0];bs,be=before[i][1],before[i+1][1];as_,ae=after[i][1],after[i+1][1];bd=be-bs;ad=ae-as_;duration=math.ceil(max(bd,ad)*15)/15
    row=dict(label=label,comparison_start=time,duration=duration,before_start=bs,before_end=be,after_start=as_,after_end=ae,before_hold=duration-bd,after_hold=duration-ad);manifest['chapters'].append(row);time+=duration
    phase=a.out/f'chapter-{i:02}.mov'
    if phase.exists():continue
    inputs=['-ss',str(bs),'-t',str(bd),'-i',str(a.before/'video.mp4'),'-ss',str(as_),'-t',str(ad),'-i',str(a.after/'video.mp4'),'-ss',str(as_),'-t',str(ad),'-i',str(a.after/'audio.wav')]
    filters=[]
    for number,d in [(0,bd),(1,ad)]:
        filters.append(f'[{number}:v]setpts=PTS-STARTPTS,split=2[g{number}][h{number}]')
        filters.append(f'[g{number}]crop=512:384:0:0,scale=256:192:flags=neighbor[game{number}]')
        filters.append(f'[h{number}]crop=512:384:0:384,scale=256:192:flags=neighbor[hud{number}]')
        filters.append(f'[game{number}][hud{number}]hstack=inputs=2,fps=15,tpad=stop_mode=clone:stop_duration={duration-d+.1},trim=duration={duration}[ds{number}]')
    filters.append('[ds0][ds1]hstack=inputs=2,pad=1024:224:0:32:color=0x171b22'+
        f",drawtext=fontfile={font}:text='BEFORE - Game | HUD':fontcolor=white:fontsize=12:x=8:y=2"+
        f",drawtext=fontfile={font}:text='AFTER - Game | HUD':fontcolor=white:fontsize=12:x=520:y=2"+
        f",drawtext=fontfile={font}:text='{label} | Audio AFTER':fontcolor=0xaac6e8:fontsize=10:x=8:y=18"+
        f",drawtext=fontfile={font}:text='Holding for alignment':fontcolor=0xffcb70:fontsize=10:x=300:y=18:enable='gte(t,{bd})'"+
        f",drawtext=fontfile={font}:text='Holding for alignment':fontcolor=0xffcb70:fontsize=10:x=810:y=18:enable='gte(t,{ad})'[v]")
    filters.append(f'[2:a]asetpts=PTS-STARTPTS,apad=whole_dur={duration},atrim=duration={duration}[audio]')
    subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y',*inputs,'-filter_complex',';'.join(filters),'-map','[v]','-map','[audio]','-c:v','libx264','-preset','veryfast','-crf','18','-pix_fmt','yuv420p','-profile:v','baseline','-c:a','pcm_s16le',str(phase)],check=True)
    print(label,round(duration,2),flush=True)
manifest['duration']=time;(a.out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(a.out/'concat.txt').write_text(''.join(f"file 'chapter-{i:02}.mov'\n" for i in range(len(before)-1)))
subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','concat','-safe','0','-i',str(a.out/'concat.txt'),'-c','copy',str(a.out/'master.mov')],check=True)
print('Full comparison seconds',time,flush=True)

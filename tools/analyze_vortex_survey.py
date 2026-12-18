"""Summarize observed area coverage and DS capture limits, without claiming PC parity."""
import argparse,array,hashlib,json,math,pathlib,statistics,wave
p=argparse.ArgumentParser();p.add_argument('capture',type=pathlib.Path);p.add_argument('--areas',required=True,type=pathlib.Path);a=p.parse_args()
rows=json.loads((a.capture/'telemetry.json').read_text());summary=json.loads((a.capture/'summary.json').read_text());areas=json.loads(a.areas.read_text())
vortex=[r for r in rows if r['map']==0]
coverage=[]
for area in areas:
    near=[r for r in vortex if area['waypoint']-1<=r['waypoint']<=area['waypoint']+4 and math.hypot(r['position'][0]-area['position'][0],r['position'][2]-area['position'][2])<590 and abs(r['position'][1]-area['position'][1])<221]
    scans=[r for r in vortex if r.get('inspection')==area['name']]
    coverage.append(dict(name=area['name'],waypoint=area['waypoint'],visited=bool(near),first_t=near[0]['t'] if near else None,inspection_t=scans[0]['t'] if scans else None))
valid=[r for r in vortex if r.get('fps',0)>0 and r.get('render_epoch',1)%2==0]
fps=[r['fps'] for r in valid]
peak=clipped=energy=samples=0
with wave.open(str(a.capture/'audio.wav')) as w:
    while raw:=w.readframes(65536):
        values=array.array('h',raw);peak=max(peak,max(map(abs,values)));clipped+=sum(abs(v)>=32767 for v in values);energy+=sum(v*v for v in values);samples+=len(values)
result=dict(reference_video='https://youtu.be/m4enxe0bpB8',reference_status='NOT VIEWED: network tunnel and browser policy blocked access; no exact-reference timestamps or parity claims',rom_sha256=summary['rom_sha256'],matching_rom=hashlib.sha256(pathlib.Path('unreal-ds.nds').read_bytes()).hexdigest()==summary['rom_sha256'],completed_exit=summary['completed'],failure=summary['failure'],seconds=summary['seconds'],visited=sum(r['visited'] for r in coverage),planned=len(coverage),areas=coverage,audio=dict(peak=peak,clipped_samples=clipped,rms=round(math.sqrt(energy/samples)) if samples else 0),performance=dict(samples=len(valid),median_fps=statistics.median(fps) if fps else None,min_fps=min(fps) if fps else None,max_fps=max(fps) if fps else None,below_30_percent=round(100*sum(v<30 for v in fps)/len(fps),1) if fps else None,max_world_omitted=max((r.get('world_omitted',0) for r in valid),default=0),world_omission_sample_percent=round(100*sum(r.get('world_omitted',0)>0 for r in valid)/len(valid),1) if valid else None,max_props_omitted=max((r.get('prop_omitted',0) for r in valid),default=0),max_ram_used_bytes=max((r.get('ram_used_bytes',0) for r in valid),default=0),min_ram_free_bytes=min((r.get('ram_free_bytes',0) for r in valid),default=0)),limitations=['Area visits require nearby positions and route progress; this is not exhaustive visibility of every surface or a count of all secrets.','Repeated telemetry samples are time-weighted; emulator FPS is not physical DS performance.','Camera-inspection failures are controller limitations unless independently reproduced in game logic.'])
(a.capture/'survey-analysis.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k!='areas'},indent=2))

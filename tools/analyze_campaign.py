"""Validate the input-only two-map emulator capture and preserve limitations."""
import argparse
import array
import json
import math
import pathlib
import statistics
import wave

parser=argparse.ArgumentParser()
parser.add_argument('--before',type=pathlib.Path,default=pathlib.Path('build/campaign-minute'))
parser.add_argument('--after',type=pathlib.Path,default=pathlib.Path('build/campaign-release'))
parser.add_argument('--out',type=pathlib.Path,default=pathlib.Path('build/campaign-analysis.json'))
a=parser.parse_args()
rows=json.loads((a.after/'telemetry.json').read_text());summary=json.loads((a.after/'summary.json').read_text())
before=json.loads((a.before/'summary.json').read_text())
with wave.open(str(a.after/'audio.wav')) as w:
    rate=w.getframerate();channels=w.getnchannels();pcm=array.array('h',w.readframes(w.getnframes()))
def rms(start,end):
    samples=pcm[int(start*rate)*channels:int(end*rate)*channels]
    return round(math.sqrt(sum(v*v for v in samples)/len(samples)))
checks={
 'full_minute':summary['recording_seconds']==60 and summary['frames']==3590,
 'four_mib_emulated_ram':summary['ram_bytes']==4194304,
 'original_vortex_start':any(r['map']==0 and r['health']==12 and r['weapon']==-1 and r['pitch']==8192 for r in rows if 1<r['t']<2),
 'both_maps':all(r['map']==0 for r in rows if 2<r['t']<29) and all(r['map']==1 for r in rows if 32<r['t']<59),
 'world_mover_budget':max(r['submitted_geometry'] for r in rows)<=1500,
 'no_clipped_pcm':not any(v in (-32768,32767) for v in pcm),
 'pause_silent':rms(51,53)==0,
 'music_before_and_after_travel':rms(21,24)>0 and rms(56,59)>0,
}
pause=[r for r in rows if 51<r['t']<53]
checks['pause_freezes_camera']=len({(*r['position'],r['yaw'],r['pitch']) for r in pause})==1
checks['pause_freezes_inventory']=len({(r['health'],r['armor'],r['weapon'],*r['ammo'],r['shots']) for r in pause})==1
result=dict(checks=checks,rom_sha256=summary['rom_sha256'],phases={},
            audio=dict(peak=max(map(abs,pcm)),clipped_samples=sum(v in (-32768,32767) for v in pcm),pause_rms=rms(51,53)),
            limitations=dict(debug_map_switch=True,end_to_end_campaign=False,physical_ds_test=False,
                             worst_world_omissions=summary['max_omitted'],worst_mover_omissions=summary['max_mover_omitted'],
                             all_sampled_phases_at_30fps=all(v['fps_min']>=30 for v in summary['phases'].values())))
for name,phase in summary['phases'].items():
    selected=[r for r in rows if r['phase']==name]
    result['phases'][name]=dict(before_median_fps=before['phases'][name]['fps_median'],after_median_fps=phase['fps_median'],
                              after_min_fps=phase['fps_min'],
                              timing_p95_ms={key:round(sorted(r['profile_'+key] for r in selected)[int(.95*len(selected))]*1024/33513.982,2)
                                             for key in ['physics','visibility','submission']})
a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
if not all(checks.values()):raise SystemExit('Campaign capture validation failed')

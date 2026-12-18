"""Compare before/after recordings and assert the observed regressions are fixed."""
import argparse
import array
import json
import math
import pathlib
import wave

parser=argparse.ArgumentParser()
parser.add_argument('--before',type=pathlib.Path,required=True)
parser.add_argument('--after',type=pathlib.Path,required=True)
parser.add_argument('--output',type=pathlib.Path,required=True)
args=parser.parse_args()

def analyze(folder):
    summary=json.loads((folder/'summary.json').read_text())
    rows=json.loads((folder/'telemetry.json').read_text())
    with wave.open(str(folder/'audio.wav')) as audio:
        rate=audio.getframerate()
        samples=array.array('h',audio.readframes(audio.getnframes()))
    def rms(start,end):
        segment=samples[int(start*rate)*2:int(end*rate)*2]
        return math.sqrt(sum(v*v for v in segment)/len(segment))
    paused=[r for r in rows if 32.5<=r['t']<=35.5]
    wall=[r for r in rows if 8<=r['t']<8.9]
    final=[r for r in rows if r['t']>=58]
    clipped=sum(abs(v)>=32767 for v in samples)
    checks=dict(
        camera_and_aim_frozen_during_pause=len({(*r['position'],r['yaw'],r['pitch']) for r in paused})==1,
        ammo_and_shots_frozen_during_pause=len({(*r['ammo'],r['shots']) for r in paused})==1,
        pause_remains_silent_after_unmute=rms(34.5,35.5)<2,
        reset_restores_music=rms(55,59)>100,
        no_hard_clipped_audio_samples=clipped==0,
        forward_input_stops_at_wall=len({tuple(r['position']) for r in wall})==1,
        both_weapons_exercised={r['weapon'] for r in rows}=={0,1},
        touch_aim_exercised=max(r['pitch'] for r in rows)-min(r['pitch'] for r in rows)>200,
        reset_restores_camera_and_ammo=all(r['position']==[-5074,-4296,1741] and r['ammo']==[999,100] and not r['paused'] for r in final),
        world_draw_cap_respected=max(r['drawn'] for r in rows)<=1500)
    return dict(checks=checks,paused_unmute_rms=round(rms(34.5,35.5),2),reset_resume_rms=round(rms(55,59),2),
                clipped_samples=clipped,total_audio_samples=len(samples),peak_audio=max(map(abs,samples)),
                max_omitted=summary['max_omitted'],rom_sha256=summary['rom_sha256'],phases=summary['phases'])

before,after=analyze(args.before),analyze(args.after)
report=dict(before=before,after=after,
            fps_comparison={k:dict(before=before['phases'][k]['fps_median'],after=after['phases'][k]['fps_median'])
                            for k in before['phases'] if k not in ('chamber/package/return','pause then reset')},
            caveats=['HUD FPS is measured in DeSmuME, not on physical DS hardware.',
                     'Both runs use the same timed input script; frame scheduling can slightly alter the camera path.',
                     'The FPS interval-reset calculation was also corrected; results are scenario observations, not an isolated microbenchmark.',
                     'Triangle-cap omissions remain; neither portal occlusion nor sector streaming is implemented.'])
args.output.write_text(json.dumps(report,indent=2)+'\n')
for name,value in after['checks'].items():print(('PASS' if value else 'FAIL')+': '+name)
print('Paused unmute RMS:',before['paused_unmute_rms'],'->',after['paused_unmute_rms'])
print('Post-reset RMS:',before['reset_resume_rms'],'->',after['reset_resume_rms'])
print('Clipped samples:',before['clipped_samples'],'->',after['clipped_samples'])
if not all(after['checks'].values()):raise SystemExit('One-minute regression checks failed')

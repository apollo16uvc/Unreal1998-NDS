"""Analyze an input-only walkthrough using elapsed emulator time and hardware telemetry."""
import argparse,csv,gzip,hashlib,json,math,pathlib,statistics,subprocess
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
p=argparse.ArgumentParser();p.add_argument('capture',type=pathlib.Path)
for flag,default in [('texture-kib',512),('palette-kib',80),('console-kib',32),('hud-kib',16),('disabled-kib',16),('phase-offset',0)]:p.add_argument('--'+flag,type=int,default=default)
a=p.parse_args();d=a.capture
summary=json.loads((d/'summary.json').read_text())
with gzip.open(d/'telemetry.json.gz','rt') as f:raw=json.load(f)
r=[x for x in raw if x['map']==0];travel=next(x for x in raw if x['map']==1)
# Completion counters advance twice per render: odd while building, even once submitted.
# floor(epoch/2) counts completed submissions even if the CPU is mid-frame at sampling.
w=[]
for second in range(math.ceil(r[0]['t']),math.floor(r[-1]['t'])):
 block=[x for x in r if second<=x['t']<second+1]
 if len(block)<2:continue
 first,last=block[0],block[-1]
 w.append(dict(t=second+.5,fps=(last['render_epoch']//2-first['render_epoch']//2)/(last['t']-first['t']),waypoint=block[len(block)//2]['waypoint']))
completed=[];last_epoch=None
for x in r:
 epoch=x['render_epoch']//2
 if epoch!=last_epoch:completed.append(x);last_epoch=epoch
settled=[x for x in completed if x['t']>=3 and x['profile_submission'] and not x['render_epoch']%2]
# Cached values do not create extra samples; take one observed stable record per render.
seen=set();settled=[x for x in settled if not(x['render_epoch'] in seen or seen.add(x['render_epoch']))]
ms=1024/33513982*1000
quant=lambda vals:dict(min=float(np.min(vals)),p50=float(np.median(vals)),p95=float(np.percentile(vals,95)),max=float(np.max(vals)))
fpsstats=quant([x['fps'] for x in w])
for x in w:x['phase']=next(name for end,name in [(26,'Execution detour / lift'),(52,'Cells / prison gallery'),(71,'Ventilation / upper gallery'),(83,'Armoury'),(108,'Medbay / access halls'),(128,'Weapon / rear machinery'),(144,'Cargo lift'),(10000,'Upper cargo / exit')] if x['waypoint']+a.phase_offset<=end)
phases=[]
for name in dict.fromkeys(x['phase'] for x in w):
 b=[x for x in w if x['phase']==name];lo,hi=min(x['t'] for x in b)-.5,max(x['t'] for x in b)+.5
 samples=[x for x in settled if lo<=x['t']<=hi]
 phases.append(dict(name=name,start=lo,end=hi,fps_median=statistics.median(x['fps'] for x in b),fps_min=min(x['fps'] for x in b),visibility_ms=statistics.median(x['profile_visibility']*ms for x in samples),submission_ms=statistics.median(x['profile_submission']*ms for x in samples),free_min_kib=min(x['ram_free_bytes'] for x in r if lo<=x['t']<=hi)/1024,world_omitted_max=max(x['world_omitted'] for x in samples),prop_omitted_max=max(x['prop_omitted'] for x in samples)))
# Shader/geometry hardware telemetry is slower (every six renders). Preserve all
# observed values for capacity maxima; do not treat them as independent frames.
arm=[x['arm7'] for x in r if x['arm7']['magic'] in (0x44535431,0x44535432)];audio_seq={x['sequence']:x for x in arm};audio=list(audio_seq.values())
rooms={x['name']:x for x in summary['rooms']}
checks=dict(completed=summary['completed'] and not summary['failure'],matching_rom=hashlib.sha256(pathlib.Path('unreal-ds.nds').read_bytes()).hexdigest()==summary['rom_sha256'],real_exit=travel['map']==1 and all(x['map']==1 for x in raw[raw.index(travel):]),original_start=r[0]['health']==12 and r[0]['weapon']==-1,alive=min(x['health'] for x in raw)>0,execution_trigger=rooms.get('Execution room',{}).get('trigger_state',[0,0])[1]>0,armoury=rooms.get('Armoury',{}).get('armour',0)>=100,pistol_fired=max(x['shots'] for x in r)>0,no_debug_keys=all(not(set(x['keys'])&{2,3}) for x in r),ram_sum=all(x['ram_used_bytes']+x['ram_free_bytes']==4194304 for x in r),gpu_limits=max(x['diagnostic_hw_polygons'] for x in r)<=2048 and max(x['diagnostic_hw_vertices'] for x in r)<=6144,arm7_ram=all(x['wram_unavailable']+x['wram_free']==x['wram_total']==98304 for x in arm),no_gpu_fault_reports=max(x['diagnostic_overflows']+x['diagnostic_underflows'] for x in r)==0)
metrics=dict(rom_sha256=summary['rom_sha256'],duration_seconds=summary['seconds'],travel_seconds=travel['t'],checks=checks,rooms=summary['rooms'],average_render_fps=(r[-1]['render_epoch']//2-r[0]['render_epoch']//2)/(r[-1]['t']-r[0]['t']),one_second_fps=fpsstats,seconds_below_20=sum(x['fps']<20 for x in w),seconds_at_least_29=sum(x['fps']>=29 for x in w),window_count=len(w),phases=phases,timing_ms={k:quant([x['profile_'+k]*ms for x in settled]) for k in ('physics','visibility','submission')},main_ram=dict(free_min_bytes=min(x['ram_free_bytes'] for x in r),unavailable_max_bytes=max(x['ram_used_bytes'] for x in r),free_start_bytes=r[0]['ram_free_bytes'],free_end_bytes=r[-1]['ram_free_bytes']),arm7_ram=dict(unavailable_max_bytes=max(x['wram_unavailable'] for x in arm),free_min_bytes=min(x['wram_free'] for x in arm),static_bytes=sorted({x['static_bytes'] for x in arm})),vram=dict(texture_bytes=sorted({x['texture_vram_bytes'] for x in r}),palette_bytes=sorted({x['palette_vram_bytes'] for x in r}),texture_capacity=a.texture_kib*1024,palette_capacity=a.palette_kib*1024,console_reserved=a.console_kib*1024,main_hud_reserved=a.hud_kib*1024,disabled_capacity=a.disabled_kib*1024,total_capacity=671744),geometry=dict(hardware_polygons_max=max(x['diagnostic_hw_polygons'] for x in r),hardware_vertices_max=max(x['diagnostic_hw_vertices'] for x in r),source_polygons_max=max(x['total_scene_polygons'] for x in r),source_vertices_max=max(x['total_scene_vertices'] for x in r),max_world_omitted=max(x['world_omitted'] for x in r),max_props_omitted=max(x['prop_omitted'] for x in r),max_mover_omitted=max(x['mover_omitted'] for x in r),world_budget_affected_windows=sum(any(x['world_omitted'] for x in r if b['t']-.5<=x['t']<b['t']+.5) for b in w),gpu_overflow_intervals=max(x['diagnostic_overflows'] for x in r),raster_underflow_intervals=max(x['diagnostic_underflows'] for x in r)),audio=dict(reports=len(audio),hardware_channels=quant([x['audio_channels'] for x in audio]),reports_at_16=sum(x['audio_channels']==16 for x in audio),actor_sample_cache_max_bytes=max(x.get('sound_cache_bytes',0) for x in r)),scope='Emulated gameplay. Timing samples are phase wall times, not CPU utilization. GPU sampling every six renders; ARM7/audio twice a second. Route phases are waypoint ranges, not exact room boundaries. This file analyzes one ROM; controlled comparisons are reported separately.')
# Worst sustained intervals and their real positions aid targeted follow-up.
metrics['slowest_windows']=[]
for x in sorted(w,key=lambda x:x['fps'])[:8]:
 q=min(r,key=lambda z:abs(z['t']-x['t']));metrics['slowest_windows'].append(dict(x,position=q['position'],camera=q['camera'],world_omitted=q['world_omitted'],props_omitted=q['prop_omitted'],visibility_ms=q['profile_visibility']*ms,submission_ms=q['profile_submission']*ms))
(d/'metrics.json').write_text(json.dumps(metrics,indent=2)+'\n')
with (d/'performance.csv').open('w',newline='') as f:
 c=csv.DictWriter(f,fieldnames=list(w[0]));c.writeheader();c.writerows(w)
fig,axs=plt.subplots(4,1,figsize=(11,11),sharex=True)
t=np.array([x['t'] for x in r]);step=max(1,len(r)//2000);sample=r[::step];ts=[x['t'] for x in sample]
axs[0].plot([x['t'] for x in w],[x['fps'] for x in w],lw=1,label='Completed renders / second');axs[0].axhline(30,color='gray',ls='--',label='30 FPS goal');axs[0].set(ylabel='Rendered FPS',ylim=(0,35));axs[0].legend(loc='lower left')
axs[1].plot(ts,[x['ram_free_bytes']/1024 for x in sample],label='ARM9 main-RAM allocatable estimate');axs[1].plot(ts,[x['arm7']['wram_free']/1024 for x in sample],label='ARM7 WRAM free estimate');axs[1].set(ylabel='Free KiB');axs[1].legend()
axs[2].plot(ts,[x['diagnostic_hw_vertices']/6144*100 for x in sample],label='Hardware vertices / 6144');axs[2].plot(ts,[x['diagnostic_hw_polygons']/2048*100 for x in sample],label='Hardware polygons / 2048');axs[2].set(ylabel='Geometry usage %',ylim=(0,105));axs[2].legend()
axs[3].plot(ts,[x['profile_visibility']*ms for x in sample],label='Visibility wall time');axs[3].plot(ts,[x['profile_submission']*ms for x in sample],label='Submission incl. GPU waits');axs[3].axhline(33.333,color='gray',ls='--');axs[3].set(ylabel='Milliseconds',xlabel='Emulated seconds');axs[3].legend()
for room in summary['rooms']:
 for ax in axs:ax.axvline(room['t'],color='#9a6d13',lw=.8,alpha=.7)
 axs[0].text(room['t']+1,32,room['name'],fontsize=8)
for ax in axs:ax.grid(alpha=.2)
fig.suptitle('Unreal DS: complete Vortex gameplay run — original models, opaque floors\nEmulator measurements; recorded video is 15 FPS independently of game render rate')
fig.tight_layout();fig.savefig(d/'performance.png',dpi=130);plt.close(fig)
print(json.dumps(metrics,indent=2))
assert all(checks.values()),checks

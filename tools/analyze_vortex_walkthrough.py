"""Validate the preserved controller-only walkthrough evidence."""
import argparse
import hashlib
import json
import pathlib

p=argparse.ArgumentParser()
p.add_argument('capture',type=pathlib.Path)
p.add_argument('--rom',type=pathlib.Path,default=pathlib.Path('unreal-ds.nds'))
a=p.parse_args()
summary=json.loads((a.capture/'summary.json').read_text())
rows=json.loads((a.capture/'telemetry.json').read_text())
checkpoints=json.loads(pathlib.Path('build/vortex-checkpoints.json').read_text())
first_travel=next((i for i,row in enumerate(rows) if row['map']==1),None)
vortex=[row for row in rows if row['map']==0]
travel=rows[first_travel] if first_travel is not None else None
checks=dict(
 completed=summary['completed'] and not summary['failure'],
 original_start=bool(vortex) and vortex[0]['health']==12 and vortex[0]['weapon']==-1,
 real_map_travel=first_travel is not None and all(row['map']==1 for row in rows[first_travel:]),
 destination_initialized=bool(vortex) and rows[-1]['map']==1 and rows[-1]['camera'][:3]!=vortex[-1]['camera'][:3],
 player_survived=bool(rows) and min(row['health'] for row in rows)>0,
 pistol_collected=any(row['weapon']==0 for row in vortex),
 pistol_fired=bool(vortex) and max(row['shots'] for row in vortex)>0,
 glass_checkpoint_passed=bool(vortex) and max(row['waypoint'] for row in vortex)>checkpoints[-2]['end_waypoint'],
 no_debug_or_reset_keys=all(not set(row.get('keys',[])) & {2,3} for row in vortex),
 matching_rom=hashlib.sha256(a.rom.read_bytes()).hexdigest()==summary['rom_sha256'],
)
result=dict(checks=checks,rom_sha256=summary['rom_sha256'],travel=travel,
            duration=summary['seconds'],shots=max(row['shots'] for row in vortex),
            ending_health=rows[-1]['health'],scope=summary['test_scope'],
            limitations=['Completes the required route; optional armory and every pickup are not covered.',
                         'This is a walkthrough of the current native DS implementation, not proof of full UnrealScript or visual fidelity.',
                         'RAM is observed for navigation; the controller source performs no memory writes.'])
(a.capture/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
if not all(checks.values()):raise SystemExit('Walkthrough validation failed')

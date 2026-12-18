"""Build the intended Vortex route through pickups and physical controls."""
import pathlib,subprocess,json
route=[];position=None
# Original export identities: translator, cell health, bridge control,
# forcefield control/armor, weapon, cargo control, emergency glass, real exit.
checkpoints=[28,-1180,25,-5908,-4366,1]
summary=[]
for n,target in enumerate(checkpoints):
 command=['build/vortex_nav',str(target)]
 if position:command+=position
 log=pathlib.Path(f'build/vortex-checkpoint-{n}.log')
 with log.open('w') as stream:subprocess.run(command,stdout=stream,stderr=stream,check=True)
 if 'connected=1' not in log.read_text():raise SystemExit('No physical route to checkpoint '+str(target))
 rows=pathlib.Path('build/vortex-route.csv').read_text().splitlines();position=rows[-1].split(',')[:3];route+=rows
 summary.append(dict(target=target,end_waypoint=len(route)-1,position=position))
pathlib.Path('build/vortex-route.csv').write_text('\n'.join(route)+'\n')
pathlib.Path('build/vortex-checkpoints.json').write_text(json.dumps(summary,indent=2)+'\n')
print('Planned',len(route),'waypoints through',len(checkpoints),'original checkpoints')

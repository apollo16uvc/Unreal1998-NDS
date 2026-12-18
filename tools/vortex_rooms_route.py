"""Main campaign route plus physical armoury and execution-room visits."""
import json,pathlib,subprocess
root=pathlib.Path('build');canonical=root/'vortex-route.csv';saved=canonical.read_bytes()
main=[list(map(int,l.split(','))) for l in (root/'comparison-route.csv').read_text().splitlines()]
route=main[:1];rooms=[]
def append(row):
 if route and row[:3]==route[-1][:3] and row[3]==0 and route[-1][3]!=2:return
 route.append(row)
def visit(target):
 log=root/('room-plan-'+str(len(route))+'.log')
 with log.open('w') as stream:subprocess.run(['build/vortex_nav',str(target),*map(str,route[-1][:3])],stdout=stream,stderr=stream,check=True)
 assert 'connected=1' in log.read_text(),log
 for line in canonical.read_text().splitlines():append(list(map(int,line.split(','))))
def room(name,look_at,position=None,**extra):
 row=(position or route[-1][:3])+[3,0];route.append(row)
 rooms.append(dict(name=name,waypoint=len(route)-1,position=row[:3],look_at=look_at,**extra))
try:
 # The execution chamber is below the initial prison deck. The medical
 # DeadChairMale room on the upper deck is a different room.
 visit(-7339) # Bump the original upper lift control.
 append([-4048,-5682,100,2,2]) # Remain aboard while the timed lift descends.
 visit(-2746) # Authored squishy dispatcher trigger at the execution controls.
 visit('-3300,-5682,2684') # Face the chair through its original viewing pane.
 room('Execution room',[-3317,-5639,3647],trigger_export=2746,hold_seconds=7)
 visit(-5189) # Original lower lift control.
 append([-3520,-5682,352,0,0]) # Wait outside until the original lift is down.
 append([-4048,-5682,352,1,1]) # Board its centre during the authored bottom wait.
 append([-4048,-4623,352,2,2]) # Centre floor is 8 UE units below the rim.
 visit(','.join(map(str,main[0][:3])))
 for row in main[1:45]:append(row)
 visit(-5639) # Authored head-bump control, reached using the jump button.
 visit(-1285) # Real Kevlar pickup behind the forcefield.
 room('Armoury',[-4620,-2033,5764],require_armour=100)
 visit(','.join(map(str,main[48][:3])))
 for row in main[49:]:append(row)
 (root/'vortex-rooms-route.csv').write_text('\n'.join(','.join(map(str,r)) for r in route)+'\n')
 (root/'vortex-required-rooms.json').write_text(json.dumps(rooms,indent=2)+'\n')
 print(json.dumps(dict(waypoints=len(route),rooms=rooms),indent=2))
finally:canonical.write_bytes(saved)

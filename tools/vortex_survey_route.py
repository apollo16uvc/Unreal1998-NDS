"""Expand a preserved main route with optional Vortex rooms and log terminals."""
import json,pathlib,subprocess
base=pathlib.Path('build/vortex-route-main.csv')
canonical=pathlib.Path('build/vortex-route.csv');saved=canonical.read_bytes()
main=[list(map(int,l.split(','))) for l in base.read_text().splitlines()]
route=[];areas=[]
def mark(name):areas.append(dict(name=name,waypoint=len(route)-1,position=route[-1][:3]))
def original(start,end,marks={}):
    for i in range(start,end):
        route.append(main[i])
        if i in marks:mark(marks[i])
def visit(target,name):
    command=['build/vortex_nav',str(target)]+[str(v) for v in route[-1][:3]]
    log=pathlib.Path('build/survey-plan-'+str(len(areas))+'.log')
    with log.open('w') as stream:subprocess.run(command,stdout=stream,stderr=stream,check=True)
    if 'connected=1' not in log.read_text():raise RuntimeError('No geometric route: '+name)
    route.extend([list(map(int,l.split(','))) for l in canonical.read_text().splitlines()])
    mark(name);print(name,len(route)-1,flush=True)
try:
    original(0,13,{5:'Starting cells',9:'Translator landing',11:'Cell health and notices'})
    for target,name in [(-1288,'Bandage cell'),(-6687,'Jonas diary cell'),(-6695,'Benjamin diary cell'),(-6686,'Boris diary cell'),(-7339,'Prison bridge control')]:visit(target,name)
    prison_route=list(route);prison_areas=list(areas)
    for target,name in [(-1197,'Bridge health'),(-1202,'Lower clip cell'),(-1194,'Upper clip cell')]:visit(target,name)
    pathlib.Path('build/vortex-cell-branch-route.csv').write_text('\n'.join(','.join(map(str,r)) for r in route)+'\n')
    pathlib.Path('build/vortex-cell-branch-areas.json').write_text(json.dumps(areas,indent=2)+'\n')
    route=prison_route;areas=prison_areas
    visit(','.join(map(str,main[12][:3])),'Return to prison gallery')
    original(13,45,{29:'Ventilation ramp',34:'Steam duct',44:'Upper ventilation gallery'})
    for target,name in [(-5639,'Armory control'),(-1285,'Kevlar armory'),(-1185,'Upper deck health'),(-2240,'First officer log'),(-2452,'Captain log'),(-2315,'Navigator log')]:visit(target,name)
    visit(','.join(map(str,main[48][:3])),'Lower medbay approach')
    original(49,69,{50:'Execution and medbay approach',61:'Medical scripted scene',68:'Dispersion Pistol'})
    for target,name in [(-8256,'Medical officer log'),(-1278,'Medbay health'),(-5491,'Engine foreman log'),(-1188,'Rear service room west'),(-1277,'Rear service room east'),(-1179,'Lower cargo corridor health')]:visit(target,name)
    visit(','.join(map(str,main[68][:3])),'Return to pistol corridor')
    original(69,107,{78:'Rear machinery corridor',89:'Cargo bay lower deck',97:'Cargo lift upper deck',105:'Upper exit corridor'})
    visit(-5306,'Chief security log')
    visit(','.join(map(str,main[106][:3])),'Return to emergency exit')
    original(107,len(main),{107:'Emergency glass',len(main)-1:'Vortex exit'})
    pathlib.Path('build/vortex-survey-route.csv').write_text('\n'.join(','.join(map(str,r)) for r in route)+'\n')
    pathlib.Path('build/vortex-survey-areas.json').write_text(json.dumps(areas,indent=2)+'\n')
finally:
    canonical.write_bytes(saved)
    pathlib.Path('build/vortex-survey-partial-route.csv').write_text('\n'.join(','.join(map(str,r)) for r in route)+'\n')
    pathlib.Path('build/vortex-survey-partial-areas.json').write_text(json.dumps(areas,indent=2)+'\n')
print('Survey waypoints',len(route),flush=True)

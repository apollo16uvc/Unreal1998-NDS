"""Resolve NyLeve's named UnrealScript targets against the packed export table."""
import json, lzma, struct
from pathlib import Path
src=Path('build/campaign/nyleve')
exports=json.loads(lzma.open(src/'actors.json.xz').read())['actors']
raw=(src/'NyLeve.uds').read_bytes()
off,n,size=next((o,n,s) for k,o,n,s in struct.iter_unpack('<4I',raw[128:128+16*struct.unpack_from('<I',raw,12)[0]]) if k==12)
actors={a['export_index']:a for a in exports}
rows=list(struct.iter_unpack('<4H3h3H16i',raw[off:off+n*size]))
actors=[actors[r[9]] for r in rows]
props=[{k:v['value'] for k,v in a['properties'].items()} for a in actors]
def find(tag,cls=None):
    if not tag:return 0
    return next((i for i,p in enumerate(props) if str(p.get('Tag','')).lower()==tag.lower()
                 and (not cls or actors[i]['class_name']==cls)),0)
lines=['/* slot, export, behavior, resolved parameters in DS coordinates and ticks */']
for i,(a,p,r) in enumerate(zip(actors,props,rows)):
    cls=a['class_name']
    def scale(x):return round(x*56129/65536)
    if cls in ('PatrolPoint','AlarmPoint'):
        args=['NY_NODE',find(p.get('Nextpatrol') or p.get('NextAlarm'),cls),round(p.get('pausetime',0)*60),find(p.get('ShootTarget'))]
    elif cls=='CreatureFactory':
        spots=[j for j,t in enumerate(rows) if t[0]==18 and r[2]==t[2]]
        assert 1<=len(spots)<=3
        kind=p['prototype'].split('.')[-1]
        args=['NY_FACTORY',find(p.get('OrderTag'),'PatrolPoint'),0,0,
              next(j for j,b in enumerate(actors) if b['class_name']==kind),*spots]
    elif cls=='LesserBrute':
        args=['NY_ORDER',find(p.get('OrderTag'),'PatrolPoint'),rows[find(p.get('FirstHatePlayerEvent'))][2] if p.get('FirstHatePlayerEvent') else 0,
              find(p.get('AlarmTag'),'AlarmPoint'),round(60*p.get('TimeBetweenAttacks',1)),round(100*p.get('RefireRate',.2))]
    elif cls=='BiterFishSchool':
        args=['NY_SCHOOL',p.get('schoolsize',12),scale(p.get('schoolradius',120)),scale(180),int(p.get('AttitudeToPlayer',0)==4)]
    elif cls=='HorseFlySwarm':
        args=['NY_SWARM',p.get('swarmsize',20),scale(p.get('swarmradius',120)),scale(200)]
    elif cls=='bird1':
        args=['NY_BIRD',find(p.get('GoalTag'),'AlarmPoint'),scale(p.get('CircleRadius',500)),scale(p.get('AirSpeed',300)),int(p.get('bCircle',False))]
    elif cls=='NaliRabbit':
        args=['NY_RABBIT',0,scale(p.get('WanderRadius',350)),scale(400)]
    elif cls=='ThrowStuff':
        x,y,z=p['throwVect']
        args=['NY_THROW',find(p['Event']),scale(x),scale(z),scale(-y)]
    elif cls=='thrownbody':args=['NY_BODY']
    else:continue
    values=[i,r[9],args[0],*(args[1:]+[0]*(8-len(args)))]
    lines.append('    {'+', '.join(map(str,values))+'}, /* '+a['name']+' */')
Path('prebuilt/nyleve_orders.h').write_text('\n'.join(lines)+'\n')

# Match outgoing and incoming reachspec indices without rebuilding the PC graph.
nav=[i for i,p in enumerate(props) if 'Paths' in p or 'upstreamPaths' in p]
dest={v:j for j,i in enumerate(nav) for k,v in props[i].items() if k.startswith('upstreamPaths') and v>=0}
edges=[]
offsets=[0]
for i in nav:
    edges.extend(dest[v] for k,v in props[i].items() if k.startswith('Paths') and v in dest)
    offsets.append(len(edges))
out=['/* Directed PC reachspec graph, stored by packed actor slot. */']
for k,vs in [('nodes',nav),('offsets',offsets),('edges',edges)]:
    out.append('static const uint16_t ny_'+k+'[]={')
    for start in range(0,len(vs),16):out.append('    '+','.join(map(str,vs[start:start+16]))+',')
    out.append('};')
Path('prebuilt/nyleve_paths.h').write_text('\n'.join(out)+'\n')
print(len(nav),'nodes',len(edges),'links')

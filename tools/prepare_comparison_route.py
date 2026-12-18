"""Copy the established route with a stable centre-of-platform boarding point."""
import pathlib,sys
source,destination=map(pathlib.Path,sys.argv[1:3])
points=[list(map(int,l.split(','))) for l in source.read_text().splitlines()]
wait=next(i for i,p in enumerate(points) if p==[3124,-2798,1364,2,2])
assert points[wait-1]==[2112,-3857,1364,0,0]
points[wait-1]=[1800,-3857,1000,0,0]
points.insert(wait+1,[3124,-2798,1364,0,0])
destination.write_text('\n'.join(','.join(map(str,p)) for p in points)+'\n')

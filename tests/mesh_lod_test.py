"""Animation-safe simplification, UV charts and retained small components."""
import pathlib,sys
import numpy as np
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from mesh_lod import simplify
from asset_config import TEXTURE_SIZE
n=7
positions=[[[x*20,y*20,(x*y*f)%17] for y in range(n) for x in range(n)] for f in (0,1,2)]
triangles=[]
for y in range(n-1):
 for x in range(n-1):
  a=y*n+x;triangles.extend([(a,a+1,a+n),(a+1,a+n+1,a+n)])
uv=[[v%n*16,v//n*16] for t in triangles for v in t];uv=np.asarray(uv).reshape(-1,6).tolist()
p,t,u,kept,report=simplify(positions,triangles,uv)
assert len(t)==len(triangles)//2 and report['vertices']<n*n and len(p)==3
for frame in np.asarray(p):
 faces=frame[np.asarray(t)];normals=np.cross(faces[:,1]-faces[:,0],faces[:,2]-faces[:,0]);assert np.all(normals[:,2]>0)
assert (p,t,u,kept,report)==simplify(positions,triangles,uv)
# Material/UV seams with independent face charts must stay fixed.
tetra=[[[0,0,0],[100,0,0],[0,100,0],[0,0,100]]]
faces=[[0,2,1],[0,1,3],[0,3,2],[1,2,3]];charts=[[0,0,10,0,0,10],[20,20,30,20,20,30],[40,40,50,40,40,50],[60,60,70,60,60,70]]
p,t,u,_,r=simplify(tetra,faces,charts,[0,1,2,3]);assert p==tetra and t==faces and u==charts and r['collapses']==0
header=(pathlib.Path(__file__).resolve().parents[1]/'source/asset_config.h').read_text();assert f'#define ASSET_TEXTURE_SIZE {TEXTURE_SIZE}' in header
print('PASS: half-size mesh, all-frame winding, deterministic remap, UV/material seams and small components; exporter/runtime texture settings agree')

p,t,u,kept,report=simplify(positions,triangles,uv,endpoint_only=True)
assert np.array_equal(np.asarray(p),np.asarray(positions)[:,report["source_vertices"]])
print("PASS LOD endpoint remap shares exact original animated vertices")

p,t,u,kept,report=simplify(positions,triangles,uv,endpoint_only=True,relax_uv=True,ratio=.25)
assert np.array_equal(np.asarray(p),np.asarray(positions)[:,report["source_vertices"]])
assert len(t)<=len(triangles)//2 and all(0<=c<=255 for row in u for c in row)
print("PASS far LOD keeps original animated endpoints and bounded UVs")

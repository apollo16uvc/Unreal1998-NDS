"""Deterministic animated edge collapse, preserving UV/material seams.

Ranks short edges across representative poses. Each accepted collapse passes
the topological link condition and a normal/area test in EVERY animation frame.
Small disconnected components and seam vertices are protected. One topology
and vertex remap serve all frames, including weapon morphs.
"""
import numpy as np
from asset_config import MODEL_RATIO

def simplify(positions, triangles, uv, materials=None, flags=None, ratio=MODEL_RATIO, endpoint_only=False, relax_uv=False):
    p=np.asarray(positions,dtype=np.float64).copy()
    assert p.ndim==3 and p.shape[2]==3
    original_vertices=p.shape[1];original_polygons=len(triangles)
    tr=np.asarray(triangles,dtype=np.int32).copy();tex=np.asarray(uv,dtype=np.float64).reshape(-1,3,2).copy()
    mat=np.zeros(len(tr),dtype=int) if materials is None else np.asarray(materials,dtype=int)
    fl=np.zeros(len(tr),dtype=int) if flags is None else np.asarray(flags,dtype=int)
    live=np.ones(len(tr),dtype=bool);target=max(4,int(len(tr)*ratio))
    # Keep every component, including disconnected barrels, fins and hands.
    parent=list(range(original_vertices))
    def root(v):
        while parent[v]!=v:parent[v]=parent[parent[v]];v=parent[v]
        return v
    for tri in tr:
        a=root(int(tri[0]))
        for v in tri[1:]:parent[root(int(v))]=a
    component=np.array([root(int(t[0])) for t in tr]);initial={c:int(sum(component==c)) for c in set(component)}
    sampled=np.linspace(0,len(p)-1,min(16,len(p)),dtype=int)
    collapses=0;representatives=list(range(original_vertices))
    while int(live.sum())>target:
        active=np.flatnonzero(live);edges={};neighbors={};attrs={}
        for ti in active:
            face=tr[ti]
            for corner,v in enumerate(face):
                v=int(v);attrs.setdefault(v,set()).add((int(mat[ti]),int(fl[ti]),*tex[ti,corner]))
                neighbors.setdefault(v,set()).update(int(q) for q in face if q!=v)
            for a,b in ((face[0],face[1]),(face[1],face[2]),(face[2],face[0])):edges.setdefault(tuple(sorted((int(a),int(b)))),[]).append(ti)
        seam={v for v,a in attrs.items() if len(a)>1}
        candidates=[]
        for (u,v),faces in edges.items():
            if len(faces)>2:continue
            if relax_uv:
                # Far meshes may simplify UV seams, but never mix materials or
                # surface styles. Retain all animation/topology checks below.
                charts_u={(a[0],a[1]) for a in attrs[u]};charts_v={(a[0],a[1]) for a in attrs[v]}
                if charts_u!=charts_v or charts_v!={(int(mat[t]),int(fl[t])) for t in faces}:continue
            elif u in seam and v in seam:continue
            if neighbors[u]&neighbors[v] != {int(q) for ti in faces for q in tr[ti] if q not in (u,v)}:continue
            c=component[faces[0]]
            if sum(live&(component==c))-len(faces)<min(4,initial[c]):continue
            if int(live.sum())-len(faces)<target:continue
            # A boundary/seam vertex remains fixed; an interior edge uses midpoint.
            weight=0.0 if u in seam else 1.0 if v in seam else .5
            if relax_uv:weight=0.0
            if endpoint_only and weight==.5:weight=0.0
            delta=p[sampled,u]-p[sampled,v];cost=float(np.max(np.sum(delta*delta,axis=1)))
            candidates.append((cost,u,v,weight,faces))
        accepted=False
        for _,u,v,weight,removed in sorted(candidates):
            affected=np.array([ti for ti in active if ti not in removed and (u in tr[ti] or v in tr[ti])],dtype=int)
            position=np.rint(p[:,u]*(1-weight)+p[:,v]*weight)
            if len(affected):
                before=p[:,tr[affected]];after=before.copy()
                mask=(tr[affected]==u)|(tr[affected]==v)
                for corner in range(3):after[:,mask[:,corner],corner]=position[:,None,:]
                old=np.cross(before[:,:,1]-before[:,:,0],before[:,:,2]-before[:,:,0]);new=np.cross(after[:,:,1]-after[:,:,0],after[:,:,2]-after[:,:,0])
                old2=np.sum(old*old,axis=2);new2=np.sum(new*new,axis=2);dot=np.sum(old*new,axis=2)
                significant=old2>1e-8
                if np.any(significant&((new2<old2*.01)|(dot<.25*np.sqrt(old2*new2)))):continue
            # Interior vertices have one UV/material chart. Seams remain anchored.
            edge_face=tr[removed[0]]
            uv_u=tex[removed[0],int(np.flatnonzero(edge_face==u)[0])].copy()
            uv_v=tex[removed[0],int(np.flatnonzero(edge_face==v)[0])].copy()
            merged=np.array(uv_u)*(1-weight)+np.array(uv_v)*weight
            seam_pairs=[]
            if relax_uv:
                for face in removed:
                    ci=int(np.flatnonzero(tr[face]==u)[0]);cj=int(np.flatnonzero(tr[face]==v)[0])
                    seam_pairs.append((int(mat[face]),int(fl[face]),tex[face,cj].copy(),tex[face,ci].copy()))
            for ti in active:
                for corner in range(3):
                    if tr[ti,corner] in (u,v):
                        if relax_uv:
                            if tr[ti,corner]==v:
                                pairs=[q for q in seam_pairs if q[0]==mat[ti] and q[1]==fl[ti]]
                                tex[ti,corner]=min(pairs,key=lambda q:float(np.sum((q[2]-tex[ti,corner])**2)))[3]
                        elif u not in seam and v not in seam:tex[ti,corner]=merged
                        elif tr[ti,corner] not in seam:tex[ti,corner]=uv_u if u in seam else uv_v
                        tr[ti,corner]=u
            p[:,u]=position
            if weight==1:representatives[u]=representatives[v]
            live[removed]=False;collapses+=1;accepted=True;break
        if not accepted:break
    kept=np.flatnonzero(live);used=sorted(set(int(v) for t in tr[kept] for v in t));remap={v:i for i,v in enumerate(used)}
    faces=[[remap[int(v)] for v in t] for t in tr[kept]]
    report=dict(original_vertices=original_vertices,vertices=len(used),original_polygons=original_polygons,polygons=len(kept),target=target,collapses=collapses,frames=len(p))
    if endpoint_only:report['source_vertices']=[representatives[v] for v in used]
    return p[:,used].astype(int).tolist(),faces,np.rint(tex[kept]).astype(int).reshape(-1,6).tolist(),kept.tolist(),report

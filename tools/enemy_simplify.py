"""Offline endpoint simplification for DS enemy poses with per-corner UVs."""
from collections import Counter
import heapq
import numpy as np


def plane_costs(poses, triangles):
    """Sum squared distances to each vertex's original incident planes.

    Only original pose vertices are legal destinations. Tabulate their
    error once and add rows when merging, so detail already lost by a
    previous collapse still influences later decisions.
    """
    sampled = poses[np.linspace(0, len(poses)-1, min(len(poses), 20), dtype=int)]
    count = poses.shape[1]
    planes = np.zeros((count, count))
    lengths = np.zeros_like(planes)
    for frame in sampled:
        a,b,c = frame[triangles].transpose(1,0,2)
        n = np.cross(b-a,c-a)
        n /= np.maximum(1, np.linalg.norm(n,axis=1))[:,None]
        error = (n @ frame.T - np.sum(a*n,axis=1)[:,None])**2
        for indices in triangles.T:
            np.add.at(planes,indices,error)
        lengths = np.maximum(lengths,np.sum((frame[:,None]-frame[None,:])**2,axis=2))
    return planes/len(sampled),lengths


def uv_area(a,b,c):
    return (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])


class EnemyReducer:
    def __init__(self, poses, faces, uv, keys, length=.12, seam=1.8, border=8):
        self.length,self.seam,self.border=length,seam,border
        self.poses = np.asarray(poses, dtype=float)
        self.faces = [list(f) for f in faces]
        self.keys = keys
        self.tex = [list(zip(t[::2],t[1::2])) for t in uv]
        self.incident = [set() for _ in range(poses.shape[1])]
        for i,face in enumerate(faces):
            for v in face:
                self.incident[v].add(i)
        self.planes,self.lengths = plane_costs(self.poses,np.asarray(faces))
        self.remaining = len(faces)
        self.queue = []
        self.version = Counter()
        for v in range(len(self.incident)):
            self.refresh(v)

    def neighbors(self,v):
        return {q for i in self.incident[v] for q in self.faces[i]}-{v}

    def refresh(self,u):
        """Rank both edge directions. Keep open outlines and material borders."""
        self.version[u] += 1
        uses = self.incident[u]
        edges = Counter(q for i in uses for q in self.faces[i] if q!=u)
        materials = {self.keys[i] for i in uses}
        charts = {(self.keys[i],self.tex[i][self.faces[i].index(u)]) for i in uses}
        for v,count in edges.items():
            if count>2:
                continue
            removed = uses & self.incident[v]
            if {self.keys[i] for i in removed} != materials:
                continue
            # A non-manifold junction or an open wing edge must stay
            # on its own outline. Penalize losing an extreme or seam.
            penalty = 1.0
            if any(n!=2 for n in edges.values()) and count==2:
                penalty *= self.border
            if len(charts)>1:
                penalty *= self.seam**min(2,len(charts)-1)
            score = (self.planes[u,v]+self.length*self.lengths[u,v])*penalty
            heapq.heappush(self.queue,(score,u,v,self.version[u]))

    def valid(self,u,v,removed):
        # Link condition, then reject cracked or inverted animation frames.
        if self.neighbors(u)&self.neighbors(v) != {
                q for i in removed for q in self.faces[i] if q not in (u,v)}:
            return False
        # A triangle may be the only bridge to a fin or claw. If its
        # opposite corner survives, it must remain linked to the endpoint.
        for i in removed:
            q = next(q for q in self.faces[i] if q not in (u,v))
            if not (self.incident[q] & (self.incident[u]|self.incident[v]))-removed:
                return False
        keep = sorted(self.incident[u]-removed)
        if not keep:
            return False
        # Rotate each triangle so u is first. Only this corner moves.
        pairs = []
        for i in keep:
            tri = self.faces[i]
            j = tri.index(u)
            pairs.append((tri[j-2],tri[j-1]))
        b,c = self.poses[:,pairs].transpose(2,0,1,3)
        old = np.cross(c-b,self.poses[:,u,None]-b)
        new = np.cross(c-b,self.poses[:,v,None]-b)
        a2 = np.sum(old*old,axis=2)
        b2 = np.sum(new*new,axis=2)
        dot = np.sum(old*new,axis=2)
        return not np.any((a2>0) & ((b2<a2*.01)|(dot<.25*np.sqrt(a2*b2))))

    def collapse(self,u,v,removed):
        # UVs belong to corners, not vertices. Move an old corner only
        # along a matching edge in its own chart. Never choose a different
        # patch by proximity in the packed texture atlas.
        mapping = {}
        for i in sorted(removed):
            face = self.faces[i]
            key = self.keys[i],self.tex[i][face.index(u)]
            mapping.setdefault(key,set()).add(self.tex[i][face.index(v)])
        for i in self.incident[u]-removed:
            tri,tex = self.faces[i],self.tex[i]
            j = tri.index(u)
            a,b,c = tex[j],tex[j-2],tex[j-1]
            area = uv_area(a,b,c)
            candidates = mapping.get((self.keys[i],a),())
            choices = [(abs(size-area),q) for q in candidates
                       if (size:=uv_area(q,b,c))*area>0]
            if choices:
                tex[j] = min(choices)[1]
            tri[j] = v
            self.incident[v].add(i)
        for i in removed:
            for q in self.faces[i]:
                self.incident[q].remove(i)
            self.faces[i] = None
        self.remaining -= len(removed)
        self.incident[u].clear()
        self.version[u] += 1
        self.planes[v] += self.planes[u]
        for q in self.neighbors(v)|{v}:
            self.refresh(q)

    def reduce(self,target):
        deferred = []
        while self.remaining>target and self.queue:
            entry = heapq.heappop(self.queue)
            _,u,v,version = entry
            if version!=self.version[u]:
                continue
            removed = self.incident[u]&self.incident[v]
            if self.remaining-len(removed)<target:
                deferred.append(entry)
            elif self.valid(u,v,removed):
                self.collapse(u,v,removed)
        for entry in deferred:
            heapq.heappush(self.queue,entry)
        keep = [i for i,f in enumerate(self.faces) if f is not None]
        return ([self.faces[i][:] for i in keep],
                [[x for corner in self.tex[i] for x in corner] for i in keep],
                [self.keys[i] for i in keep])

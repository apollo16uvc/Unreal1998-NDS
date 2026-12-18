"""Deterministic directed-edge strip construction for the DS."""
from collections import defaultdict

def rotations(t):
    return [t[i:]+t[:i] for i in range(3)]

def runs(tris):
    # Directed edges retain the winding of each original triangle. Shared
    # corners include pose index and all UVs, even the fallback skin.
    edges = defaultdict(list)
    for i,t in enumerate(tris):
        for a,b,c in rotations(t):
            edges[a,b].append((i,c))
    left = set(range(len(tris)))
    singles = []
    while left:
        best = []
        for i in sorted(left):
            for seed in rotations(tris[i]):
                path = list(seed)
                used = {i}
                while True:
                    a,b = path[-2:]
                    edge = (b,a) if len(path)%2 else (a,b)
                    nxt = next(((j,v) for j,v in edges[edge] if j in left and j not in used),None)
                    if nxt is None:
                        break
                    j,v = nxt
                    used.add(j)
                    path.append(v)
                if len(path)>len(best):
                    best,taken = path,used
        if len(best)==3:
            for i in sorted(left):
                singles.extend(tris[i])
            yield False,singles
            break
        yield True,best
        left -= taken


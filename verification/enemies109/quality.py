"""Compare each alternate mesh to its full-detail source across all poses."""
import ctypes as C
from pathlib import Path
import re,sys
import numpy as np
sys.path.insert(0,'tools')
from enemy_lod import sources,decode

project = C.CDLL('./build/sample.so').project
project.argtypes = [C.c_int,C.c_void_p,C.c_void_p,C.c_int,C.c_void_p]
project.restype = None

def stream(text,name,tier):
    data = text.split(f' {name}_{tier}[]={{')[1].split('};')[0]
    return decode(list(map(int,re.findall('[0-9]+',data))))

def measure(poses,meshes,views=8,size=80):
    commands=[np.ascontiguousarray(np.column_stack(m),dtype=np.int32) for m in meshes]
    sums=np.zeros((len(meshes),3),dtype=np.int64)
    used=np.unique(commands[0][:,:3])
    out=np.empty((len(meshes),size,size,4),dtype=np.float32)
    for yaw in np.arange(views)*2*np.pi/views:
        c,s=np.cos(yaw),np.sin(yaw)
        transformed=poses@np.array([[c,0,s],[0,-1,0],[-s,0,c]])
        for frame in transformed:
            xy=frame[used,:2]
            frame[:,:2]-=(xy.max(axis=0)+xy.min(axis=0))*.5
            frame[:,:2]*=(size-4)/np.ptp(xy,axis=0).max()
            frame[:,:2]+=size*.5
            p=np.ascontiguousarray(frame,dtype='f')
            out.fill(0)
            for dst,mesh in zip(out,commands):
                project(size,dst.ctypes.data,p.ctypes.data,len(mesh),mesh.ctypes.data)
            # Compare projected coverage and texture coordinates within
            # three texels of the reference on the 64 x 64 skin.
            present=out[:,:,:,0]!=0
            shared=present & present[0]
            match=(out[:,:,:,0]==out[0,:,:,0])
            for i in [2,3]:
                match &= np.abs(out[:,:,:,i]-out[0,:,:,i])<=12
            sums[:,0]+=(present|present[0]).sum((1,2))
            sums[:,1]+=shared.sum((1,2))
            sums[:,2]+=(shared&match).sum((1,2))
    return sums[:,1:]*100/sums[:,:1]

if __name__=='__main__':
    old=Path(sys.argv[1]).read_text()
    new=Path('prebuilt/enemy_lod.h').read_text()
    for name,words,poses in sources():
        versions=[('full',decode(words))]
        for label,text in [('108',old),('109',new)]:
            for tier in ['medium','compact','low']:
                if f' {name}_{tier}[]' in text:
                    versions.append((f'{label} {tier}',stream(text,name,tier)))
        measures=measure(poses,[m for _,m in versions])
        print(name,len(poses),'poses, 8 views each')
        for (label,m),(shape,uv) in zip(versions,measures):
            print(f'{label:14} {len(m[0]):3} faces  {shape:5.2f}% silhouette  {uv:5.2f}% UV match')
        scores=dict(zip((label for label,_ in versions),measures))
        models=dict(versions)
        assert len(models['109 low'][0])==len(models['108 low'][0]),name
        for tier in ('medium','low'):
            assert (scores['109 '+tier]>scores['108 '+tier]).all(),(name,tier)
        for higher,lower in [('medium','compact'),('compact','low')]:
            assert (scores['109 '+higher]>scores['109 '+lower]).all(),(name,higher,lower)

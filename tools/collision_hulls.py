"""Original Unreal box-convolution hulls, including axis and edge bevels."""
import math,struct

def read_leaf_hulls(reader):
 for _ in range(reader.index()):
  reader.read(16);reader.index();reader.index();reader.read(12)
 reader.read(reader.index())
 reader.read(reader.index()*25)
 count=reader.index()
 return reader.unpack(str(count)+'i') if count else ()

def collision_hulls(planes,indices,raw,vertex,center,scale):
 records=[];allplanes=[];lookup={};mapping=[]
 def dot(a,b):return sum(x*y for x,y in zip(a,b))
 def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
 def wire(p):
  x,y,z,w=p
  return (round(x*16384),round(z*16384),round(-y*16384),round((w-dot(p[:3],center))*scale*4096))
 for index in indices:
  if index<0:mapping.append(65535);continue
  if index not in lookup:
   cursor=index;hull=[]
   while raw[cursor]!=-1:
    ref=raw[cursor];normal=planes[ref&~0x40000000][0];hull.append(tuple(-v if ref&0x40000000 else v for v in normal));cursor+=1
    if len(hull)>64:raise ValueError('Hull exceeds engine limit')
   bounds=struct.unpack('<6f',struct.pack('<6i',*raw[cursor+1:cursor+7]))
   extra=[]
   for axis in range(3):
    n=[0.,0.,0.];n[axis]=1;extra.append((*n,bounds[axis+3]));n[axis]=-1;extra.append((*n,-bounds[axis]))
   for i,p in enumerate(hull):
    for q in hull[:i]:
     direction=cross(p[:3],q[:3]);length=dot(direction,direction)
     if length<1e-8:continue
     for axis in range(3):
      if p[axis]*q[axis]>=0:continue
      a=[0.,0.,0.];a[axis]=1
      if dot(cross(a,p[:3]),cross(a,q[:3]))<=.001:continue
      n=cross(a,direction);m=math.sqrt(dot(n,n))
      if m<1e-8:continue
      n=tuple(v/m for v in n)
      if dot(n,p[:3])<0:n=tuple(-v for v in n)
      location=cross(tuple(p[3]*q[k]-q[3]*p[k] for k in range(3)),direction)
      location=tuple(v/length for v in location)
      extra.append((*n,dot(n,location)))
   quantized=list(dict.fromkeys(wire(p) for p in hull+extra))
   if any(abs(v)>32767 for p in quantized for v in p[:3]):raise ValueError('Hull normal outside DS range')
   low=vertex(bounds[:3]);high=vertex(bounds[3:]);lo=tuple(max(-32767,min(32767,min(a,b))) for a,b in zip(low,high));hi=tuple(max(-32767,min(32767,max(a,b))) for a,b in zip(low,high))
   lookup[index]=len(records);records.append((len(allplanes),len(quantized),0,*lo,*hi));allplanes.extend(quantized)
  mapping.append(lookup[index])
 return records,allplanes,mapping

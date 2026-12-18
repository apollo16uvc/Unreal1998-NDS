"""Read original retail UMesh animation, topology and texture bindings."""
import struct,math
from export_bsp import property_reader

def mesh(package,index,reduce=False):
 _,original=property_reader(package.exports[index-1],package.names)
 for sphere in (12,16):
  try:
   from export_bsp import Reader
   r=Reader(original.data);r.at=original.at;r.read(25+sphere)
   count=r.index()
   if not 0<count<2000000:raise ValueError('vertex count')
   vertices=r.read(count*4);n=r.index()
   if not 0<n<10000:raise ValueError('triangle count')
   triangles=[r.unpack('3H6BIi') for _ in range(n)]
   sequences={}
   for _ in range(r.index()):
    name=package.names[r.index()];r.index();start,frames=r.unpack('2i')
    for _ in range(r.index()):r.read(4);r.index()
    rate=r.unpack('f')[0];sequences[name.lower()]=dict(start=start,frames=frames,rate=rate)
   r.read(r.index()*8);r.read(25+sphere);r.read(r.index()*4)
   textures=[r.index() for _ in range(r.index())]
   r.read(r.index()*25);r.read(r.index()*sphere)
   frame_vertices,frames,andflags,orflags=r.unpack('4I');scale=r.unpack('3f');origin=r.unpack('3f');rotation=r.unpack('3i');r.read(8)
   if r.at!=len(r.data) or count!=frame_vertices*frames or any(max(t[:3])>=frame_vertices for t in triangles):raise ValueError('mesh layout')
   result=dict(vertices=vertices,triangles=triangles,sequences=sequences,textures=textures,frame_vertices=frame_vertices,frames=frames,scale=scale,origin=origin,rotation=rotation)
   return reduce_mesh(result) if reduce and package.exports[index-1]['name'].lower()!='spark3m' else result
  except (ValueError,IndexError,struct.error):pass
 raise ValueError('Unsupported retail mesh '+package.exports[index-1]['name'])

def rotate(p,rotation):
 pitch,yaw,roll=[v*math.tau/65536 for v in rotation];sp,cp=math.sin(pitch),math.cos(pitch);sy,cy=math.sin(yaw),math.cos(yaw);sr,cr=math.sin(roll),math.cos(roll)
 x,y,z=p;y,z=y*cr+z*sr,-y*sr+z*cr;x,z=x*cp-z*sp,x*sp+z*cp
 return x*cy-y*sy,x*sy+y*cy,z

def point(value):
 def signed(n,b):return n-(1<<b) if n&(1<<(b-1)) else n
 return signed(value&2047,11),signed((value>>11)&2047,11),signed((value>>22)&1023,10)

def reduce_mesh(m,ratio=.5,endpoint_only=False,relax_uv=False):
 from mesh_lod import simplify
 positions=[[point(struct.unpack_from('<I',m['vertices'],(f*m['frame_vertices']+v)*4)[0]) for v in range(m['frame_vertices'])] for f in range(m['frames'])]
 triangles=m['triangles']
 positions,faces,uv,kept,report=simplify(positions,[t[:3] for t in triangles],[t[3:9] for t in triangles],[t[10] for t in triangles],[t[9] for t in triangles],ratio=ratio,endpoint_only=endpoint_only,relax_uv=relax_uv)
 packed=bytearray()
 for frame in positions:
  for x,y,z in frame:packed.extend(struct.pack('<I',(x&2047)|((y&2047)<<11)|((z&1023)<<22)))
 return m|dict(vertices=bytes(packed),frame_vertices=len(positions[0]),triangles=[tuple(face)+tuple(coords)+tuple(triangles[i][9:]) for face,coords,i in zip(faces,uv,kept)],lod=report)

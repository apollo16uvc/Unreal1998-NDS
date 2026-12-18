"""Preserve typed actor properties and event links for campaign porting."""
import argparse
import collections
import json
import pathlib
import struct
from export_bsp import property_reader,Reader
from game_assets import Package

parser=argparse.ArgumentParser()
parser.add_argument('map',type=pathlib.Path)
parser.add_argument('--out',type=pathlib.Path,required=True)
args=parser.parse_args()
package=Package(args.map)
actors=[]
structural={'Vectors','Model','BspSurfs','Verts','BspNodes','Polys','Brush','Camera','Level','TextBuffer'}
for i,obj in enumerate(package.exports):
    if obj['cls']>=0:continue
    class_name=package.names[package.imports[-obj['cls']-1][3]]
    if class_name in structural:continue
    props,_=property_reader(obj,package.names,typed=True)
    converted={}
    for key,entry in props.items():
        kind,raw=entry['kind'],entry['raw']
        value=raw.hex()
        if kind==1 and len(raw)==1:value=raw[0]
        elif kind==2 and len(raw)==4:value=struct.unpack('<i',raw)[0]
        elif kind==3:value=bool(raw[0])
        elif kind==4 and len(raw)==4:value=struct.unpack('<f',raw)[0]
        elif kind in (5,8):value='.'.join(package.reference(Reader(raw).index()))
        elif kind==6:value=package.names[Reader(raw).index()]
        elif kind==7:value=raw.split(b'\0',1)[0].decode('latin1')
        elif entry['structure']=='Vector' and len(raw)==12:value=list(struct.unpack('<3f',raw))
        elif entry['structure']=='Rotator' and len(raw)==12:value=list(struct.unpack('<3i',raw))
        converted[key]=dict(value=value,kind=kind,structure=entry['structure'],array_index=entry['index'],raw=raw.hex())
    actors.append(dict(export_index=i+1,name=obj['name'],class_name=class_name,properties=converted))
result=dict(map=args.map.name,package_version=package.version,
            class_counts=dict(collections.Counter(a['class_name'] for a in actors)),actors=actors)
args.out.parent.mkdir(parents=True,exist_ok=True)
args.out.write_text(json.dumps(result,indent=2)+'\n')
print(args.map.name,len(actors),'actors preserved',result['class_counts'])

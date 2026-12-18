"""Replay a sequence of moving views on an unmodified ROM via renderer_probe."""
import ctypes
import gzip
import json
from pathlib import Path
import struct
import argparse
from libretro_session import Session

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('route', type=Path, help='Baseline telemetry.json.gz')
parser.add_argument('rom', type=Path)
parser.add_argument('symbols', type=Path)
parser.add_argument('output', type=Path)
parser.add_argument('--core', default='tooling/desmume_libretro.so')
args = parser.parse_args()
with gzip.open(args.route) as file:
    rows = json.load(file)
poses = []
for r in rows[::24]:
    pose = r['camera'][:5]
    if not poses or poses[-1] != pose:
        poses.append(pose)
symbols = {parts[3]:int(parts[0],16) for line in args.symbols.read_text().splitlines()
           if len(parts:=line.split())==4}
at = symbols['renderer_probe']
results = []
s = Session(args.core,str(args.rom),lambda *a:0)
try:
    for _ in range(180):
        s.step()
    for seq, pose in enumerate(poses,1):
        req = struct.pack('<8i',0x4d495252,*pose,1,seq)
        for wait in range(30):
            ctypes.memmove(s.ram+at-0x2000000,req,len(req))
            s.step()
            data = s.read(at+32,'32I')
            if data[0]==seq:
                break
        else:
            raise RuntimeError(f'No acknowledgement for camera {seq}')
        results.append(dict(camera=pose,world=data[2],omitted=data[3],nodes=data[4],
                            visibility=data[14],submission=data[15],vertices=data[17],
                            source=data[18],lost=data[19],props=data[20],skipped=data[21],
                            movers=data[22],models=sum(data[23:26]),vblanks=wait+1))
finally:
    s.close()
args.output.write_text(json.dumps(results))
for k in list(results[0])[1:]:
    print(k,round(sum(row[k] for row in results)/len(results),2),flush=True)

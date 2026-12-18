"""Capture the real optional VRAM diagnostics page with normal buttons."""
from libretro_session import Session
import pathlib

def controls(t,port,device,index,b):return int(port==0 and device==1 and b in (9,10,11) and (5<=t<5.12 or 5.5<=t<5.62))
s=Session('tooling/desmume_libretro.so','unreal-ds.nds',controls)
for i in range(600):s.step()
s.latest.save('/workspace/unreal-ds-vram-banks.png');s.close()

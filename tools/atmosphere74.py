"""Generate R69/R70 flyby data from the retail map, GenFX and sound packages."""
from pathlib import Path
import struct
import numpy as np
from game_assets import AssetLibrary,Package,Reader,property_reader
from intro61 import ds
from prepare_sfx import convert

base=Path('build/disc')
lib=AssetLibrary(base/'packages')
p=Package(base/'maps/Unreal.unr')
def actors(kind):
    for o in p.exports:
        if p.reference(o['cls'])[-1:] == [kind]:
            yield o['name'],property_reader(o,p.names)[0]
def loc(a):
    return np.array(struct.unpack('<3f',a['Location']))
def ref(a,k):
    return p.reference(Reader(a[k]).index())
def vector(v):
    return ','.join(map(str,np.rint(v).astype(int)))
def table(rows):
    return '\n'.join('    {'+r+'},' for r in rows)

sky,=[a for _,a in actors('SkyZoneInfo') if a.get('bHighDetail')==b'\1']
fog=[];flares=[];sounds=[];samples={}
art=bytearray()
palettes=[]
for name,a in actors('Light'):
    if a.get('VolumeRadius',b'\0')[0]:
        radius=25*(1+a['VolumeRadius'][0])
        brightness=a.get('VolumeBrightness',b'@')[0]*a['LightBrightness'][0]/(64*255)
        fog.append(f"{vector(ds(loc(a)-[0,0,4096])*4)},{radius*4},{round(brightness*256)}")
    if a['Region'][-1:]!=sky['Region'][-1:] or not a.get('bLensFlare') or a.get('bHidden')!=b'\0':continue
    assert a['Style']==b'\3' and ref(a,'Skin')==ref(a,'Texture')
    tex=lib.texture(ref(a,'Skin'),64)
    scale=struct.unpack('<f',a['DrawScale'])[0]
    assert tex['width']==tex['height']
    flares.append(f"{vector(ds(loc(a)-loc(sky))*8)},{round(tex['width']*scale*4)}")
    # Convert additive colour to straight alpha, preserving each texture's tint.
    rgb=np.asarray(tex['palette_rgb'],float)[list(tex['pixels'])]
    intensity=rgb.max(1)
    alpha=np.rint(intensity*31/255).astype('u1')
    index=np.minimum(7,np.sqrt(intensity/256)*8).astype('u1')
    art+=((alpha<<3)|index).tobytes()
    for i in range(8):
        mask=(index==i)&(alpha>0)
        tint=rgb[mask].mean(0) if mask.any() else np.ones(3)
        palettes.append('RGB15('+vector(tint*31/tint.max())+')')
assert len(flares)==4 and len(fog)==2
# Parabolic slices approximate UnLight.cpp's integrated spherical density.
y,x=np.indices((64,64))
density=np.maximum(0,1-((x-31.5)**2+(y-31.5)**2)/1024)
art+=((np.rint(density*31).astype('u1')<<3)|7).tobytes()
for kind in ['Light','AmbientSound']:
    for name,a in actors(kind):
        if 'AmbientSound' not in a:continue
        path=ref(a,'AmbientSound')
        if path[-1] not in samples:
            q=lib.package(path[0])
            extension,wav=q.media(q.find(path[1:],'Sound'))
            assert extension=='wav' and b'smpl' in wav
            samples[path[-1]]=len(samples)
            Path('prebuilt/flight_'+path[-1].lower()+'.wav').write_bytes(convert(wav))
        assert a.get('SoundPitch',b'@')[0]==64
        sounds.append(f"{vector(ds(loc(a)-[0,0,4096])*4)},{100*(1+a['SoundRadius'][0])},{a['SoundVolume'][0]},{samples[path[-1]]}")
assert len(sounds)==10 and list(samples)==['Mflare2','swmp10','wind01']
Path('prebuilt/atmosphere74.h').write_text(f"""// Generated from Unreal.unr by tools/atmosphere74.py
static const FogBall fog_balls[]={{
{table(fog)}
}};
static const SkySprite sky_flares[]={{
{table(flares)}
}};
static const u16 flare_palette[32] __attribute__((aligned(4)))={{
    {', '.join(palettes)}
}};
#ifdef HAVE_AUDIO
static const Emitter emitters[]={{
{table(sounds)}
}};
static const unsigned flight_sounds[3]={{{','.join('SFX_FLIGHT_'+x.upper() for x in samples)}}};
#endif
""")
src=Path('prebuilt/menu73.bin').read_bytes()
# Store the two 4-bit sub-screen backgrounds in final DS tile order.
offset=256*56
data=bytearray(src[:offset])
for _ in range(2):
    pixels=np.frombuffer(src,'u1',256*192,offset).reshape(24,8,32,8).transpose(0,2,1,3).flatten()
    assert pixels.max()<16
    data+=(pixels[::2]|(pixels[1::2]<<4)).tobytes()
    offset+=len(pixels)
end=128236+27*4096
data+=src[offset:end]+art+src[end:]
assert len(art)==20480 and len(data)==len(src)-49152+20480
Path('prebuilt/menu74.bin').write_bytes(data)

"""Read original palette textures, module music and WAV data from UE200 files."""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import pathlib
import struct
from export_bsp import load_package, property_reader, Reader


class Package:
    def __init__(self, path):
        self.path = pathlib.Path(path)
        self.version, self.names, self.imports, self.exports = load_package(self.path)

    def reference(self, index, seen=None):
        if not index:
            return []
        seen = set() if seen is None else seen
        if index in seen:
            raise ValueError('Cyclic package reference')
        seen.add(index)
        if index > 0:
            obj = self.exports[index-1]
            parent, name = obj['package'], obj['name']
        else:
            _, _, parent, name_index = self.imports[-index-1]
            name = self.names[name_index]
        return self.reference(parent, seen)+[name]

    def find(self, components, expected_class=None):
        wanted = [s.lower() for s in components]
        for i in range(len(self.exports)):
            if [s.lower() for s in self.reference(i+1)] == wanted:
                cls=self.exports[i]['cls']
                class_name=self.names[self.imports[-cls-1][3]].lower() if cls<0 else ''
                if expected_class and not (class_name.endswith('texture') if expected_class.lower()=='texture' else class_name==expected_class.lower()):continue
                return i+1
        raise ValueError('Object not found: '+'.'.join(components))

    def animation_chain(self,index):
        seen=set()
        while index>0 and index not in seen:
            seen.add(index)
            yield index
            props,_=property_reader(self.exports[index-1],self.names)
            index=Reader(props['AnimNext']).index() if 'AnimNext' in props else 0

    def texture(self, index, size=TEXTURE_SIZE, *, masked=False, animate=False):
        props, r = property_reader(self.exports[index-1], self.names)
        palette_ref = Reader(props['Palette']).index()
        palette_owner=self
        if palette_ref < 0 and getattr(self,'library',None):
            reference=self.reference(palette_ref);palette_owner=self.library.package(reference[0]);palette_ref=palette_owner.find(reference[1:],'Palette')
        if palette_ref<=0:raise ValueError('Unresolved texture palette')
        _, palette_reader = property_reader(palette_owner.exports[palette_ref-1], palette_owner.names)
        count = palette_reader.index()
        if count != 256:
            raise ValueError('Expected a 256-entry Unreal palette')
        palette = palette_reader.read(1024)
        mip_count = r.index()
        if not 0 < mip_count <= 16:
            raise ValueError('Parametric texture has no stored mipmaps')
        mips = []
        for _ in range(mip_count):
            length = r.index()
            pixels = r.read(length)
            width, height, ubits, vbits = r.unpack('iiBB')
            if width <= 0 or height <= 0 or (length != width*height and length):
                raise ValueError('Invalid palette mipmap dimensions')
            if not length:
                if 'SourceTexture' in props and getattr(self,'library',None):
                    reference=Reader(props['SourceTexture']).index()
                    base=self.texture(reference,size) if reference>0 else self.library.texture(self.reference(reference),size)
                    if animate and 'NumDrops' in props:
                        from vortex_materials import wet_frames
                        frames=wet_frames(base,props,width,height,size)
                        base=base|dict(pixels=frames[0],animation_pixels=frames,animation_rate=10,procedural_mode='Baked retail wet displacement')
                    return base
                cls=self.exports[index-1]['cls']
                class_name=self.names[self.imports[-cls-1][3]] if cls<0 else ''
                if class_name=='FireTexture' and mip_count==1:
                    from fire_texture import bake_steam
                    return bake_steam(props,r,width,height,palette,size)
                raise ValueError('Procedural texture requires simulation')
            mips.append((width, height, pixels))
        original_width, original_height, _ = mips[0]
        # Always reconstruct from the original mip, not an already blurred low mip.
        from PIL import Image
        width,height,raw=mips[0]
        indexed=Image.frombytes('P',(width,height),raw)
        indexed.putpalette([palette[i+j] for i in range(0,1024,4) for j in range(3)])
        image=indexed.convert('RGB').resize((size,size),Image.Resampling.BOX)
        pixels=image.quantize(palette=indexed,dither=Image.Dither.NONE).tobytes()
        colors = []
        for i in range(256):
            red, green, blue, alpha = palette[4*i:4*i+4]
            colors.append((red>>3)|((green>>3)<<5)|((blue>>3)<<10))
        result=dict(width=original_width,height=original_height,pixels=pixels,palette=colors,palette_rgb=[tuple(palette[i:i+3]) for i in range(0,1024,4)])

        if masked or props.get('bMasked')==bytes([1]):
            from vortex_materials import masked_pixels
            result['pixels']=masked_pixels(raw,width,height,size,result['pixels'],result['palette_rgb'])
        if animate and 'AnimNext' in props:
            frames=[result['pixels']]
            for next_frame in list(self.animation_chain(index))[1:]:
                other=self.texture(next_frame,size)
                if other['palette']!=result['palette']:
                    lut=bytes(min(range(256),key=lambda j:sum((a-b)**2 for a,b in zip(c,result['palette_rgb'][j]))) for c in other['palette_rgb'])
                    other['pixels']=other['pixels'].translate(lut)
                frames.append(other['pixels'])
            result.update(animation_pixels=frames,animation_rate=max(1,round(struct.unpack('<f',props.get('MaxFrameRate',struct.pack('<f',10)))[0])),procedural_mode='Retail AnimNext chain')
        return result

    def media(self, index):
        _, reader = property_reader(self.exports[index-1], self.names)
        extension = self.names[reader.index()].lower()
        size = reader.index()
        if size < 0:
            raise ValueError('Invalid media length')
        return extension, reader.read(size)


class AssetLibrary:
    def __init__(self, folder):
        self.paths = {p.stem.lower():p for p in pathlib.Path(folder).iterdir() if p.is_file()}
        self.cache = {}

    def package(self, name):
        key = name.lower()
        if key not in self.cache:
            self.cache[key] = Package(self.paths[key]);self.cache[key].library=self
        return self.cache[key]

    def texture(self, reference, size=TEXTURE_SIZE, **options):
        package = self.package(reference[0])
        return package.texture(package.find(reference[1:],"Texture"), size, **options)


def write_textures(path, textures):
    if len(textures) > 120:
        raise ValueError('Texture palette VRAM budget exceeds 120 materials')
    text = ['/* Generated game textures; do not commit. */',
            f'#define GAME_TEXTURE_COUNT {len(textures)}',
            f'static const unsigned char game_texture_pixels[][{TEXTURE_TEXELS}] __attribute__((aligned(4))) = {{']
    text += ['{'+','.join(map(str, t['pixels']))+'},' for t in textures]
    text += ['};', 'static const unsigned short game_texture_palettes[][256] __attribute__((aligned(4))) = {']
    text += ['{'+','.join(map(str, t['palette']))+'},' for t in textures]
    text += ['};']
    text += ['static const unsigned char game_texture_alpha[]={'+','.join(str(int(t.get('alpha',False))) for t in textures)+'};']
    pathlib.Path(path).write_text('\n'.join(text)+'\n')

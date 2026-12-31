"""Offline, repeat-aware RGB filtering for the DS indexed texture paths."""
from collections import Counter
from pathlib import Path
import struct

def rgb(c):
    return c & 31, (c >> 5) & 31, (c >> 10) & 31

def half(image, side):
    # Separable [1 3 3 1] tent centred between samples. Keep fractional
    # channels until both passes finish, including across repeating seams.
    def pass_axis(src, width, height, rounding):
        out = []
        for x in range(width):
            for y in range(0, height, 2):
                a, b, c, d = (src[x + width*((y+i) % height)] for i in (-1,0,1,2))
                out.append(tuple((a[k]+3*(b[k]+c[k])+d[k]+rounding) >> (6 if rounding else 0)
                                 for k in range(3)))
        return out
    return pass_axis(pass_axis(image, side, side, 0), side//2, side, 32)

def indexed(colors, palette):
    def closest(c):
        r,g,b = c
        return min(range(len(palette)), key=lambda i:
                   2*(r-palette[i][0])**2 + 3*(g-palette[i][1])**2 + (b-palette[i][2])**2)
    lookup = {c:closest(c) for c in set(colors)}
    return [lookup[c] for c in colors]

def quantize(colors):
    # Median cut in RGB555, sharing one local palette between both levels.
    # Filtering palette indices directly would create false colours.
    counts = Counter(colors)
    def box(points):
        ranges = [max(p[i] for p in points)-min(p[i] for p in points) for i in range(3)]
        axis = max(range(3), key=ranges.__getitem__)
        weight = sum(counts[p] for p in points)
        return ranges[axis]**2*weight, axis, weight, points
    boxes = [box(list(counts))]
    while len(boxes)<16:
        item = max(boxes, key=lambda a:a[0])
        score, axis, weight, points = item
        if not score:
            break
        boxes.remove(item)
        points.sort(key=lambda p:p[axis])
        total = 0
        for split, p in enumerate(points[:-1], 1):
            total += counts[p]
            if total*2 >= weight:
                break
        boxes.extend((box(points[:split]),box(points[split:])))
    return [tuple((sum(p[i]*counts[p] for p in points)+w//2)//w for i in range(3))
            for _,_,w,points in boxes]

def chain(tile, palette):
    lut = list(map(rgb,struct.unpack('<16H',palette)))
    image = [lut[(p>>shift)&15] for p in tile for shift in (0,4)]
    small = half(image,64)
    colors = small + half(small,32)
    pal = quantize(colors)
    data = indexed(colors,pal)
    return (b''.join(struct.pack('<H',r | g<<5 | b<<10) for r,g,b in pal).ljust(32,b'\0')
            + bytes(lo | hi<<4 for lo,hi in zip(data[::2],data[1::2])))

def world():
    # Fixed record offsets allow loading only the selected materials.
    root = Path('build/nitrofs')
    vx = Path('prebuilt/vortex64.bin').read_bytes()
    ny = (root/'maps/nyleve.fx').read_bytes()
    alpha = {19,54,57,66,70,72,73,81,88,97}
    frames = {41:8,45:8,57:16,70:8,72:8,73:8,98:16}
    out = bytearray(191*672)
    off = 0
    for i in range(100):
        if i not in alpha and i not in frames:
            out[i*672:(i+1)*672] = chain(vx[off+32:off+2080],vx[off:off+32])
        off += 32 + frames.get(i,1)*(4096 if i in alpha else 2048)
    assert off == len(vx)
    off = 6*(512+8*4096)
    for i in range(91):
        if i not in (50,58,59,60,69,86):
            out[(100+i)*672:(101+i)*672] = chain(ny[off:off+2048],ny[off+2048:off+2080])
        off += 2080
    assert off == len(ny) and len(out)==191*672
    (root/'textures/mips.bin').write_bytes(out)

# Sixteen 32px tiles fit in the unused head of the castle's C window.
# These slots use the second RGB256 palette and have no transparent pixels.
CASTLE_SLOTS = (9,11,12,13,14,*range(16,27))

def castle(data):
    base = 53668
    pal = base+32*4096
    colors = list(map(rgb,struct.unpack_from('<256H',data,pal+512)))
    for slot in CASTLE_SLOTS:
        tile = data[base+slot*4096:base+(slot+1)*4096]
        assert len(tile)==4096 and 0 not in tile
        filtered = half([colors[p] for p in tile],64)
        data.extend(i+1 for i in indexed(filtered,colors[1:]))

    # Keep whole strips intact. Split an opaque batch into at most two
    # runs so close masonry and distant towers can use different levels
    # of the same tile. The token still carries its original visibility mask.
    header = pal+1536
    words,frames,templates,span,vertices,groups,peak = struct.unpack_from('<7I',data,header)
    assert (words,span,vertices)==(62952,12,6953)
    views = header+28
    verts = views+24*frames
    lut = struct.unpack_from('<4454h',data,verts+8*vertices)
    cells = verts+8*vertices+len(lut)*2
    refs = cells+28*groups
    pool = refs+2*templates
    runs = pool+21509*2
    def vertex(index):
        a,b = struct.unpack_from('<II',data,verts+8*index)
        return (lut[a&1023],lut[832+((a>>10)&1023)],lut[1386+(a>>20)],
                lut[2622+((b>>10)&1023)],lut[3580+(b>>20)])
    points = [vertex(i) for i in range(vertices)]
    strips = []
    for t in struct.unpack_from('<%dH'%templates,data,refs):
        pos = pool+2*t
        tags = struct.unpack_from('<%dH'%data[pos],data,pos+2)
        ids = [tag&8191 for tag in tags]
        ranges = [max(col)-min(col) for col in zip(*(points[i] for i in ids))]
        strips.append((ids,max(ranges[:3])*128*8,max(ranges[3:])))

    recipe = bytearray()
    last = set()
    max_splits = 0
    changed = total = 0
    for g in range(groups):
        # The third column of the actual Q12 view matrix gives negative depth.
        matrices = [struct.unpack_from('<12h',data,views+24*f)
                    for f in range(g*span,min(frames,(g+1)*span))]
        depths = {}
        def depth(i):
            if i not in depths:
                x,y,z = points[i][:3]
                depths[i] = min(-m[11]-((m[2]*x+m[5]*y+m[8]*z)>>12) for m in matrices)
            return depths[i]
        offset = runs+2*struct.unpack_from('<I',data,cells+28*g)[0]
        struct.pack_into('<I',data,cells+28*g,len(recipe)//2)
        selected = set()
        splits = 0
        while data[offset:offset+2]!=b'\0\0':
            fmt,count = struct.unpack_from('<HH',data,offset)
            slot = fmt&31
            assert not fmt&32
            end = offset+4+2*count
            if slot not in CASTLE_SLOTS:
                recipe.extend(data[offset:end])
            else:
                assert (fmt>>9)&15==1
                near,far = [],[]
                for token in struct.unpack_from('<%dH'%count,data,offset+4):
                    index = token&8191
                    ids,scale,uv = strips[index]
                    # Require every vertex to be distant throughout this
                    # window. A dead band prevents oscillating at the cutoff.
                    limit = 5 if index in last else 6
                    if uv and scale and min(map(depth,ids))*uv*4 >= scale*limit:
                        selected.add(index)
                        far.append(token)
                    else:
                        near.append(token)
                if near and far:
                    splits += 1
                mip = (fmt & ~31) | 32 | CASTLE_SLOTS.index(slot)
                for tag,group in ((fmt,near),(mip,far)):
                    if group:
                        recipe.extend(struct.pack('<%dH'%(2+len(group)),tag,len(group),*group))
                total += count
                changed += len(far)
            offset = end
        recipe.extend(bytes(2))
        max_splits = max(max_splits,splits)
        last = selected
    recipe.extend(bytes(-(runs+len(recipe))%4))
    data[runs:header+4+4*words] = recipe
    size = (runs+len(recipe)-header-4)//4
    # Bounded by source/flyby.h. No added vertices or polygons.
    assert words<=size<=words+1024 and max_splits<=16 and 0<changed<total
    struct.pack_into('<I',data,header,size)
    struct.pack_into('<I',data,header+24,peak+6*max_splits)
    print('Castle mip strips',changed,'of',total,'extra words',size-words,'max splits',max_splits)

if __name__ == '__main__':
    world()

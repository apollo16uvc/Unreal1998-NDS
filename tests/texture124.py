"""Validate the staged mip chains, masks and exact castle batch layout."""
from pathlib import Path
import struct
import sys

sys.path.insert(0,'tools')
from texture124 import CASTLE_SLOTS, chain, half, rgb

# A checkerboard must become uniform intermediate grey, even if indices
# 0 and 1 map to opposite ends of the brightness ramp.
tile = bytes(b for y in range(64) for b in [0x01 if y%2 else 0x10]*32)
filtered = chain(tile, struct.pack('<16H',0,32767,*([31]*14)))
assert len(filtered)==672 and not any(filtered[32:])
assert rgb(struct.unpack_from('<H',filtered)[0])==(16,16,16)
# A seam impulse influences both sides after downsampling.
pixels = [(0,0,0)]*64
pixels[0] = (31,0,0)
assert [c[0] for c in half(pixels,8)] == [4,0,0,1]+[0]*8+[1,0,0,0]

root = Path('build/nitrofs/textures')
data = (root/'mips.bin').read_bytes()
assert len(data)==191*672
for offset,count,excluded in [(0,100,{19,41,45,54,57,66,70,72,73,81,88,97,98}),
                              (100,91,{50,58,59,60,69,86})]:
    for m in range(count):
        record = data[(offset+m)*672:(offset+m+1)*672]
        if m in excluded:
            assert not any(record),m
        else:
            assert not any(c&32768 for c in struct.unpack_from('<16H',record))

old = Path('prebuilt/menu76.bin').read_bytes()
new = (root/'menu.bin').read_bytes()
start=53668+131072+1536
words,frames,templates,_,vertices,groups,peak=struct.unpack_from('<7I',old,start)
size=struct.unpack_from('<I',new,start)[0]
assert words<size<=words+1024
assert 0 not in new[-16384:] # palette index 0 would punch holes in castle walls
assert old[53668:start]==new[53668:start]
assert old[start+4+4*words:]==new[start+4+4*size:-16384]
cells=start+28+24*frames+8*vertices+4454*2
refs=cells+28*groups
pool=refs+templates*2
runs=pool+21509*2
assert old[start+28:cells]==new[start+28:cells] and old[refs:runs]==new[refs:runs]
used=set()
def batches(blob,group):
    pos=runs+2*struct.unpack_from('<I',blob,cells+28*group)[0]
    while blob[pos:pos+2]!=b'\0\0':
        tag,count=struct.unpack_from('<HH',blob,pos)
        yield tag,struct.unpack_from('<%dH'%count,blob,pos+4)
        pos+=4+2*count

def signature(blob,group):
    # Compare strip IDs, visibility and material/type flags, allowing only
    # the opaque mip grouping to change draw order.
    result=[]
    for tag,tokens in batches(blob,group):
        if tag&32:
            index=tag&31
            assert index<len(CASTLE_SLOTS) and CASTLE_SLOTS[index] not in (1,4,5,10,15)
            used.add(index)
            tag=(tag&~63)|CASTLE_SLOTS[index]
        result.extend((tag,token) for token in tokens)
    return sorted(result)

cost=[]
for offset in struct.unpack_from('<%dH'%templates,new,refs):
    pos=pool+2*offset
    info=struct.unpack_from('<H',new,pos)[0]
    tags=struct.unpack_from('<%dH'%(info&255),new,pos+2)
    assert not tags[0]&0xe000 # first vertex carries both colour and position
    cost.append((info>=512,sum(5-bool(t&0x6000)-bool(t&0x8000) for t in tags)))

def gx_words(group,mask):
    total=1 # list length
    for tag,tokens in batches(new,group):
        fire=tag&63==10
        active=strip=False
        for token in tokens:
            if not token&(mask<<13):
                continue
            if not active:
                total+=3 # texture and palette
            prior=strip
            strip,words=cost[token&8191]
            if fire or strip or prior or not active:
                total+=active+2+fire
            active=True
            total+=words
        if active:
            total+=1+2*fire
    return total

maximum=0
for group in range(groups):
    assert signature(new,group)==signature(old,group)
    for mask in (1,2,4,3,6,7):
        maximum=max(maximum,gx_words(group,mask))
assert len(used)==16 and maximum<=13037+260+16*6
print('PASS mip filtering, 191 material records,',groups*6,'castle windows, peak',maximum,'words')

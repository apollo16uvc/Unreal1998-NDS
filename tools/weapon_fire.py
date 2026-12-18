"""Deterministic bakes of the weapon's authored radial/ramp lightning and emitters.
Portable versions of DrawFlashRamp, SphereLightning, RampLightning, Emit,
DriftSlow and the non-rising in-place filter in UnFractal.cpp. Not world lights.
"""
from asset_config import TEXTURE_SIZE, TEXTURE_TEXELS

import math,random,struct
from PIL import Image
from export_bsp import property_reader,Reader
def bake(package,index):
    props,r=property_reader(package.exports[index-1],package.names)
    palette_ref=Reader(props['Palette']).index();_,pal=property_reader(package.exports[palette_ref-1],package.names);assert pal.index()==256;palette=pal.read(1024)
    assert r.index()==1;r.read(r.index());w,h,_,_=r.unpack('iiBB')
    sparks=[list(r.read(8)) for _ in range(r.index())]
    if any(s[0] not in (13,24,25) for s in sparks):raise ValueError('Unsupported weapon fire spark family')
    rng=random.Random(1998);byte=lambda:rng.randrange(256);signed=lambda n:n-256 if n>=128 else n
    table=[int(max(0,min(255,n/4+1-(255-props.get('RenderHeat',b'\xdc')[0])/16))) for n in range(1024)]
    phase=[round(127.45+127.5*math.sin(t*math.tau/256)) for t in range(256)];bitmap=bytearray(w*h);frames=[]
    def flash(x,y,xlen,ylen,c1,c2):
        if ((ylen&1) and ylen*2>=xlen) or ((xlen&1) and ylen*2<xlen):
            x+=-xlen if xlen&1 else xlen;y+=-ylen if ylen&1 else ylen;xlen^=1;ylen^=1;c1,c2=c2,c1
        major=1|max(xlen,ylen);noise=[byte() for _ in range(major)];total=sum(noise)
        xs=-1 if xlen&1 else 1;ys=-1 if ylen&1 else 1;rx=xlen*xs;ry=ylen*ys
        color=c1<<23;slope=int(((c2-c1)<<23)/major)
        if xlen>=ylen:
            pos=y<<6;bias=int(((ry<<6)-total)/major)
            for i in range(xlen):pos+=noise[i]+bias;color+=slope;bitmap[((pos>>6)&(h-1))*w+(x&(w-1))]=(color>>23)&255;x+=xs
        else:
            pos=x<<6;bias=int(((rx<<6)-total)/major)
            for i in range(ylen):pos+=noise[i]+bias;color+=slope;bitmap[(y&(h-1))*w+((pos>>6)&(w-1))]=(color>>23)&255;y+=ys
    for tick in range(144):
        i=0
        while i<len(sparks):
            s=sparks[i]
            if s[0]==25 and byte()>=s[7]:
                angle=byte();radius=s[6];dx=(radius*phase[angle]>>8)-radius//2;dy=(radius*phase[(angle+64)&255]>>8)-radius//2
                flash(s[2],s[3],(-dx)|1 if dx<=0 else dx&~1,(-dy)|1 if dy<=0 else dy&~1,s[1],s[1]>>2)
            elif s[0]==24 and s[1]:
                if s[6]:s[6]-=1;flash(s[2],s[3],s[4],s[5],s[1],s[1]>>3)
                elif byte()>=s[7]:s[6]=(1+byte())&5
            elif s[0]==13 and len(sparks)<1024 and byte()<64:sparks.append([129,s[1],s[2],s[3],s[4],s[5],0,s[7]])
            elif s[0]==129:
                s[1]=(s[1]-s[7])&255
                if s[1]>s[7]:
                    bitmap[s[3]*w+s[2]]=s[1]
                    for j,k,mask in [(2,4,w-1),(3,5,h-1)]:
                        if (byte()&127)<abs(signed(s[k])):s[j]=(s[j]+(1 if signed(s[k])>=0 else -1))&mask
                else:sparks[i]=sparks[-1];sparks.pop()
            i+=1
        first=bytes(bitmap[:w])
        for y in range(h):
            base=y*w;lower=bitmap[(y+1)*w:(y+2)*w] if y<h-1 else first
            for x in range(w):bitmap[base+x]=table[bitmap[base+x]+bitmap[base+(x-1)%w]+bitmap[base+(x+1)%w]+lower[x]]
        if tick in (128,140):frames.append(Image.frombytes('L',(w,h),bytes(bitmap)).resize((TEXTURE_SIZE,TEXTURE_SIZE),Image.Resampling.BOX).tobytes())
    colors=[(palette[i]>>3)|((palette[i+1]>>3)<<5)|((palette[i+2]>>3)<<10) for i in range(0,1024,4)]
    return [dict(pixels=f,palette=colors) for f in frames]

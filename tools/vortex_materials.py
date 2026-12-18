"""Offline sampling of retail Vortex materials at DS texture resolution."""
import math
import random
import struct
import numpy as np
from PIL import Image, ImageDraw


def masked_pixels(raw, width, height, size, pixels, palette):
    # Preserve coverage even when every output texel straddles a tiny opening.
    src=np.frombuffer(raw,np.uint8).reshape(height,width)
    coverage=np.asarray(Image.fromarray((src==0).astype('uint8')*255).resize((size,size),Image.Resampling.BOX))
    count=round(np.count_nonzero(src==0)*size*size/src.size)
    out=np.frombuffer(pixels,np.uint8).copy()
    colors=np.array(palette,dtype=int)
    replacement=1+int(np.argmin(((colors[1:]-colors[0])**2).sum(axis=1)))
    out[out==0]=replacement
    if count:
        y,x=np.indices((size,size))
        # Break equal-coverage ties across the pattern rather than filling one end.
        rank=coverage.astype(int)*256+((x*73+y*139+x*y*17)%251)
        out[np.argsort(-rank.ravel(),kind='stable')[:count]]=0
    return out.tobytes()


def fire_frames(sparks, props, w, h, size):
    kinds={s[0] for s in sparks}
    if not kinds or not kinds<={1,4,6,14,23,24,28}:
        raise ValueError('Procedural texture spark family is not implemented')
    rng=random.Random(1998);heat=np.zeros((h,w),np.float32);particles=[];frames=[]
    loss=(255-props.get('RenderHeat',b'\xff')[0])/16-1
    rising=bool(props.get('bRising',b'\0')[0])
    def signed(n):return n if n<128 else n-256
    for tick in range(96):
        canvas=Image.new('L',(w,h));draw=ImageDraw.Draw(canvas)
        for typ,power,x,y,a,b,c,d in sparks:
            if typ==1:heat[(y+rng.randrange(b+1))%h,(x+rng.randrange(a+1))%w]=power
            elif typ in (23,24):
                if rng.randrange(256)<d:continue
                dx,dy=signed(a),signed(b);steps=max(2,(abs(dx)+abs(dy))//5)
                last=(x,y)
                for k in range(1,steps+1):
                    f=k/steps;jitter=(rng.random()-.5)*math.sin(f*math.pi)*.09
                    end=(round(x+f*dx+jitter*dy),round(y+f*dy-jitter*dx))
                    draw.line([last,end],fill=round(power*(1-f*.78)) if typ==24 else power);last=end
            elif rng.random()<.58:
                if typ==28:
                    angle=(a+tick*d)*math.tau/256;vx,vy=math.cos(angle),math.sin(angle)
                elif typ==4:vx,vy=rng.uniform(-1,1),rng.uniform(-1,1)
                elif typ==6:vx,vy=rng.uniform(-.45,.45),-1
                else:vx,vy=signed(a)/128,signed(b)/128
                particles.append((x,y,vx,vy,power,typ))
        heat=np.maximum(heat,np.asarray(canvas))
        following=[]
        for x,y,vx,vy,v,typ in particles:
            heat[int(y)%h,int(x)%w]=max(v,heat[int(y)%h,int(x)%w])
            if v>12:following.append((x+vx,y+vy,vx,vy+(.04 if typ in (6,14) else 0),v-10,typ))
        particles=following
        row=np.roll(heat,-1,0) if rising else heat
        heat=np.clip((np.roll(row,1,1)+np.roll(row,-1,1)+np.roll(row,-1,0)+(row if rising else np.roll(row,1,0)))*.25-loss,0,255)
        if tick>=64 and tick%4==0:
            frames.append(Image.fromarray(heat.astype('uint8')).resize((size,size),Image.Resampling.BOX).tobytes())
    return frames


def wet_frames(base, props, w, h, size):
    # Advance a wrapped, damped height field on the original half-resolution
    # drop grid. Use its slope to refract the archived SourceTexture indices.
    H,W=h//2,w//2
    field=np.zeros((H,W),np.float32);prev=field.copy();y,x=np.indices((size,size))
    drops=[props['Drops' if i==0 else f'Drops[{i}]'] for i in range(struct.unpack('<i',props['NumDrops'])[0])]
    pixels=np.frombuffer(base['pixels'],np.uint8).reshape(size,size)
    frames=[];amp=props.get('WaveAmp',b'\x80')[0]/128
    for tick in range(128):
        wave=(np.roll(field,1,0)+np.roll(field,-1,0)+np.roll(field,1,1)+np.roll(field,-1,1))*.5-prev
        prev,field=field,wave*.979
        for typ,depth,dx,dy,a,b,c,d in drops:
            level=(depth-128)/16
            phase=math.sin((a+tick*max(d,4))*math.tau/256)
            if typ==0:field[dy%H,dx%W]=level
            elif typ==1:field[dy%H,dx%W]=level*phase
            elif typ in (8,9):
                for i in range(max(1,b//2)):field[(dy+(i if typ==9 else 0))%H,(dx+(i if typ==8 else 0))%W]=level*phase
            elif typ==19 and (tick+c)%max(4,d)==0:field[dy%H,dx%W]+=level or 7
        if tick>=64 and tick%8==0:
            sy,sx=y*H//size,x*W//size
            gx=(np.roll(field,-1,1)-field)[sy,sx];gy=(np.roll(field,-1,0)-field)[sy,sx]
            frames.append(pixels[(y+np.rint(gy*amp).astype(int))%size,(x+np.rint(gx*amp).astype(int))%size].tobytes())
    return frames

#ifndef MESH_LIGHTING_H
#define MESH_LIGHTING_H
#include "flash_lighting.h"

/* Inverse-transform the two strongest nearby sources once per mesh.
 * This keeps the cost of a long strip bounded during chain explosions.
 * Other lights still contribute at the probe. */
enum { MESH_LIGHTS=2 };
typedef struct {
    const Flash *source;
    int32_t p[3];
} MeshLamp;
typedef struct {
    unsigned count,base;
    MeshLamp lamp[MESH_LIGHTS];
} MeshLight;

#ifdef ARM9
__attribute__((noinline,target("arm")))
#endif
static void mesh_lights(MeshLight *q,const FlashLighting *l,const Scene *s,
                        const int32_t *probe,const int32_t *origin,int radius,unsigned base){
    unsigned mask=0,zone=0,best[MESH_LIGHTS]={0};
    q->count=0;
    q->base=base;
    for(unsigned i=0;i<l->count;i++){
        const Flash *f=l->lights+i;
        int range=f->radius+radius;
        if(abs(f->p[0]-origin[0])>=range || abs(f->p[1]-origin[1])>=range ||
           abs(f->p[2]-origin[2])>=range)continue;
        if(!zone)zone=campaign_zone(s,probe);
        if(!zone || f->zone!=zone)continue;
        int dx=f->p[0]-origin[0],dy=f->p[1]-origin[1],dz=f->p[2]-origin[2];
        unsigned d=(unsigned)dx*dx+(unsigned)dy*dy+(unsigned)dz*dz;
        if(d>=(unsigned)range*range)continue;
        unsigned power=f->rgb[0]+2*f->rgb[1]+f->rgb[2];
        unsigned span=(unsigned)range*range;
        /* Compare intensities only for nearby candidates. */
        unsigned score=power*((span-d)/((span>>8)+1)+1);
        mask|=1u<<i;
        unsigned k=best[0]<=best[1]?0:1;
        if(score<=best[k])continue;
        if(!best[k])q->count++;
        best[k]=score;
        q->lamp[k]=(MeshLamp){f,{dx,dy,dz}};
    }
    for(unsigned i=0;i<q->count;i++)
        mask&=~(1u<<(q->lamp[i].source-l->lights));
    if(mask)q->base=flash_color(l,mask,probe[0],probe[1],probe[2],base);
}

static inline void mesh_inverse(MeshLight *q,unsigned axis,int sine,int cosine){
    unsigned a=(axis+1)%3,b=(axis+2)%3;
    for(unsigned i=0;i<q->count;i++){
        int32_t *p=q->lamp[i].p;
        int x=p[a],y=p[b];
        p[a]=(x*cosine+y*sine+2048)>>12;
        p[b]=(y*cosine-x*sine+2048)>>12;
    }
}

/* Roll off the last few levels of each channel so an already bright
 * pickup retains some of the source hue under overlapping lights. */
static inline unsigned mesh_channel(unsigned base,unsigned add){
    unsigned value=base+((add+32)>>6);
    if(value>26 && base<31){
        unsigned knee=base>26?base:26;
        value=knee+((value-knee+1)>>1);
    }
    return value>31?31:value;
}
#ifdef ARM9
__attribute__((noinline,target("arm")))
#endif
static unsigned mesh_color(const MeshLight *q,const FlashLighting *l,int x,int y,int z){
    unsigned r=0,g=0,b=0;
    for(unsigned i=0;i<q->count;i++){
        const MeshLamp *m=q->lamp+i;
        const Flash *f=m->source;
        int dx=x-m->p[0],dy=y-m->p[1],dz=z-m->p[2];
        unsigned d=(unsigned)dx*dx+(unsigned)dy*dy+(unsigned)dz*dz;
        unsigned level=flash_level(l,f,d);
        r+=level*f->rgb[0];g+=level*f->rgb[1];b+=level*f->rgb[2];
    }
    return mesh_channel(q->base&31,r)|(mesh_channel((q->base>>5)&31,g)<<5)|
           (mesh_channel(q->base>>10,b)<<10);
}
#ifdef ARM9
static __attribute__((noinline,target("arm"))) void mesh_rotate(MeshLight *q,unsigned axis,int angle){
    if(q->count)mesh_inverse(q,axis,sinLerp(angle),cosLerp(angle));
    if(axis==0)glRotateXi(angle);
    else if(axis==1)glRotateYi(angle);
    else glRotateZi(angle);
}
#endif
#endif

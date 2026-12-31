#ifndef MODEL_LIGHTING_H
#define MODEL_LIGHTING_H
#include "vortex_lighting.h"

/* A local estimate of incident light from the nearest surfaces along
 * the six axes. Keep LIT3 references rather than frozen RGB values so
 * a pulse or trigger works even when the actor never moves. */
enum { PROBE_RANGE=1536, PROBE_STEP=96, PROBE_BLEND=8 };
enum { PROBE_EMPTY, PROBE_WARM, PROBE_LIVE, PROBE_STATIC };
typedef struct {
    int16_t anchor[3];
    uint16_t tags[18];
    uint8_t weights[18],count,state;
    uint16_t from,last,base[3];
    unsigned changed;
} ModelProbe;

typedef struct {
    unsigned depth,face;
    int a,b,c;
    unsigned half;
} ProbeHit;

static inline int probe_cross(const int16_t *a,const int16_t *b,const int32_t *p,int u,int v) {
    return (a[u]-p[u])*(b[v]-p[v])-(b[u]-p[u])*(a[v]-p[v]);
}

/* Intersection barycentrics in the plane perpendicular to the ray.
 * Project each face onto its widest plane. Works for either winding. */
static int probe_triangle(ProbeHit *hit,const int32_t *p,int k,
                          const int16_t *a,const int16_t *b,const int16_t *c) {
    int u=(k+1)%3,v=(k+2)%3;
    int x=probe_cross(b,c,p,u,v),y=probe_cross(c,a,p,u,v);
    if((x<0 && y>0) || (x>0 && y<0))return 0;
    int z=probe_cross(a,b,p,u,v);
    if(x<=0 && y<=0 && z<=0){x=-x;y=-y;z=-z;}
    if(x<0 || y<0 || z<0 || !(x|y|z))return 0;
    hit->a=x;hit->b=y;hit->c=z;
    return 1;
}

#ifdef ARM9
__attribute__((target("arm"),noinline))
#endif
static int probe_gather(ModelProbe *q,const Scene *s,const WorldLighting *l,const int32_t *p) {
    ProbeHit hits[6];
    for(int k=0;k<6;k++)hits[k].depth=PROBE_RANGE;
    unsigned zone=campaign_zone(s,p);
    uint16_t stack[64]={0};
    unsigned top=1;
    while(top){
        const SceneTree *n=&s->tree[stack[--top]];
        /* A box outside two slabs cannot intersect any of our rays. */
        int outside=0;
        for(int k=0;k<3;k++){
            int d=p[k]-n->high[k];
            if(d<=0)d=n->low[k]-p[k];
            if(d>0 && (d>PROBE_RANGE || ++outside>1)){outside=2;break;}
        }
        if(outside>1)continue;
        if(!n->count){
            if(top+2>64)break;
            stack[top++]=n->first;stack[top++]=n->right;
            continue;
        }
        for(unsigned i=n->first;i<(unsigned)n->first+n->count;i++){
            unsigned flags=s->flags[i];
            if(flags&(2|4|8))continue;
            if(zone && s->triangle_zones && s->triangle_zones[i][0]!=zone &&
               s->triangle_zones[i][1]!=zone)continue;
            const SceneFace *f=scene_face(s,i);
            const int16_t *r=f->normal;
            int k=abs(r[0])>=abs(r[1])?0:1;
            if(abs(r[2])>abs(r[k]))k=2;
            if(!r[k])continue;
            int d=p[0]*r[0]+p[1]*r[1]+p[2]*r[2]-16384*f->distance;
            if(d< -16384 && !(flags&1))continue;
            ProbeHit *hit=&hits[2*k+((d<0)!=(r[k]<0))];
            if(abs(d)>=(int)hit->depth*abs(r[k]))continue;
            const int16_t *t=s->triangles[i];
            unsigned half=0;
            if(!probe_triangle(hit,p,k,t,t+3,t+6)){
                if(!(flags&16))continue;
                int16_t fourth[5];scene_fourth(s,i,fourth);
                if(!probe_triangle(hit,p,k,t,t+6,fourth))continue;
                half=1;
            }
            hit->face=i;hit->half=half;hit->depth=abs(d)/abs(r[k]);
        }
    }

    /* A nearby wall carries more weight than a distant one. Unlit
     * signs occlude the ray without contributing their fullbright RGB. */
    unsigned sum=0,weight[6]={0};
    for(int k=0;k<6;k++){
        if(hits[k].depth>=PROBE_RANGE || s->colors[hits[k].face]==30*1057)continue;
        weight[k]=PROBE_RANGE-hits[k].depth;
        sum+=weight[k];
    }
    q->count=0;
    unsigned cumulative=0,used=0;
    for(int k=0;k<6;k++)if(weight[k]){
        ProbeHit *h=&hits[k];
        unsigned tag=s->colors[h->face];
        cumulative+=weight[k];
        unsigned end=(cumulative*255+sum/2)/sum;
        unsigned w=end-used;
        used=end;
        if(!w)continue;
        if(!(tag&32768)){
            q->tags[q->count]=tag;q->weights[q->count++]=w;
        }else{
            const uint16_t *tags=l->corners+(tag&32767);
            unsigned area=h->a+h->b+h->c;
            unsigned x=h->a,y=h->b;
            while(area>0xffffff){area>>=1;x>>=1;y>>=1;}
            unsigned a=x*w/area,b=y*w/area;
            q->tags[q->count]=tags[0];q->weights[q->count++]=a;
            q->tags[q->count]=tags[1+h->half];q->weights[q->count++]=b;
            q->tags[q->count]=tags[2+h->half];q->weights[q->count++]=w-a-b;
        }
    }
    /* Collapse constant corners once. A stationary model in a static
     * room requires no further corner lookups. Each sum fits in 13 bits. */
    memset(q->base,0,sizeof(q->base));
    if(!q->count)for(int k=0;k<3;k++)q->base[k]=10*255;
    unsigned animated=0;
    for(unsigned i=0;i<q->count;i++){
        unsigned tag=q->tags[i],w=q->weights[i];
        if(!w)continue;
        if(tag&32768){
            q->tags[animated]=tag;q->weights[animated++]=w;
        }else{
            for(int k=0;k<3;k++)q->base[k]+=((tag>>(5*k))&31)*w;
        }
    }
    q->count=animated;
    for(int k=0;k<3;k++)q->anchor[k]=p[k];
    return sum!=0;
}

static inline int probe_moved(const ModelProbe *q,const int32_t *p,int step) {
    return q->state==PROBE_EMPTY || abs(p[0]-q->anchor[0])>=step ||
           abs(p[1]-q->anchor[1])>=step || abs(p[2]-q->anchor[2])>=step;
}
static inline int probe_stale(const ModelProbe *q,const int32_t *p) {
    return probe_moved(q,p,PROBE_STEP);
}

static inline void probe_changed(ModelProbe *q,unsigned tick) {
    /* Only blend from a colour the player has actually seen. */
    q->changed=q->state>=PROBE_LIVE?tick-1:tick-PROBE_BLEND;
    q->from=q->last;
    q->state=PROBE_LIVE;
}

static unsigned probe_evaluate(ModelProbe *q,const WorldLighting *l,unsigned tick,unsigned fill) {
    if(q->state==PROBE_STATIC)return q->last;
    unsigned rgb[3]={q->base[0],q->base[1],q->base[2]};
    for(unsigned i=0;i<q->count;i++){
        unsigned c=light_color(l,q->tags[i]),w=q->weights[i];
        rgb[0]+=(c&31)*w;rgb[1]+=((c>>5)&31)*w;rgb[2]+=(c>>10)*w;
    }
    unsigned elapsed=tick-q->changed,out=0;
    for(int k=0;k<3;k++){
        unsigned value=(rgb[k]+128)>>8;
        /* Retain readable silhouettes above the baked shadow floor. */
        value+=fill;
        if(value>31)value=31;
        if(elapsed<PROBE_BLEND){
            unsigned old=(q->from>>(5*k))&31;
            value=(old*(PROBE_BLEND-elapsed)+value*elapsed+PROBE_BLEND/2)/PROBE_BLEND;
        }
        out|=value<<(5*k);
    }
    q->state=!q->count && elapsed>=PROBE_BLEND?PROBE_STATIC:PROBE_LIVE;
    return q->last=out;
}

static unsigned model_light(ModelProbe *q,const Scene *s,const WorldLighting *l,
                            const int32_t *p,unsigned tick,unsigned fill) {
    if(probe_moved(q,p,l->probe_step?l->probe_step:PROBE_STEP)){
        probe_gather(q,s,l,p);
        probe_changed(q,tick);
    }
    return probe_evaluate(q,l,tick,fill);
}
#endif

#ifndef VISIBILITY_BUDGET_H
#define VISIBILITY_BUDGET_H
#include "scene.h"
#include <stdlib.h>

/* An opaque rectangle that is guaranteed to remain in the world list.
 * Relative coordinates keep the projection test division-free. */
typedef struct {
    int axis,sign,distance;
    int lo[2],hi[2];
} WorldCover;

static inline int world_cover(const Scene *s,unsigned id,const int32_t eye[3],WorldCover *out){
    if((s->flags[id]&~128u)!=16)return 0;
    const short *p=s->triangles[id];
    int axes[2]={-1,-1};
    for(int k=0;k<3;k++){
        if(p[k]!=p[k+3]){if(axes[0]>=0)return 0;axes[0]=k;}
        if(p[k+3]!=p[k+6]){if(axes[1]>=0)return 0;axes[1]=k;}
    }
    if(axes[0]<0 || axes[1]<0 || axes[0]==axes[1])return 0;
    int a=3-axes[0]-axes[1],d=p[a]-eye[a];
    if(abs(d)<2*s->near_clip+16 || abs(d)>4096)return 0;
    out->axis=a;out->sign=d>0?1:-1;out->distance=abs(d);
    for(int k=0;k<2;k++){
        int j=(a+1+k)%3;
        /* Opposite corners, independent of any padded culling bounds. */
        int x=p[j]-eye[j],y=p[6+j]-eye[j];
        out->lo[k]=(x<y?x:y)+8;
        out->hi[k]=(x>y?x:y)-8;
        if(out->hi[k]-out->lo[k]<128)return 0;
    }
    return 1;
}

/* Project the whole target AABB onto the plane. Check both extreme
 * depths using the worst endpoint for each inequality. Restrict operand
 * sizes so the ARM9 can use signed 32-bit multiplies without overflow. */
static inline int cover_hides(const WorldCover *w,const int32_t eye[3],const int32_t p[3],const int32_t e[3]){
    int a=w->axis,d=w->sign*(p[a]-eye[a]),near=d-e[a],far=d+e[a];
    if(near<=w->distance+8 || far>16384)return 0;
    for(int k=0;k<2;k++){
        int j=(a+1+k)%3,x=p[j]-eye[j];
        if((x-e[j])*w->distance<=w->lo[k]*(w->lo[k]>0?far:near) ||
           (x+e[j])*w->distance>=w->hi[k]*(w->hi[k]>0?near:far))return 0;
    }
    return 1;
}
#endif

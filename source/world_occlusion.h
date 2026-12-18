#ifndef WORLD_OCCLUSION_H
#define WORLD_OCCLUSION_H
#include "visibility_budget.h"

/* Stable slots let child nodes inherit the parent's separating planes.
 * Slots not yet populated stay eligible for a later front-to-back visit. */
enum { WORLD_WALLS=4 };
typedef struct {WorldCover wall[WORLD_WALLS];unsigned count;} WorldOcclusion;

/* -1 outside the shadow, 0 straddling, 1 strictly inside. Only the
 * last case permits rejection. Restrict coordinates before products. */
static inline int shadow_box(const WorldCover *w,const int32_t eye[3],
                             const int16_t low[3],const int16_t high[3]){
    int a=w->axis,near=low[a]-eye[a],far=high[a]-eye[a];
    if(w->sign<0){int t=near;near=-far;far=-t;}
    if(far<=w->distance+8)return -1;
    if(far>16384)return 0;
    int inside=near>w->distance+8;
    if(!inside)near=w->distance+8;
    for(int k=0;k<2;k++){
        if(++a==3)a=0;
        int l=(low[a]-eye[a])*w->distance,h=(high[a]-eye[a])*w->distance;
        int lo=w->lo[k],hi=w->hi[k];
        if(h<=lo*(lo>0?near:far) || l>=hi*(hi>0?far:near))return -1;
        if(l<=lo*(lo>0?far:near) || h>=hi*(hi>0?near:far))inside=0;
    }
    return inside;
}
/* Leaf faces need only the inside test, with no child mask to propagate. */
static inline int shadow_inside(const WorldCover *w,const int32_t eye[3],const SceneBounds *b){
    int a=w->axis,near=b->low[a]-eye[a],far=b->high[a]-eye[a];
    if(w->sign<0){int t=near;near=-far;far=-t;}
    if(near<=w->distance+8 || far>16384)return 0;
    for(int k=0;k<2;k++){
        if(++a==3)a=0;
        int lo=w->lo[k],hi=w->hi[k];
        if((b->low[a]-eye[a])*w->distance<=lo*(lo>0?far:near) ||
           (b->high[a]-eye[a])*w->distance>=hi*(hi>0?near:far))return 0;
    }
    return 1;
}
static inline void add_wall(WorldOcclusion *o,const Scene *s,const SceneCamera *c,
                            unsigned id,const int32_t forward[3]){
    WorldCover *w=&o->wall[o->count];
    if(!world_cover(s,id,c->position,w))return;
    /* Ignore tiny projections and rectangles crossing the near plane. */
    if((int64_t)(w->hi[0]-w->lo[0])*(w->hi[1]-w->lo[1])*8 <
        w->distance*w->distance)return;
    const SceneBounds *b=s->bounds+id;
    int depth=0;
    for(int a=0;a<3;a++)
        depth+=forward[a]*((forward[a]<0?b->high[a]:b->low[a])-c->position[a]);
    if(depth>(s->near_clip+8)*4096)o->count++;
}
#endif

#ifndef OBJECT_LIGHTING_H
#define OBJECT_LIGHTING_H
#include "model_lighting.h"
#include "flash_lighting.h"

typedef struct {
    ModelProbe probe;
    unsigned expiry;
} GibProbe;

static inline unsigned debris_light(GibProbe *slots,unsigned i,const CampaignDebris *d,
                                     const Scene *s,const WorldLighting *l,const FlashLighting *f,
                                     const int32_t *p,unsigned tick) {
    /* Light the heart, carcass and container meshes in the world.
     * Placed flares have indices beyond the dynamic debris pool. */
    if(i>=32 || !l->count || (d->kind!=1 && d->kind!=3 && d->kind!=CONTAINER_FRAGMENT))return 32767;
    GibProbe *g=slots+i;
    /* Life and tick advance in lockstep even when the slot is off screen. */
    unsigned expiry=tick+d->life;
    if(g->expiry!=expiry){
        g->expiry=expiry;
        g->probe.state=PROBE_EMPTY;
    }
    unsigned tint=model_light(&g->probe,s,l,p,tick,7);
    return f->count?flash_model(f,s,p,tint):tint;
}

typedef struct {
    ModelProbe probe;
    int16_t sample[3];
    uint8_t key,valid;
} MoverProbe;

static inline int mover_lit_face(const MoverTriangle *t) {
    return !(t->flags&(2|8)) && t->material!=98 && t->color==32767;
}

/* Some centres lie inside a lift pit or wall. Search only as far as
 * one probe step past a face. Prefer the nearest open face in each
 * shell, breaking ties in favour of the walkable top (+Y). */
static int mover_surface(ModelProbe *q,const Scene *s,const WorldLighting *l,
                         const SceneBounds *b,const int32_t *center,int32_t *p) {
    static const int8_t axes[]={2,-2,1,-1,3,-3};
    static const int gaps[]={4,24,48,PROBE_STEP};
    for(unsigned shell=0;shell<sizeof(gaps)/sizeof(*gaps);shell++){
        int gap=gaps[shell];
        int best=INT32_MAX;
        for(int i=0;i<6;i++){
            int k=abs(axes[i])-1;
            int edge=axes[i]>0?b->high[k]+gap:b->low[k]-gap;
            int distance=abs(edge-center[k]);
            if(distance>=best)continue;
            int32_t at[3]={center[0],center[1],center[2]};
            at[k]=edge;
            if(!campaign_zone(s,at) || !scene_open(s,at,1))continue;
            ModelProbe trial={0};
            if(!probe_gather(&trial,s,l,at))continue;
            *q=trial;
            best=distance;
            memcpy(p,at,sizeof(at));
        }
        if(best!=INT32_MAX)return 1;
    }
    return 0;
}

static void mover_gather(MoverProbe *m,const Scene *s,const WorldLighting *l,
                         const MoverState *state,const int32_t *center,unsigned tick) {
    ModelProbe candidate={0};
    int32_t p[3]={center[0],center[1],center[2]};
    int found=probe_gather(&candidate,s,l,center) ||
              mover_surface(&candidate,s,l,&state->bounds,center,p);
    ModelProbe *q=&m->probe;
    if(found || !m->valid){
        candidate.state=q->state;
        candidate.last=q->last;
        *q=candidate;
        probe_changed(q,tick);
        m->valid=found;
        for(int k=0;k<3;k++)m->sample[k]=p[k];
    }
    /* A fully buried mover retains its last room references. Cache
     * against the real centre so the offset cannot force a new scan. */
    for(int k=0;k<3;k++)q->anchor[k]=center[k];
    m->key=state->key;
}

static inline unsigned mover_light(MoverProbe *m,const Scene *s,const WorldLighting *l,
                                    const FlashLighting *f,const MoverState *state,
                                    const int32_t *center,unsigned tick) {
    if(m->key!=state->key || probe_moved(&m->probe,center,l->probe_step?l->probe_step:PROBE_STEP))
        mover_gather(m,s,l,state,center,tick);
    unsigned tint=probe_evaluate(&m->probe,l,tick,6);
    if(!f || !f->count)return tint;
    int32_t p[3];
    for(int k=0;k<3;k++)p[k]=center[k]+m->sample[k]-m->probe.anchor[k];
    return flash_model(f,s,p,tint);
}
#endif

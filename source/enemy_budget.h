#ifndef ENEMY_BUDGET_H
#define ENEMY_BUDGET_H
#include "model_budget.h"

/* All reduced streams index the current full-detail animation pose. */
typedef struct {
    CharacterStream stream;
    uint16_t faces;
} EnemyMesh;
#include "../prebuilt/enemy_lod.h"

enum { ENEMY_FULL, ENEMY_MEDIUM, ENEMY_COMPACT, ENEMY_LOW, ENEMY_MINIMUM, ENEMY_SKIP };
typedef struct {
    const EnemyMesh *levels; /* NULL for fish, already just 22 faces */
    uint16_t instance,faces,vertices;
    uint8_t level;
} EnemyRequest;

/* Requests arrive in visibility order. Give every threat its smallest
 * complete mesh before improving any one of them. A loan may only come
 * from the removable world suffix identified by the caller. */
static unsigned enemy_allocate(EnemyRequest *q,unsigned count,
        unsigned budget,unsigned vertices,unsigned borrow,unsigned upgrade,
        unsigned faces,unsigned points){
    for(unsigned i=0;i<count;i++){
        EnemyRequest *r=q+i;
        unsigned f=r->levels?r->levels[ENEMY_MINIMUM-1].faces:r->faces;
        unsigned v=r->levels?r->levels[ENEMY_MINIMUM-1].stream.vertices:r->vertices;
        if(!model_fits(faces+f,points+v,budget,vertices,borrow)){
            r->level=ENEMY_SKIP;
            continue;
        }
        r->level=r->levels?ENEMY_MINIMUM:ENEMY_FULL;
        faces+=f;points+=v;
    }
    if(upgrade>borrow)upgrade=borrow;
    /* Restore UV seams first. The low and minimum meshes have equal
     * polygon counts, but seams can require extra strip vertices. Then
     * upgrade the whole group one tier at a time in visibility order. */
    for(int tier=ENEMY_LOW;tier>=ENEMY_FULL;tier--){
        for(unsigned i=0;i<count;i++){
            EnemyRequest *r=q+i;
            if(r->level!=tier+1)continue;
            const EnemyMesh *old=r->levels+tier;
            unsigned f=faces-old->faces+(tier?r->levels[tier-1].faces:r->faces);
            unsigned v=points-old->stream.vertices+(tier?r->levels[tier-1].stream.vertices:r->vertices);
            if(model_fits(f,v,budget,vertices,tier==ENEMY_LOW?borrow:upgrade)){
                r->level=tier;
                faces=f;points=v;
            }
        }
    }
    unsigned saved=0;
    for(unsigned i=0;i<count;i++){
        EnemyRequest *r=q+i;
        if(r->level==ENEMY_FULL || r->level==ENEMY_SKIP)continue;
        const EnemyMesh *lod=r->levels+r->level-1;
        saved+=r->faces-lod->faces;
        r->faces=lod->faces;
        r->vertices=lod->stream.vertices;
    }
    return saved;
}
#endif

#ifndef MODEL_BUDGET_H
#define MODEL_BUDGET_H
/* Draw whole strip streams. The two budgets include any reserved pickups.
 * One removable world face guarantees at least three source vertices. */
static inline int model_fits(unsigned polys,unsigned points,unsigned budget,
                             unsigned vertex_budget,unsigned borrow){
    return polys<=budget+borrow && points<=vertex_budget+3*borrow;
}
static inline unsigned model_credit(unsigned rank,unsigned kept,unsigned borrow){
    if(rank>=4)return 0;
    return kept && rank>=2 && borrow>256 ? 256 : borrow;
}
#include "scene.h"
static inline void model_bounds(SceneBounds *b,const short (*v)[3],unsigned count){
    for(int a=0;a<3;a++){
        int lo=0,hi=0;
        for(unsigned j=0;j<count;j++){
            if(v[j][a]<lo)lo=v[j][a];
            if(v[j][a]>hi)hi=v[j][a];
        }
        b->low[a]=lo;b->high[a]=hi;
    }
}
/* Select the box corner closest to the inside of a frustum plane.
 * Keep eight map units of slack for DS matrix quantization. */
static __attribute__((noinline)) int model_outside(const SceneBounds *b,const int32_t f[3],
    const int32_t r[3],const int32_t u[3],int depth,int side,int vertical,int slope){
    for(int k=0;k<2;k++){
        int offset=k?vertical:side,limit=k?slope:3825;
        int margin=(depth>>12)*limit+(8<<12);
        if(offset<=margin && -offset<=margin)continue;
        int sign=offset<0?-1:1;
        margin-=sign*offset;
        for(int a=0;a<3;a++){
            int normal=(f[a]*limit>>12)-sign*(k?u[a]:r[a]);
            margin+=normal*(normal<0?b->low[a]:b->high[a]);
        }
        if(margin<0)return 1;
    }
    return 0;
}
#endif

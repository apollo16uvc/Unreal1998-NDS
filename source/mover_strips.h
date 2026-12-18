#ifndef MOVER_STRIPS_H
#define MOVER_STRIPS_H
#include "actor_def.h"
#include <string.h>

/* One byte per source face. 0 = independent, 1..3 = cyclic start
 * corner + 1, 4..6 = append corner + 4. Never reorder brush faces. */
typedef struct { uint16_t faces, vertices; } MoverCost;
static inline int mover_match(const MoverTriangle *a,int i,const MoverTriangle *b,int j) {
    return !memcmp(a->points+3*i,b->points+3*j,6) && !memcmp(a->uv+2*i,b->uv+2*j,4);
}
static inline MoverCost mover_plan(const MoverTriangle *mesh,unsigned count,
                                   uint8_t *plan,unsigned first,int detail) {
    MoverCost cost={0};
    for(unsigned i=0;i<count;i++){
        const MoverTriangle *a=mesh+i;
        if(a->flags&2)continue;
        cost.faces++;
        cost.vertices+=3;
        if(!plan)continue;
#ifdef HAVE_SURFACE_DETAIL
        /* These faces can switch to separately cropped patches after load. */
        if(detail && surface_detail_find(detail_mover,DETAIL_MOVER_COUNT,first+i))continue;
#else
        (void)first;(void)detail;
#endif
        unsigned best=1;
        for(int start=0;start<3;start++){
            const MoverTriangle *p=a,*q=a;
            int u=(start+1)%3,v=(start+2)%3;
            for(unsigned n=1;i+n<count;n++){
                const MoverTriangle *b=a+n;
                if(b->material!=a->material || b->flags!=a->flags || b->color!=a->color)break;
#ifdef HAVE_SURFACE_DETAIL
                if(detail && surface_detail_find(detail_mover,DETAIL_MOVER_COUNT,first+i+n))break;
#endif
                int w=0;
                for(;w<3;w++){
                    int x=(w+1)%3,y=(w+2)%3;
                    if(mover_match(p,u,b,n&1?y:x) && mover_match(q,v,b,n&1?x:y))break;
                }
                if(w==3)break;
                /* Two nondegenerate triangles determine a unique shared
                 * oriented edge. Stop after the first successful start. */
                plan[i]=1+start;plan[i+n]=4+w;
                best=n+1;
                p=q;u=v;q=b;v=w;
            }
            if(best>1)break;
        }
        cost.faces+=best-1;cost.vertices+=best-1;
        i+=best-1;
    }
    return cost;
}

/* A strip A,B,C,D represents ABC and CBD. Emit B,D,C,A so that
 * the quad's 0-2 diagonal remains the original B-C edge. */
enum { MOVER_QUAD=128 };
static inline unsigned mover_quad_corner(unsigned start,unsigned n){
    return (start+(n==0?1:n==2?2:0))%3;
}
static inline int64_t mover_det(const int a[5],const int b[5],int x,int y){
    return (int64_t)a[x]*b[y]-(int64_t)a[y]*b[x];
}
static int mover_quad_valid(const MoverTriangle *t,unsigned start,unsigned append){
    int d[3][5];
    unsigned origin=mover_quad_corner(start,0);
    for(unsigned n=1;n<4;n++){
        const MoverTriangle *v=t+(n==1);
        unsigned a=n==1?append:mover_quad_corner(start,n);
        for(int k=0;k<3;k++)d[n-1][k]=v->points[a*3+k]-t->points[origin*3+k];
        for(int k=0;k<2;k++)d[n-1][k+3]=v->uv[a*2+k]-t->uv[origin*2+k];
    }
    /* Solve d1 = (u*d0 + v*d2)/area in one nondegenerate projection.
     * Positive coefficients and u+v>area require a strictly convex quad.
     * Recheck all coordinates including UV to reject folds and seams. */
    for(int x=0;x<3;x++){
        int y=(x+1)%3;
        int64_t area=mover_det(d[0],d[2],x,y);
        if(!area)continue;
        int64_t u=mover_det(d[1],d[2],x,y),v=mover_det(d[0],d[1],x,y);
        if(area<0){area=-area;u=-u;v=-v;}
        if(u<=0 || v<=0 || u+v<=area)return 0;
        for(int k=0;k<5;k++)if(area*d[1][k]!=u*d[0][k]+v*d[2][k])return 0;
        return 1;
    }
    return 0;
}
static inline MoverCost mover_render_plan(const MoverTriangle *mesh,const MoverDef *m,
                                          uint8_t *plan,int detail){
    MoverCost cost=mover_plan(mesh,m->count,plan,m->first,detail);
    if(!plan)return cost;
    /* Only rigid translations at a fixed quarter-turn orientation.
     * Other rotations can round a planar patch into a warped one. */
    for(unsigned k=0;k<m->key_count;k++)for(int j=0;j<3;j++)
        if(m->keys[k].rotation[j]!=m->keys[0].rotation[j] ||
           m->keys[k].rotation[j]%8192)return cost;
    for(unsigned i=0;i+1<m->count;i++){
        if(mesh[i].flags || !plan[i] || plan[i]>3 || plan[i+1]<4 ||
           (i+2<m->count && plan[i+2]>=4))continue;
        if(!mover_quad_valid(mesh+i,plan[i]-1,plan[i+1]-4))continue;
        plan[i]|=MOVER_QUAD;
        cost.faces--;
        i++;
    }
    return cost;
}
#endif

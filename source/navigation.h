#ifndef CAMPAIGN_NAVIGATION_H
#define CAMPAIGN_NAVIGATION_H
#include "../prebuilt/navigation126.h"
enum { NY_NAV_COUNT=sizeof(ny_nodes)/sizeof(*ny_nodes) };

/* PC Paths and upstreamPaths are directed. A hop count favors a long
 * detour over several short links, so charge distance in map units. */
typedef struct {
    const uint16_t *slot,*offset,*edge,*cost;
    unsigned count;
    const uint8_t *access;
} NavGraph;
enum { NAV_ANCHORS=5 };
static const NavGraph ny_graph={ny_nodes,ny_offsets,ny_edges,ny_costs,NY_NAV_COUNT,ny_access};
static const NavGraph vx_graph={vx_nodes,vx_offsets,vx_edges,vx_costs,sizeof(vx_nodes)/sizeof(*vx_nodes),NULL};
_Static_assert(sizeof(ny_access)==sizeof(ny_edges)/sizeof(*ny_edges),"reachspec clearance");
_Static_assert(sizeof(ny_costs)==sizeof(ny_edges) && sizeof(vx_costs)==sizeof(vx_edges),"reachspec distances");
typedef struct { unsigned node,distance; } NavAnchor;
typedef struct {
    uint32_t distance[NY_NAV_COUNT];
    uint16_t heap[NY_NAV_COUNT],index[NY_NAV_COUNT],first[NY_NAV_COUNT];
    unsigned size;
} NavQueue;
/* One synchronous search at a time. Avoid a 3 KiB allocation on the ARM9 stack. */
static void nav_place(NavQueue *q,unsigned i,unsigned node){
    q->heap[i]=node;
    q->index[node]=i;
}
static void nav_offer(NavQueue *q,unsigned node,unsigned cost,unsigned first){
    if(q->distance[node]<=cost)return;
    unsigned i=q->distance[node]==UINT32_MAX?q->size++:q->index[node];
    q->distance[node]=cost;
    q->first[node]=first;
    while(i){
        unsigned up=(i-1)/2,parent=q->heap[up];
        if(q->distance[parent]<=cost)break;
        nav_place(q,i,parent);
        i=up;
    }
    nav_place(q,i,node);
}
static unsigned nav_pop(NavQueue *q){
    unsigned node=q->heap[0],last=q->heap[--q->size],i=0;
    while(i*2+1<q->size){
        unsigned j=i*2+1;
        if(j+1<q->size && q->distance[q->heap[j+1]]<q->distance[q->heap[j]])j++;
        if(q->distance[last]<=q->distance[q->heap[j]])break;
        nav_place(q,i,q->heap[j]);
        i=j;
    }
    if(q->size)nav_place(q,i,last);
    return node;
}
static int nav_shortest(const NavGraph *g,const NavAnchor *from,unsigned nf,
                        const NavAnchor *to,unsigned nt,unsigned radius,int avoid,unsigned ability){
    static NavQueue q;
    if(!nf || !nt || g->count>NY_NAV_COUNT)return -1;
    memset(q.distance,255,g->count*sizeof(*q.distance));
    q.size=0;
    for(unsigned i=0;i<nf;i++){
        unsigned n=from[i].node;
        if(g->slot[n]!=avoid)nav_offer(&q,n,from[i].distance,from[i].distance<=radius?UINT16_MAX:n);
    }
    unsigned best=UINT32_MAX;
    int result=-1;
    while(q.size){
        unsigned n=nav_pop(&q),d=q.distance[n];
        if(d>=best)break;
        for(unsigned j=0;j<nt;j++){
            if(n!=to[j].node || d+to[j].distance>=best || q.first[n]==UINT16_MAX)continue;
            best=d+to[j].distance;
            result=g->slot[q.first[n]];
        }
        for(unsigned j=g->offset[n];j<g->offset[n+1];j++){
            unsigned next=g->edge[j];
            if(g->slot[next]==avoid || (g->access && !(g->access[j]&ability)))continue;
            nav_offer(&q,next,d+g->cost[j],q.first[n]==UINT16_MAX?next:q.first[n]);
        }
    }
    return result;
}
#endif

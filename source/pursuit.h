#ifndef CAMPAIGN_PURSUIT_H
#define CAMPAIGN_PURSUIT_H
#include "navigation.h"

static EnemyMemory *ny_memory(Campaign *c,unsigned slot){
    for(unsigned n=0;n<c->listener_count;n++)
        if(c->listeners[n]==slot)return c->memory+n;
    return NULL;
}
static unsigned nav_radius(const Campaign *c,const ActorDef *a){
    int reach=35*c->map->unit_scale_q16/65536;
    return a->radius>reach?a->radius:reach;
}

/* Rank nearby nodes before tracing. Test several starts and destinations
 * because the nearest visible node can be a dead end or one-way drop. */
static unsigned nav_anchors(Campaign *c,const NavGraph *g,const int32_t *p,int flying,
                            NavAnchor *out){
    unsigned count=0;
    int radius=720*c->map->unit_scale_q16/65536;
    int vertical=flying?radius:140*c->map->unit_scale_q16/65536;
    NavAnchor candidates[NAV_ANCHORS*2];
    for(unsigned i=0;i<g->count;i++){
        const int32_t *q=c->states[g->slot[i]].position;
        if(abs(p[1]-q[1])>vertical || abs(p[0]-q[0])>radius || abs(p[2]-q[2])>radius)continue;
        int32_t delta[3];
        unsigned d=ny_delta(p,q,delta);
        if(d>(unsigned)(radius*radius))continue;
        unsigned k=count;
        while(k && d<candidates[k-1].distance)k--;
        if(k>=2*NAV_ANCHORS)continue;
        if(count<2*NAV_ANCHORS)count++;
        for(unsigned j=count-1;j>k;j--)candidates[j]=candidates[j-1];
        candidates[k]=(NavAnchor){i,d};
    }
    unsigned n=0;
    for(unsigned j=0;j<count && n<NAV_ANCHORS;j++){
        unsigned i=candidates[j].node;
        if(ny_clear_path(c,p,c->states[g->slot[i]].position))
            out[n++]=(NavAnchor){i,(unsigned)sqrt((double)candidates[j].distance)};
    }
    return n;
}
static int ny_waypoint(Campaign *c,const ActorDef *a,const ActorState *s,const int32_t *goal,int avoid){
    const NavGraph *g=c->map->actor_count==946 && c->map->actors[763].export_index==4484?
        &ny_graph:c->map->actor_count==608 && c->map->actors[284].export_index==326?&vx_graph:NULL;
    if(!g)return -1;
    NavAnchor start[NAV_ANCHORS],end[NAV_ANCHORS];
    int fly=a->type==ACTOR_MANTA;
    unsigned ns=nav_anchors(c,g,s->position,fly,start);
    unsigned ne=nav_anchors(c,g,goal,fly,end);
    /* Prefer a known reachable endpoint over a speculative straight
     * shortcut to it from across a drop or over a low wall. */
    if(ne>1 && end[0].distance<=nav_radius(c,a)){
        int hop=nav_shortest(g,start,ns,end,1,nav_radius(c,a),avoid,fly?2:1);
        if(hop>=0)return hop;
    }
    return nav_shortest(g,start,ns,end,ne,nav_radius(c,a),avoid,fly?2:1);
}

/* Follow one previously observed location, never the hidden player's
 * current coordinates. Check the actual body at every step. A blocked
 * first hop temporarily leaves the graph while we try a wall adjustment. */
static int ny_pursue(Campaign *c,const ActorDef *a,ActorState *s,EnemyMemory *m,
                     const int32_t *goal){
    int32_t v[3];
    ny_delta(s->position,goal,v);
    int flying=a->type==ACTOR_MANTA;
    int reach=nav_radius(c,a);
    EnemySteering *steer=&c->steering[m-c->memory];
    if(!m->reroute || c->ticks>=m->reroute){
        m->waypoint=-1;
        int blocked=steer->retry>c->ticks;
        if(!blocked && ny_clear_path(c,s->position,goal)){
            m->waypoint=-1;
            m->reroute=c->ticks+30;
        }else if(c->path_tick!=c->ticks){
            c->path_tick=c->ticks;
            m->waypoint=ny_waypoint(c,a,s,goal,blocked?steer->blocked:-1);
            m->reroute=c->ticks+(m->waypoint<0?15:flying?135:45);
        }
    }
    if((unsigned)m->waypoint<c->map->actor_count){
        const int32_t *wp=c->states[m->waypoint].position;
        int32_t dir[3];
        ny_delta(s->position,wp,dir);
        int64_t d2=(int64_t)dir[0]*dir[0]+(int64_t)dir[2]*dir[2];
        if(flying)d2+=(int64_t)dir[1]*dir[1];
        if(d2<=reach*reach){
            m->waypoint=-1;
            m->reroute=0;
        }else memcpy(v,dir,sizeof(v));
    }
    if(!flying)v[1]=0;
    int d=(int)sqrt((double)v[0]*v[0]+(double)v[1]*v[1]+(double)v[2]*v[2]);
    if(!d)return 0;
    ny_face(s,v);
    if(ny_move(c,a,s,v,d))return 1;
    if(flying && v[1]){
        /* Cross a lip level before descending, or climb a vertical wall
         * without trying to move through it at the same time. */
        int32_t flat[3]={v[0],0,v[2]};
        int len=(int)sqrt((double)v[0]*v[0]+(double)v[2]*v[2]);
        if(len && ny_move(c,a,s,flat,len))return 1;
        int32_t vertical[3]={0,v[1]>0?1:-1,0};
        if(ny_move(c,a,s,vertical,1))return 1;
    }
    if(steer->retry<=c->ticks){
        steer->blocked=m->waypoint;
        steer->retry=c->ticks+60;
        m->waypoint=-1;
        m->reroute=0;
    }
    /* Try 45 degree slides before following either wall. Retain the
     * chosen side to avoid flipping direction on successive ticks. */
    int side=steer->until>c->ticks?steer->side:((s-c->states)&1?1:-1);
    for(int i=0;i<4;i++){
        int turn=(i&1)?-side:side;
        int f=i<2;
        int32_t dir[3]={f*v[0]+turn*v[2],v[1],f*v[2]-turn*v[0]};
        int len=(int)sqrt((double)dir[0]*dir[0]+(double)dir[1]*dir[1]+(double)dir[2]*dir[2]);
        if(len && ny_move(c,a,s,dir,len)){
            steer->side=turn;steer->until=c->ticks+45;
            ny_face(s,dir);return 1;
        }
    }
    if(flying){
        int32_t up[3]={0,1,0};
        if(ny_move(c,a,s,up,1))return 1;
        up[1]=-1;
        return ny_move(c,a,s,up,1);
    }
    return 0;
}
#endif

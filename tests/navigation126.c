#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "navigation.h"

static void graph_check(const NavGraph *g,const char *path,unsigned nodes,unsigned links){
    MapFile retail;
    assert(map_file_load(&retail,path));
    assert(g->count==nodes && g->offset[nodes]==links);
    for(unsigned i=0;i<nodes;i++){
        assert(g->slot[i]<retail.actor_count && g->offset[i]<=g->offset[i+1]);
        for(unsigned j=g->offset[i];j<g->offset[i+1];j++){
            unsigned k=g->edge[j];
            assert(k<nodes && g->slot[k]<retail.actor_count && k!=i);
            double sum=0;
            for(int axis=0;axis<3;axis++){
                int delta=retail.actors[g->slot[i]].position[axis]-retail.actors[g->slot[k]].position[axis];
                sum+=(double)delta*delta;
            }
            assert(sqrt(sum)<=1000.0*retail.unit_scale_q16/65536+2);
            assert(g->cost[j]>0 && fabs(sqrt(sum)-g->cost[j])<=3);
            NavAnchor start={i,0},end={k,0};
            if(!g->access || g->access[j])assert(nav_shortest(g,&start,1,&end,1,1,-1,3)>=0);
        }
    }
    printf("PASS %s, %u nodes and %u bounded directed edges\n",path,nodes,links);
    map_file_unload(&retail);
}

static void obstacle(int type,int blocker){
    ScenePlane floor={.normal={0,16384,0},.distance=-43,.front=-1,.back=-1,.csg=1};
    ActorDef actors[2]={
        {.type=type,.flags=2,.radius=25,.height=42,.data={180,0,0,1000}},
        {.type=blocker,.flags=2,.radius=35,.height=42,.position={0,0,-135},.data={1}}
    };
    MapFile map={.actors=actors,.actor_count=2,.unit_scale_q16=65536,
        .scene={.planes=&floor,.plane_count=1,.root_outside=1}};
    Campaign c;
    Combat gun={0};
    SceneCamera cam={0};
    Player player={.position={3000*65536,0,0},.scale=65536,.health=100};
    assert(campaign_init(&c,&map,0));
    int32_t ext[3]={5,5,5},target[3]={0,0,-480};
    assert(campaign_open(&c,c.states[1].position,ext)==(blocker==ACTOR_BLOCK_MONSTERS));
    campaign_noise(&c,target,900);
    assert(c.memory[0].expires==(type==ACTOR_SKAARJ?5400:1800));
    int lateral=0;
    for(int i=0;i<305;i++){
        campaign_tick(&c,&player,&gun,&cam);
        const int32_t *p=c.states->position;
        assert(c.memory[0].goal[2]==-480 && !c.memory[0].goal[0]);
        assert(p[0]*p[0]+(p[2]+135)*(p[2]+135)>=60*60);
        if(abs(p[0])>lateral)lateral=abs(p[0]);
        if(p[2]<=-450)break;
    }
    assert(lateral>=59 && c.states->position[2]<=-445);
    c.memory[0].expires=c.ticks+1;
    for(int i=0;i<4;i++)campaign_tick(&c,&player,&gun,&cam);
    assert(c.states->phase==(type==ACTOR_SKAARJ?SK_READY:NY_IDLE) && !c.memory[0].expires);
    campaign_release(&c);
}
/* Use the actual spawn, BSP, movers and props. Only a remembered goal
 * drives pursuit. All other pawns are disabled to isolate traversal. */
static void blind_routes(unsigned slot,int vertical,unsigned expected){
    MapFile map;
    assert(map_file_load(&map,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&map);
    Campaign c;
    assert(campaign_init(&c,&map,0));
    for(unsigned i=0;i<map.actor_count;i++)if(ny_pawn(map.actors[i].type))c.states[i].enabled=0;
    unsigned listener=0;
    while(listener<c.listener_count && c.listeners[listener]!=slot)listener++;
    assert(listener<c.listener_count);
    ActorState *s=c.states+slot;
    EnemyMemory *memory=c.memory+listener;
    unsigned routes=0;
    for(unsigned n=0;n<NY_NAV_COUNT;n++){
        const int32_t *goal=c.states[ny_nodes[n]].position;
        const int16_t *start=map.actors[slot].position;
        int x=start[0]-goal[0],z=start[2]-goal[2];
        if(abs(x)>1050 || abs(z)>1050 || abs(start[1]-goal[1])>vertical ||
           x*x+z*z<220*220 || x*x+z*z>1050*1050)continue;
        *s=(ActorState){.phase=NY_HUNT,.enabled=1,.health=200,.last_sound=-2};
        for(int k=0;k<3;k++)s->position[k]=start[k];
        SceneHit h;
        if(!scene_trace(&map.scene,s->position,goal,&h))continue;
        *memory=(EnemyMemory){.expires=c.ticks+1800,.waypoint=-1};
        memcpy(memory->goal,goal,sizeof(memory->goal));
        c.steering[listener]=(EnemySteering){0};
        Combat gun={0};
        SceneCamera cam={0};
        Player player={.health=2000,.scale=map.unit_scale_q16,.position={-12000*65536,0,5000*65536}};
        int hop=-1;
        for(int t=0;t<1500;t++){
            campaign_tick(&c,&player,&gun,&cam);
            if(hop<0 && memory->waypoint>0)hop=memory->waypoint;
            x=s->position[0]-goal[0];z=s->position[2]-goal[2];
            if(x*x+z*z<=41*41 && abs(s->position[1]-goal[1])<=20)break;
        }
        assert(hop>=0 && x*x+z*z<=41*41 && abs(s->position[1]-goal[1])<=20);
        assert(!memcmp(memory->goal,goal,sizeof(memory->goal)));
        routes++;
    }
    assert(routes==expected);
    printf("PASS %u occluded retail NyLeve goals from pawn %u, including elevation changes\n",routes,slot);
    campaign_release(&c);
    map_file_unload(&map);
}
int main(void){
    const uint16_t slot[]={10,11,12,13,14,15};
    const uint16_t offsets[]={0,2,3,4,5,5,5},edges[]={1,2,4,3,4},cost[]={600,70,200,40,120};
    NavGraph g={slot,offsets,edges,cost,6,NULL};
    NavAnchor starts[]={{5,0},{0,10}},ends[]={{4,10}};
    assert(nav_shortest(&g,starts,2,ends,1,20,-1,1)==12);
    assert(nav_shortest(&g,starts,2,ends,1,20,12,1)==11);
    assert(nav_shortest(&g,ends,1,starts,2,20,-1,1)==-1);
    assert(nav_shortest(&g,starts,1,ends,1,20,-1,1)==-1);
    const uint8_t access[]={3,2,3,3,3};
    g.access=access;
    assert(nav_shortest(&g,starts,2,ends,1,20,-1,1)==11);
    assert(nav_shortest(&g,starts,2,ends,1,20,-1,2)==12);
    puts("PASS weighted detour, dead end, blocked first hop and one-way route");
    graph_check(&ny_graph,"build/nitrofs/maps/nyleve.uds",259,681);
    graph_check(&vx_graph,"build/nitrofs/maps/vortex.uds",27,43);
    blind_routes(714,80,14);
    blind_routes(880,450,5);
    obstacle(ACTOR_BRUTE,ACTOR_STEEL);
    obstacle(ACTOR_SKAARJ,ACTOR_BLOCK_MONSTERS);
    puts("PASS Brute and Skaarj pursuit, crate and monster-only barrier clearance, memory timeout");
}

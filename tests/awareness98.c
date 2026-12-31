#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Campaign c;
static Player player={.health=100,.scale=65536};
static SceneCamera view;
static Combat gun={.weapon=1,.origin={0,0,500},.end={0,0,600}};
static void advance(int ticks){
    while(ticks--)campaign_tick(&c,&player,&gun,&view);
}
int main(void){
    ActorDef actors[4]={
        {.type=ACTOR_MANTA,.flags=2,.radius=23,.height=10,.data={78,0,0,1000}},
        {.type=ACTOR_TENTACLE,.flags=2,.data={50,0,0,100}},
        {.type=ACTOR_NALI,.flags=2,.data={40,0,0,100}},
        {.type=ACTOR_BRUTE,.flags=2,.radius=36,.height=36,.data={180,0,0,1000}}
    };
    MapFile m={.unit_scale_q16=65536,.actor_count=4,.actors=actors,.scene={.root_outside=1}};
    assert(campaign_init(&c,&m,0));
    ActorState *s=c.states;
    player.position[2]=500*65536;
    advance(12);
    assert(s->phase==NY_IDLE);
    int32_t far[3]={0,0,2100};
    campaign_noise(&c,far,1000);
    campaign_noise(&c,gun.origin,100);
    assert(s->phase==NY_IDLE);
    ScenePlane wall={.normal={0,0,-16384},.distance=-100,.front=-1,.back=-1,.csg=1};
    m.scene.planes=&wall;m.scene.plane_count=1;
    campaign_noise(&c,gun.origin,1000);
    assert(s->phase==NY_IDLE);
    m.scene.plane_count=0;
    s[3].phase=NY_ALARM;s[3].last_sound=2;
    campaign_shot(&c,&gun,17);
    assert(s->phase==NY_MOVE && c.memory[0].goal[2]==500);
    assert(s[1].phase==NY_IDLE && s[2].phase==NY_IDLE && s[3].phase==NY_ALARM);
    s[1].enabled=s[2].enabled=s[3].enabled=0;
    puts("PASS rear gunfire, distance, quiet noise, wall, Tentacle threshold, Nali and scripted alarm");
    advance(3);
    assert(s->position[2]>0);
    player.position[0]=3000*65536;
    advance(12);
    assert(s->phase==NY_HUNT && !s->position[0] && s->position[2]>20);
    assert(save_game(0,1,&c,&player,&gun,&view));
    Snapshot *snap=save_read(0);
    memset(c.memory,0,sizeof(c.memory));
    assert(snap && save_restore(snap,&c,&player,&gun,&view));
    free(snap);
    assert(c.memory[0].goal[2]==500 && c.memory[0].expires>c.ticks);
    advance(300);
    assert(s->phase==NY_IDLE && s->last_sound==-1 && !c.memory[0].expires);
    puts("PASS remembered pursuit, save and restore, timeout and disengagement");
    s[3].enabled=1;s[3].phase=NY_PATROL;s[3].last_sound=2;
    campaign_noise(&c,gun.origin,1000);
    assert(c.memory[2].resume==2);
    c.memory[2].expires=c.ticks+1;
    advance(3);
    assert(s[3].phase==NY_PATROL && s[3].last_sound==2);
    player.position[0]=0;player.position[2]=700*65536;
    advance(6);
    assert(c.memory[0].goal[2]==700);
    puts("PASS patrol resumption and reacquisition");
    campaign_release(&c);
    MoverDef door={.count=2,.key_count=2,.mode=MOVER_TIMED,.move_ticks=10,.flags=6};
    MoverTriangle mesh[2]={
        {.points={-100,0,-100,100,0,-100,100,0,100}},
        {.points={-100,0,-100,100,0,100,-100,0,100}}
    };
    ScenePlane floor={.normal={0,16384,0},.distance=-37,.front=-1,.back=-1,.csg=1};
    actors[3].position[2]=-200;
    m=(MapFile){.actors=actors+3,.actor_count=1,.unit_scale_q16=65536,
        .scene={.planes=&floor,.plane_count=1,.root_outside=1},
        .movers=&door,.mover_triangles=mesh,.mover_count=1,.mover_triangle_count=2};
    assert(campaign_init(&c,&m,0));
    campaign_noise(&c,gun.origin,1000);
    assert(c.states->phase==NY_IDLE);
    c.movers.states->position[1]=800;
    movers_rebuild(&c.movers);
    campaign_noise(&c,gun.origin,1000);
    assert(c.states->phase==NY_MOVE);
    player.position[0]=3000*65536;
    advance(12);
    assert(c.states->phase==NY_HUNT && c.states->position[2]>-200 && !c.states->position[0]);
    puts("PASS closed and open mover hearing, grounded Brute pursuit");
    campaign_release(&c);
}

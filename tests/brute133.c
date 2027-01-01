#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Campaign c;
static Player player;
static SceneCamera view;
static Combat gun;
static ActorDef actor;
static ScenePlane ground={.normal={0,16384,0},.distance=-43,.front=-1,.back=-1,.csg=1};
static MapFile map={.actors=&actor,.actor_count=1,.unit_scale_q16=65536,
    .scene={.root_outside=1,.planes=&ground,.plane_count=1}};

static void start(unsigned skill,int distance){
    if(c.map)campaign_release(&c);
    actor=(ActorDef){.type=ACTOR_BRUTE,.flags=2,.radius=42,.height=42,.data={180,0,0,1500}};
    player=(Player){.position={0,0,-distance*65536},.scale=65536,.health=200};
    view=(SceneCamera){0};gun=(Combat){0};
    assert(campaign_init(&c,&map,0));
    c.skill=skill;
}
static void step(unsigned n){while(n--)campaign_tick(&c,&player,&gun,&view);}
static unsigned sounds(unsigned sample){
    unsigned count=0;
    for(unsigned j=0;j<c.cue_count;j++)
        count+=c.cues[j].kind==CUE_NY && c.cues[j].sample==sample;
    return count;
}
static int lead(unsigned skill,int vx,unsigned seed){
    start(skill,600);
    c.random=seed;
    player.velocity[0]=vx;
    c.states->phase=NY_MOVE;c.states->last_sound=-2;
    step(3);
    assert(c.projectiles[6].life==419 && sounds(BR_IGNITE)==1 && !sounds(3));
    return c.projectiles[6].velocity[0];
}
int main(void){
    start(0,600);
    step(12);
    assert(c.states->phase==NY_WINDUP && !sounds(BR_IGNITE));
    step(43);assert(!c.projectiles[6].life);
    assert(save_game(0,1,&c,&player,&gun,&view));
    Snapshot *snap=save_read(0);
    step(1);
    assert(c.states->phase==NY_LEFT && sounds(BR_IGNITE)==1);
    int vx=c.projectiles[6].velocity[0];
    assert(snap && save_restore(snap,&c,&player,&gun,&view));free(snap);
    step(1);assert(c.projectiles[6].velocity[0]==vx && sounds(BR_IGNITE)==1);
    step(20);assert(sounds(BR_IGNITE)==2 && !sounds(3));
    /* Let both projectiles expire even when PC yaw error produces a miss. */
    c.states->enabled=0;
    step(420);assert(sounds(BR_BLAST)==2);
    puts("PASS T8, saved aim, alternating rocket ignition and detonation cues");
    start(3,600);step(12);
    assert(c.states->phase==NY_READY);
    step(8);assert(!c.projectiles[6].life);
    step(1);assert(c.projectiles[6].life==419);
    assert(lead(0,0,1)!=lead(0,0,2));
    assert(lead(3,3*65536,1)>lead(3,0,1)+65536);
    puts("PASS short fighter tween, randomized yaw and high skill moving target lead");
    start(1,90);step(21);
    assert(sounds(3)==1 && !sounds(BR_IGNITE));
    step(30);assert(sounds(3)==2 && player.health==186);
    start(1,90);step(21);
    player.position[2]=-150*65536;
    step(30);assert(sounds(3)==2 && player.health==186);
    start(1,90);step(21);
    player.position[2]=-158*65536;
    step(30);assert(sounds(3)==1 && player.health==200);
    puts("PASS pistol-whip windup, contact and evasion");
    start(1,1200);
    c.states->phase=NY_ADVANCE;c.states->last_sound=-2;c.states->touched=200;
    step(39);assert(sounds(BR_WALK1)+sounds(BR_WALK2)==1);
    assert(c.states->position[2]==-84 || c.states->position[2]==-85);
    start(1,1200);
    c.states->phase=NY_RUSH;c.states->last_sound=-2;c.states->touched=200;
    c.states->health=100;
    step(36);assert(sounds(BR_WALK1)+sounds(BR_WALK2)==2);
    assert(c.states->position[2]<-150);
    puts("PASS stride, walk and charge footstep timing");
    campaign_release(&c);
    return 0;
}

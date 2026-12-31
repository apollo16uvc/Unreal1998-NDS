#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static Player p;
static Combat gun;
static SceneCamera view;
static ActorDef actors[3];
static ScenePlane floor_plane={.normal={0,16384,0},.distance=-43,.front=-1,.back=-1,.csg=1};
static MapFile map={.actors=actors,.actor_count=3,.unit_scale_q16=65536,
    .scene={.planes=&floor_plane,.plane_count=1,.root_outside=1}};
static void step(int n){while(n--)campaign_tick(&c,&p,&gun,&view);}
static ActorState *start(int type){
    if(c.map)campaign_release(&c);
    actors[0]=(ActorDef){.type=type,.flags=2,.radius=42,.height=42,.data={180,0,0,1500}};
    actors[1]=actors[2]=actors[0];
    if(type==ACTOR_MANTA){actors[0].radius=23;actors[0].height=10;actors[0].data[0]=78;}
    assert(campaign_init(&c,&map,0));
    p=(Player){.position={0,0,-600*65536},.scale=65536,.health=100};
    c.states[1].enabled=c.states[2].enabled=0;
    c.states->phase=NY_MOVE;c.states->last_sound=-2;
    return c.states;
}
int main(void){
    ActorState *s=start(ACTOR_BRUTE);
    s[1].enabled=1;s[1].position[0]=300;
    s[2].enabled=1;s[2].position[0]=2400;
    step(3);
    assert(c.projectiles[6].life && s[1].last_sound==-2 && c.memory[1].goal[2]==-600);
    assert(s[2].last_sound==-1);
    puts("PASS local ally alert, remembered target and distance cutoff");
    ScenePlane wall={.normal={-16384,0,0},.distance=-100,.front=-1,.back=-1,.csg=1};
    map.scene.planes=&wall;
    s=start(ACTOR_BRUTE);
    s[1].enabled=1;s[1].position[0]=300;
    s[2].enabled=1;s[2].position[0]=-300;
    s[2].phase=NY_ALARM_WAIT;s[2].last_sound=1;s[2].timer=100;
    step(3);
    assert(c.projectiles[6].life && s[1].last_sound==-1 && !c.memory[1].expires);
    assert(s[2].phase==NY_ALARM_WAIT && s[2].last_sound==1);
    map.scene.planes=&floor_plane;
    puts("PASS wall isolation and scripted alarm priority");
    s=start(ACTOR_BRUTE);
    s[1].enabled=1;s[1].position[2]=-160;
    step(3);
    assert(!c.projectiles[6].life && (s->phase==NY_STEP_LEFT || s->phase==NY_STEP_RIGHT));
    step(9);
    assert(abs(s->position[0])>=15 && !s->position[2]);
    assert(save_game(0,1,&c,&p,&gun,&view));
    Snapshot *snap=save_read(0);
    step(6);
    int x=s->position[0];
    assert(snap && save_restore(snap,&c,&p,&gun,&view));free(snap);
    step(6);assert(s->position[0]==x);
    step(24);assert(c.projectiles[6].life);
    puts("PASS blocked firing lane, sidestep, mid-step save and resumed fire");
    s=start(ACTOR_BRUTE);
    s->phase=NY_STEP_LEFT;
    s[1].enabled=1;s[1].position[0]=-85;
    step(3);
    assert(s->position[0]>0 && s->phase==NY_STEP_RIGHT);
    s=start(ACTOR_BRUTE);
    s->touched=100;s->phase=NY_STRAFE_LEFT;
    step(3);assert(s->position[0]<0 && s->position[2]<0);
    s=start(ACTOR_BRUTE);
    s->touched=100;s->health=40;c.random=1;
    for(unsigned seed=1;seed<30 && s->phase!=NY_RUSH;seed++){
        s->phase=NY_MOVE;c.random=seed;step(3);
    }
    assert(s->phase==NY_RUSH);
    int before=s->position[2];step(3);assert(before-s->position[2]>=14);
    puts("PASS reverse around blocker, diagonal strafe and wounded rush");
    s=start(ACTOR_MANTA);
    s->phase=NY_RECOVER;s->touched=100;
    p.position[2]=-90*65536;step(36);
    assert(s->position[1]>0 && s->position[2]>0 && s->position[0]);
    s=start(ACTOR_MANTA);
    gun=(Combat){.weapon=1,.origin={0,0,-600},.end={0,0,50}};
    campaign_shot(&c,&gun,30);
    assert(s->phase==NY_STEP_LEFT || s->phase==NY_STEP_RIGHT);
    step(3);assert(s->position[1]>0 && s->position[0]);
    puts("PASS airborne breakaway after melee and damage");
    campaign_release(&c);
}

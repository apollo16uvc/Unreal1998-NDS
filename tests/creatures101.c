#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static ActorDef enemy;
static MapFile map={.scene={.root_outside=1},.actors=&enemy,.actor_count=1,.unit_scale_q16=65536};
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&view);}
static void reset(int type,int distance){
    if(c.map)campaign_release(&c);
    enemy=(ActorDef){.type=type,.flags=2,.radius=27,.height=12,.data={78,0,0,1500}};
    if(type==ACTOR_TENTACLE){enemy.height=36;enemy.radius=28;enemy.data[0]=50;}
    assert(campaign_init(&c,&map,0));
    p=(Player){.position={0,0,-distance*65536},.scale=65536,.health=100};
}
int main(void){
    reset(ACTOR_MANTA,100);c.skill=0;nyleve_skill(&c);step(90);
    assert(c.states->health==46 && c.states->phase==NY_IDLE && p.health==100);
    reset(ACTOR_MANTA,100);c.skill=2;nyleve_skill(&c);
    assert(c.states->health==78);
    c.states->last_sound=-2;c.states->phase=NY_MOVE;
    step(3);assert(p.health==100 && (c.states->phase==NY_STING_RUN || c.states->phase==NY_WHIP_RUN));
    step(15);assert(p.health==80 && p.velocity[2]<0);
    step(18);assert(p.health==80 && c.states->position[1]>0);
    reset(ACTOR_MANTA,110);c.states->last_sound=-2;c.states->phase=NY_MOVE;
    step(3);p.position[2]=-900*65536;step(40);assert(p.health==100);
    puts("PASS skill health, Easy neutrality, contact damage, recoil, escape and missed attack");
    reset(ACTOR_TENTACLE,90);step(125);
    assert(c.states->phase==NY_UNCURL && !c.projectiles[6].life);step(1);
    assert(c.projectiles[6].life==419 && c.projectiles[6].position[1]<-30*65536);
    step(15);assert(p.health==88 && p.velocity[2]<0);
    p.position[2]=-3000*65536;step(45);
    assert(c.states->phase==NY_WATCH && !c.states->position[2]);
    p.position[2]=-300*65536;step(120);assert(p.health<88);
    puts("PASS low muzzle, close-range projectile, stationary stakeout and reacquisition");
    campaign_release(&c);
}

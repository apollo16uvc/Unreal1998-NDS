#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static Player p;
static SceneCamera view;
static Combat b;
static ActorDef brute={.type=ACTOR_BRUTE,.flags=2,.radius=42,.height=42,.data={180,0,0,1500}};
static MapFile map={.actors=&brute,.actor_count=1,.unit_scale_q16=65536,.scene={.root_outside=1}};
static void reset(int distance){
    if(c.map)campaign_release(&c);
    assert(campaign_init(&c,&map,0));
    p=(Player){.position={0,0,-distance*65536},.scale=65536,.health=100};
    c.states->phase=NY_MOVE;c.states->last_sound=-2;
}
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&view);}
static void rocket(int z,int dz,unsigned life){
    c.projectiles[6]=(CampaignProjectile){.life=life,.charged=NY_ROCKET,.damage=21,
        .position={0,0,-z*65536},.velocity={0,0,-dz*65536}};
}
int main(void){
    reset(750);
    step(3);
    CampaignProjectile *r=c.projectiles+6;
    assert(r->life==419 && r->damage==21 && r->position[0]<0 && c.states->health==180);
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);
    reset(400);
    assert(snap && save_restore(snap,&c,&p,&b,&view));free(snap);
    step(19);assert(!r[1].life);step(1);
    assert(r[1].life==419 && r[1].position[0]>0 && r->life==399);
    c.states->health=0;
    step(75);
    assert(!r->life && !r[1].life && p.health==58 && p.velocity[2]<0);
    puts("PASS alternating salvo, mid-volley save, flight after shooter death, knockback");
    reset(170);step(3);
    assert(c.states->phase==NY_GUT && !r->life);
    step(20);assert(!r->life);step(1);assert(r->life && c.states->phase==NY_GUT_SECOND);
    step(20);assert(r->life && c.states->phase==NY_GUT_END && p.health==79);
    reset(90);step(34);assert(p.health==86 && !r->life && p.velocity[2]<0);
    reset(90);step(3);p.position[2]=-500*65536;step(31);assert(p.health==100);
    puts("PASS close-range double shot, melee hit and evasion");
    reset(500);c.states->enabled=0;
    rocket(450,100,10);step(1);
    assert(p.health==79 && !r->life);
    reset(500);c.states->enabled=0;c.skill=0;
    rocket(400,0,1);step(1);assert(p.health==100 && !r->life);
    reset(500);c.states->enabled=0;c.skill=3;
    rocket(400,0,1);step(1);assert(p.health==88);
    reset(500);c.states->enabled=0;p.armor=50;c.armor_absorption=50;
    rocket(480,10,5);step(1);assert(p.health==94 && p.armor==44);
    puts("PASS swept hit, timed detonation, skill radius, falloff and armour");
    ScenePlane wall={.normal={0,0,16384},.distance=-450,.front=-1,.back=-1,.csg=1};
    map.scene.planes=&wall;map.scene.plane_count=1;
    reset(500);c.states->enabled=0;rocket(445,12,10);step(1);
    assert(!r->life && p.health==100);
    reset(400);c.states->enabled=0;rocket(445,12,10);step(1);
    assert(!r->life && p.health<100);
    puts("PASS wall impact and cover");
    campaign_release(&c);
    map.scene.plane_count=0;
    ActorDef objects[3]={brute,brute,{.type=ACTOR_BREAKABLE,.flags=2,.radius=25,.height=22,.data={[12]=20,[13]=LOOT_CLIP}}};
    objects[1].position[0]=80;
    objects[2].position[2]=-90;
    map.actors=objects;map.actor_count=3;
    reset(500);
    rocket(50,20,10);r->charged|=1u<<12;
    step(1);
    assert(!r->life && c.states[2].phase==LOOT_RELEASED && !c.states[2].used);
    assert(c.states[0].health<180 && c.states[1].health<180);
    puts("PASS container impact, released loot, self splash and nearby pawn damage");
    campaign_release(&c);
    MoverDef door={.count=2,.key_count=2,.mode=MOVER_TIMED,.move_ticks=10,.flags=6};
    MoverTriangle mesh[2]={
        {.points={-100,0,-100,100,0,-100,100,0,100}},
        {.points={-100,0,-100,100,0,100,-100,0,100}}
    };
    memset(&map,0,sizeof(map));
    map=(MapFile){.actors=&brute,.actor_count=1,.unit_scale_q16=65536,.scene={.root_outside=1},
        .movers=&door,.mover_triangles=mesh,.mover_count=1,.mover_triangle_count=2};
    reset(35);c.states->enabled=0;
    rocket(-5,12,10);step(1);
    assert(!r->life && p.health==100);
    c.movers.states->position[1]=800;movers_rebuild(&c.movers);
    rocket(-5,12,10);step(3);
    assert(!r->life && p.health==79);
    puts("PASS closed and open mover");
    campaign_release(&c);
}

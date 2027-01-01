#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static ActorDef a[3];
static ScenePlane floor_plane={.normal={0,16384,0},.front=-1,.back=-1,.csg=1};
static MapFile m;
static void start(void){
    m=(MapFile){.actors=a,.actor_count=3,.unit_scale_q16=65536,
        .scene={.planes=&floor_plane,.plane_count=1,.root_outside=1}};
    assert(campaign_init(&c,&m,0));
    p=(Player){.position={0,50*65536,-300*65536},.scale=65536,.health=200};
    b=(Combat){.weapon=1};
    view=(SceneCamera){0};
}
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&view);}
static int count(unsigned kind){
    int n=0;
    for(int i=0;i<32;i++)n+=c.debris[i].life && c.debris[i].kind==kind;
    return n;
}
static void fire(int damage){
    memcpy(b.end,c.states->position,sizeof(b.end));
    memcpy(b.origin,b.end,sizeof(b.end));
    b.origin[2]-=80;
    b.shots++;
    campaign_shot(&c,&b,damage);
}
static void wall(void){
    start();
    b.origin[1]=100;
    for(int i=0;i<12;i++){
        b.end[1]=-10;b.shots++;
        campaign_shot(&c,&b,17);
        assert(b.impact_life && b.impact.normal[1]==16384);
    }
    assert(count(WALL_CHIP)>0 && count(WALL_CHIP)<=20);
    assert(c.effects[0].kind==FX_PUFF && c.effects[0].position[1]==9);
    for(int i=0;i<32;i++)if(c.debris[i].life)assert(c.debris[i].velocity[1]>0);
    step(181);assert(!count(WALL_CHIP));
    campaign_release(&c);
    puts("PASS wall impact normal, smoke, chip direction and expiry");
}
static void stack(void){
    a[0]=(ActorDef){.type=ACTOR_BREAKABLE,.flags=2,.position={0,12,0},.radius=12,.height=12,
        .data={[12]=20,[13]=LOOT_CLIP}};
    a[1]=a[0];a[1].position[1]=36;
    start();fire(17);
    assert(!b.impact_life && c.effects[0].kind==FX_PUFF && c.states[0].health==-17);
    fire(17);
    assert(c.states->phase==LOOT_RELEASED && count(CONTAINER_FRAGMENT)==12);
    assert(count(ACTOR_MOTION)==1);
    step(80);
    assert(c.states[1].position[1]<=13 && !c.states[1].used);
    assert(count(CONTAINER_FRAGMENT)>0);
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);assert(snap);
    CampaignDebris before[32];memcpy(before,c.debris,sizeof(before));
    step(12);assert(save_restore(snap,&c,&p,&b,&view));free(snap);
    assert(!memcmp(before,c.debris,sizeof(before)));
    for(int i=0;i<32;i++)c.debris[i]=(CampaignDebris){.kind=CONTAINER_FRAGMENT,.life=500};
    c.items.amount[ITEM_FLARE]=1;campaign_throw_flare(&c,&p,&view);
    assert(count(5)==1 && count(CONTAINER_FRAGMENT)==31);
    campaign_release(&c);
    puts("PASS stacked support loss, debris restore and flare priority");
}
static void blast(void){
    a[0]=(ActorDef){.type=ACTOR_BREAKABLE,.flags=2,.height=10,.radius=10,.position={0,20,25},.data={[12]=20}};
    a[1]=a[0];a[1].position[2]=-25;
    a[2]=a[0];a[2].position[0]=100;
    start();
    ScenePlane wall={.normal={0,0,-16384},.distance=-12,.front=-1,.back=-1,.csg=1};
    m.scene.planes=&wall;
    c.debris[0]=(CampaignDebris){.kind=5,.life=1,.position={0,20*65536,0}};
    step(1);
    assert(!c.states[0].used && c.states[1].used && !c.states[2].used);
    assert(count(CONTAINER_FRAGMENT)==12 && !count(5));
    campaign_release(&c);
    puts("PASS flare blast damages exposed wood and respects solid cover");
}
static void water(void){
    memset(a,0,sizeof(a));
    start();
    ScenePlane surface={.normal={0,16384,0},.front=-1,.back=-1};
    uint8_t zones[][2]={{2,1}};
    m.scene.planes=&surface;m.scene.plane_zones=zones;c.water_zones=1u<<2;
    for(int i=0;i<2;i++)c.debris[i]=(CampaignDebris){.kind=CONTAINER_FRAGMENT,
        .life=180,.position={0,2*65536,0},.velocity={0,-5*65536,0}};
    step(1);
    assert(c.debris[0].velocity[1]<-65536 && c.debris[0].velocity[1]>-2*65536);
    assert(c.effects[0].kind==FX_RING && !c.effects[1].life);
    campaign_release(&c);
    puts("PASS fragment water-entry damping and shared splash");
}
static void corpse(void){
    memset(a,0,sizeof(a));
    a[0]=(ActorDef){.type=ACTOR_BRUTE,.flags=2,.height=14,.radius=12,.position={0,30,0},.data={180}};
    start();fire(181);
    assert(c.states->phase==NY_DEAD && !b.impact_life);
    fire(500);assert(!c.states->used && !count(3));
    step(12);fire(500);assert(c.states->used && count(3)==8);
    campaign_release(&c);
    a[0].position[1]=800;
    start();fire(181);step(110);
    assert(c.states->used && count(3)==8);
    campaign_release(&c);
    puts("PASS dying interval, post-mortem damage and high fall breakup");
}
int main(void){
    wall();stack();blast();water();corpse();
}

#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static MapFile m;
static Player p;
static Combat b;
static SceneCamera cam;
static void init(unsigned actor){
    if(c.map)campaign_release(&c);
    assert(campaign_init(&c,&m,1));
    nyleve_skill(&c);
    p=(Player){.scale=56129,.health=2000};b=(Combat){0};cam=(SceneCamera){0};
    for(int k=0;k<3;k++){
        cam.position[k]=m.actors[actor].position[k];
        p.position[k]=cam.position[k]*65536;
    }
}
static void advance(int ticks){
    while(ticks--)campaign_tick(&c,&p,&b,&cam);
}
static void hit(unsigned slot,int damage){
    b.weapon=1;
    memcpy(b.origin,c.states[slot].position,sizeof(b.origin));
    memcpy(b.end,b.origin,sizeof(b.end));
    b.end[2]+=100;
    campaign_shot(&c,&b,damage);
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    for(int i=0;i<4;i++){
        init(618);c.skill=i;nyleve_skill(&c);
        assert(!!c.states[699].enabled==(i<2));
    }
    init(618);
    for(unsigned n=0;n<c.listener_count;n++)
        if(c.listeners[n]!=658)c.states[c.listeners[n]].enabled=0;
    advance(45);
    assert(c.states[699].phase==NY_IDLE && c.states[658].used);
    hit(699,10);
    assert(c.states[699].phase==NY_CRINGE && c.states[699].health==30);
    assert(save_game(1,1,&c,&p,&b,&cam));
    Snapshot *snap=save_read(1);
    init(618);
    assert(snap && save_restore(snap,&c,&p,&b,&cam));
    for(int k=0;k<3;k++)
        p.position[k]=(c.states[699].position[k]+(k==2?120:0))*65536;
    advance(45);
    assert(c.states[699].phase==NY_FLEE && c.states[699].position[2]<2755 && c.states[658].used);
    init(618);
    assert(save_restore(snap,&c,&p,&b,&cam));
    free(snap);
    assert(c.states[699].phase==NY_CRINGE && c.states[699].last_sound==-2);
    hit(699,50);
    assert(c.states[699].phase==NY_DEAD);
    advance(150);
    assert(!c.states[658].used && c.states[658].health==46);
    puts("PASS Nali skill gates, idle, fear save/restore and CFMantaNali on death");
    campaign_release(&c);
    ActorDef a={.type=ACTOR_NALI,.flags=2,.radius=21,.height=41,.data={40,0,0,1284}};
    ScenePlane floor={.normal={0,16384,0},.distance=-42,.front=-1,.back=-1,.csg=1};
    MapFile empty={.unit_scale_q16=65536,.actor_count=1,.actors=&a,
        .scene={.root_outside=1,.plane_count=1,.planes=&floor}};
    assert(campaign_init(&c,&empty,0));
    p=(Player){.position={0,0,-200*65536},.scale=65536,.health=100};
    hit(0,10);advance(36);
    assert(c.states->phase==NY_FLEE && c.states->position[2]>0);
    advance(113);
    floor.normal[1]=0;floor.normal[2]=16384;floor.distance=-100;
    advance(4);
    assert(c.states->phase==NY_FADE && !c.states->used);
    advance(520);
    assert(c.states->used && c.states->health>0);
    campaign_release(&c);
    puts("PASS Nali retreats from attacker and escapes alive behind cover");
}

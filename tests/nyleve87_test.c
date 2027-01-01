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

static void check_dispatcher(void){
    init(618);
    assert(c.states[657].phase==NY_DORMANT && c.states[657].used);
    advance(60);
    assert(c.states[709].position[2]==m.actors[709].position[2]);
    advance(10);
    assert(c.states[709].position[2]>m.actors[709].position[2]);
    assert(c.states[778].last_sound==426);
    assert(c.states[657].used);
    /* LesserBrute patrols at 60% of 130 UU/s. Check the actual two-second
     * stop and next destination, independently of the lift timer. */
    while(c.ticks<297 && c.states[714].phase!=NY_PAUSE)advance(1);
    assert(c.states[714].phase==NY_PAUSE && c.states[714].last_sound==304);
    assert(c.states[714].timer==c.ticks+120);
    advance(297-c.ticks);
    assert(c.states[657].used);
    advance(65);
    assert(!c.states[657].used && c.states[657].health==180);
    assert(c.states[778].last_sound==323 || c.states[778].last_sound==-2);
    assert(c.states[714].phase==NY_PATROL && c.states[714].last_sound==212);
    advance(180);
    assert(c.states[714].last_sound!=304);
    assert(c.states[785].last_sound!=362);
    assert(c.states[709].phase==NY_IDLE);
    puts("PASS Dist, TPoor throw, FS to FS2, BrElev five-second delay and patrol pauses");
}
static void check_factories(void){
    init(618);
    campaign_event(&c,m.actors[699].event,0);
    campaign_event(&c,m.actors[785].event,0);
    advance(150);
    assert(!c.states[658].used && !c.states[660].used);
    assert(c.states[660].health==46 && c.states[658].health==46);
    c.states[660].health=39;
    campaign_event(&c,m.actors[785].event,0);
    advance(2);
    assert(c.states[660].health==39);
    assert(save_game(1,1,&c,&p,&b,&cam));
    Snapshot *snap=save_read(1);
    init(618);
    assert(snap && save_restore(snap,&c,&p,&b,&cam));
    free(snap);
    assert(c.states[660].health==39 && !c.states[660].used);
    assert(c.states[657].used);
    init(618);
    c.skill=0;nyleve_skill(&c);
    campaign_event(&c,m.actors[785].event,0);
    advance(100);
    assert(c.states[660].used && !c.states[660].enabled);
    puts("PASS Manta spawns, factory capacity, difficulty exclusions and live creature save/restore");
}
static void check_life(void){
    init(688);
    assert(c.states[733].phase==NY_DORMANT);
    advance(20);
    assert(c.states[733].phase==NY_MOVE && memcmp(c.states[733].position,c.states[566].position,12)!=0);
    init(631);
    assert(c.flock_count==47);
    advance(50);
    unsigned moving=0;
    for(int j=0;j<6;j++){
        ActorState *s=c.states+m.actor_count+j;
        assert(s->enabled);
        if(memcmp(s->position,c.states[631].position,12))moving++;
    }
    assert(moving>0);
    init(781);
    advance(90);
    printf("Pool zone %d, health %d\n",c.in_water,p.health);
    assert(c.in_water && p.health<2000);
    init(841);
    advance(90);
    assert(c.in_water && p.health<2000 && c.states[841].phase==NY_HUNT);
    puts("PASS triggered bird, horsefly formation, bites in both NyLeve pools");
}
static void check_shot(void){
    ActorDef enemy={.type=ACTOR_TENTACLE,.flags=2,.radius=24,.height=31,
        .position={300,0,0},.data={50,0,0,856}};
    MapFile empty={.unit_scale_q16=56129,.actor_count=1,.actors=&enemy,.scene={.root_outside=1}};
    campaign_release(&c);
    assert(campaign_init(&c,&empty,0));
    p=(Player){.health=100,.scale=56129};b=(Combat){.weapon=1,.owned=2,.end={600,0,0}};cam=(SceneCamera){0};
    for(int j=0;j<130 && !c.projectiles[6].life;j++)advance(1);
    assert(c.projectiles[6].life && p.health==100);
    campaign_shot(&c,&b,125);
    advance(80);
    assert(p.health==93 && c.states[0].health==0);
    campaign_release(&c);
    puts("PASS projectile fired before death remains in flight");
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    check_dispatcher();
    check_factories();
    check_life();
    check_shot();
    map_file_unload(&m);
    return 0;
}

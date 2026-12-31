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
static ActorState *member(int slot,int n){
    return c.states+m.actor_count+m.actors[slot].data[11]+n;
}
static void shoot(ActorState *s,int damage){
    b.weapon=1;
    memcpy(b.end,s->position,sizeof(b.end));
    memcpy(b.origin,b.end,sizeof(b.origin));
    b.end[2]+=20;
    campaign_shot(&c,&b,damage);
}
static void stand(unsigned slot,int x,int z){
    for(int k=0;k<3;k++){
        cam.position[k]=m.actors[slot].position[k]+(k==0?x:k==2?z:0);
        p.position[k]=cam.position[k]*65536;
    }
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    init(781);
    assert(!c.states[692].enabled);
    c.skill=2;nyleve_skill(&c);assert(c.states[692].enabled);
    int seen=0;
    for(unsigned seed=0;seed<32;seed++){
        init(779);nyleve_wildlife_roll(&c,seed);
        assert(c.states[779].enabled && c.states[865].enabled);
        seen+=c.states[625].enabled;
    }
    assert(seen>0 && seen<32);
    puts("PASS school difficulty mask and optional rabbit spawns");
    init(781);nyleve_wildlife_roll(&c,2);advance(6);
    assert(member(781,2)->enabled && !member(781,3)->enabled);
    advance(18);
    assert(member(781,9)->enabled && p.health<2000);
    ActorState *fish=member(781,3);
    unsigned enabled=c.states[625].enabled;
    shoot(fish,10);
    assert(fish->used && (c.states[781].health&8));
    assert(save_game(1,1,&c,&p,&b,&cam));
    Snapshot *snap=save_read(1);
    init(781);assert(snap && save_restore(snap,&c,&p,&b,&cam));free(snap);
    assert(c.states[625].enabled==enabled);
    advance(30);
    assert(!member(781,3)->enabled && member(781,2)->enabled);
    stand(841,0,0);advance(312);
    assert(!member(781,2)->enabled && member(841,2)->enabled);
    stand(781,0,0);advance(30);
    assert(!member(781,3)->enabled && member(781,2)->enabled);
    puts("PASS three fish per batch, bite, save, stasis, return and permanent casualty");
    init(781);
    c.states[781].health=(1<<10)-2; /* isolate the first fish */
    advance(6);
    fish=member(781,0);
    fish->phase=NY_MOVE;
    p.health=100;
    for(int t=0;t<12;t++){
        memcpy(fish->position,c.states[781].position,sizeof(fish->position));
        advance(6);
    }
    assert(p.health==99);
    fish->position[0]+=70;advance(6);
    memcpy(fish->position,c.states[781].position,sizeof(fish->position));
    advance(6);assert(p.health==98);
    shoot(fish,10);assert(c.states[781].used);
    puts("PASS contact entry, separation, second bite and last casualty");
    init(781);advance(30);
    fish=member(781,0);
    memcpy(fish->position,c.states[631].position,sizeof(fish->position));
    advance(6);assert(fish->phase==NY_DROP);
    memcpy(fish->position,c.states[781].position,sizeof(fish->position));
    advance(6);assert(fish->phase==NY_MOVE || fish->phase==NY_MELEE);
    puts("PASS stranded fish flops and resumes swimming on re-entry");
    init(841);advance(90);
    assert(c.in_water && p.health==2000 && c.states[841].phase==NY_MOVE);
    assert(memcmp(c.states[841].position,cam.position,12));
    init(847);advance(90);assert(c.in_water && p.health==2000);
    puts("PASS moving passive schools in both pools");
    init(631);advance(30);
    ActorState *fly=member(631,0);
    assert(fly->enabled);shoot(fly,20);
    assert(!fly->used && fly->health==5 && c.states[631].health==0);
    puts("PASS horseflies do not intercept shots");
    init(625);
    ActorState *rabbit=c.states+625,*other=c.states+644;
    memcpy(other->position,rabbit->position,12);other->position[0]+=100;
    shoot(rabbit,4);assert(!rabbit->used);
    shoot(rabbit,5);assert(rabbit->used && other->phase==NY_FLEE);
    init(779);advance(6);assert(c.states[779].phase==NY_FLEE);
    puts("PASS rabbit threshold, nearby alarm and player bump");
    init(630);ActorState *bird=c.states+630;
    shoot(bird,10);assert(bird->health==7 && bird->phase==NY_RECOVER);
    advance(30);assert(bird->phase==NY_MOVE);
    shoot(bird,8);assert(bird->phase==NY_DEAD);
    int y=bird->position[1];advance(30);assert(bird->position[1]<y);
    init(636);advance(300);
    assert(c.states[636].touched && c.states[636].phase==NY_MOVE);
    puts("PASS bird hit recovery, falling death and circle waypoints");
    campaign_release(&c);map_file_unload(&m);
}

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
    unsigned colors=0;
    for(int j=0;j<10;j++){
        FlockRoute *route=c.flock+m.actors[781].data[11]+j;
        assert(route->skin<6 && route->rate>=70 && route->rate<170);
        colors|=1u<<route->skin;
    }
    assert(colors && (colors&(colors-1)));
    printf("PASS skin mask %02x and 0.7 to 1.7 swim speed multipliers\n",colors);
    ActorState *fish=member(781,3);
    unsigned enabled=c.states[625].enabled;
    shoot(fish,10);
    assert(fish->used && fish->phase==NY_DEAD && fish->enabled && (c.states[781].health&8));
    int corpse_y=fish->position[1];advance(12);assert(fish->position[1]>corpse_y);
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
    init(781);c.states[781].health=(1<<10)-2;
    advance(6);fish=member(781,0);shoot(fish,5);
    assert(!fish->used && fish->health==0);
    shoot(fish,21);assert(fish->used && !fish->enabled && c.states[781].used);
    int blood=0;
    for(int k=0;k<32;k++)blood+=c.debris[k].owner==781 && c.debris[k].kind==4;
    assert(blood==1);
    puts("PASS zero-health survival, overkill and blood spurt");
    init(781);advance(30);
    fish=member(781,0);
    memcpy(fish->position,c.states[631].position,sizeof(fish->position));
    advance(6);assert(fish->phase==NY_DROP);
    memcpy(fish->position,c.states[781].position,sizeof(fish->position));
    advance(6);assert(fish->phase==NY_MOVE || fish->phase==NY_MELEE);
    puts("PASS stranded fish flops and resumes swimming on re-entry");
    /* ATTITUDE_Ignore is not bNonAggressive. The embedded school script
     * only reads the latter. Verify both exported pools and an explicit
     * non-aggressive controller separately. */
    for(unsigned i=841;i<=847;i+=6){
        init(i);advance(90);
        assert(c.in_water && p.health<2000 && c.states[i].phase==NY_HUNT);
        assert(m.actors[i].data[12]==8 && !m.actors[i].data[10]);
    }
    ActorDef *school=(ActorDef *)m.actors+841;
    school->data[10]=1;init(841);advance(90);
    assert(c.in_water && p.health==2000 && c.states[841].phase==NY_MOVE);
    assert(memcmp(c.states[841].position,cam.position,12));
    school->data[10]=0;
    puts("PASS both ATTITUDE_Ignore pools hunt and bNonAggressive disables bites");
    init(631);advance(30);
    ActorState *fly=member(631,0);
    assert(fly->enabled);shoot(fly,20);
    assert(!fly->used && fly->health==5 && c.states[631].health==0);
    assert(member(631,5)->enabled && c.states[631].phase==NY_HUNT);
    for(int i=0;i<6;i++)assert(!((c.water_zones>>campaign_zone(&m.scene,member(631,i)->position))&1));
    stand(625,0,0);advance(3600);
    for(int i=0;i<6;i++)assert(!member(631,i)->enabled);
    for(int k=0;k<3;k++)p.position[k]=c.states[631].position[k]*65536;
    assert(p.health>0);advance(60);
    assert(member(631,5)->enabled);
    puts("PASS nonblocking dry flies, gradual dispersal and reactivation");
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

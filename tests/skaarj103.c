#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static ActorDef warrior={.type=ACTOR_SKAARJ,.flags=2,.radius=35,.height=46,.data={210,0,0,2500}};
static ScenePlane floor_plane={.normal={0,16384,0},.distance=-47,.front=-1,.back=-1,.csg=1};
static MapFile m={.unit_scale_q16=65536,.actor_count=1,.actors=&warrior,
    .scene={.root_outside=1,.planes=&floor_plane,.plane_count=1}};
static Campaign c;
static Combat b;
static SceneCamera view;
static Player p;
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&view);}
static void reset(int phase,int distance){
    if(c.map)campaign_release(&c);
    assert(campaign_init(&c,&m,0));
    p=(Player){.position={0,0,-distance*65536},.scale=65536,.health=100};
    c.states->phase=phase;
}
int main(void){
    for(unsigned d=0;d<4;d++){
        reset(SK_CLAW,70);c.skill=d;c.has_translator=1;
        step(11);assert(p.health==100-(d==3?17:14)*(2+(int)d)/5);
    }
    puts("PASS inventory damage scaling on all difficulties");
    reset(SK_CLAW,70);
    step(10);assert(p.health==100);
    step(1);assert(p.health==86);
    step(23);assert(p.health==72);
    reset(SK_SPIN,80);c.skill=3;
    step(20);assert(p.health==80);
    p.position[2]=-500*65536;step(7);assert(p.health==80);
    reset(SK_LUNGE,185);step(26);
    assert(c.states->position[2]<-75 && p.health==70);
    puts("PASS paired claw, Unreal skill spin, evaded second hit, single lunging hit");
    reset(0,320);step(6);
    assert(c.states->phase==SK_FIRE);
    step(7);assert(!c.projectiles[6].life);
    step(1);
    assert(c.projectiles[6].life==419 && c.projectiles[7].life==419);
    assert(c.projectiles[6].position[0]<0 && c.projectiles[7].position[0]>0);
    assert(c.projectiles[6].velocity[0]>c.projectiles[7].velocity[0]);
    c.states->health=0;step(26);assert(p.health==84);
    reset(SK_STRAFE_L,400);step(28);
    assert(c.states->position[0]>0 && c.projectiles[7].life);
    reset(SK_DODGE_R,400);step(25);
    assert(c.states->position[0]<0 && !c.projectiles[6].life);
    puts("PASS delayed twin bolts, flight after death, strafing fire and dodge");
    MapFile retail;
    assert(map_file_load(&retail,"build/nitrofs/maps/vortex.uds"));
    campaign_release(&c);assert(campaign_init(&c,&retail,0));
    int pos[]={4268,-3947,4664};
    p=(Player){.scale=retail.unit_scale_q16,.health=100};
    for(int k=0;k<3;k++)p.position[k]=pos[k]*65536;
    step(4);ActorState *s=c.states+586;
    assert(s->phase==1 && s->last_sound==286);
    b=(Combat){.weapon=1};
    for(int k=0;k<3;k++)b.end[k]=b.origin[k]=s->position[k];
    b.end[2]+=100;
    campaign_shot(&c,&b,10);
    assert(s->health==202 && s->touched>c.ticks);
    int x=s->position[0];step(8);assert(s->position[0]==x);
    step(200);assert(s->used && s->health==202);
    puts("PASS Vortex corridor hit reaction, alarm recovery and scripted removal");
    campaign_release(&c);
    assert(campaign_init(&c,&retail,0));
    p.position[0]=5550*65536;p.position[2]=3360*65536;
    step(70);
    assert(c.states[586].phase==SK_READY && !c.states[586].used);
    step(70);assert(p.health<100);
    puts("PASS blocked retail escape switches to combat");
    campaign_release(&c);
    map_file_unload(&retail);
}

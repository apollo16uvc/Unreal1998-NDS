#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PROP_CLIP_VERTICES 384
#include "pose_transition.h"

static Campaign c;
static Combat gun;
static Player p;
static SceneCamera view;
static ActorDef actor;
static ScenePlane floor_plane={.normal={0,16384,0},.distance=-43,.front=-1,.back=-1,.csg=1};
static MapFile map={.unit_scale_q16=65536,.actor_count=1,.actors=&actor,.scene={.root_outside=1}};
static void step(unsigned n){while(n--)campaign_tick(&c,&p,&gun,&view);}
static ActorState *start(int type,int phase,int distance){
    if(c.map)campaign_release(&c);
    actor=(ActorDef){.type=type,.flags=2,.radius=42,.height=42,.data={180,0,0,1500}};
    map.scene.planes=&floor_plane;map.scene.plane_count=type==ACTOR_BRUTE;
    if(type==ACTOR_MANTA){actor.radius=27;actor.height=12;}
    if(type==ACTOR_TENTACLE){actor.radius=28;actor.height=36;}
    assert(campaign_init(&c,&map,0));
    c.skill=2;
    p=(Player){.position={0,0,-distance*65536},.scale=65536,.health=100};
    c.states->phase=phase;c.states->last_sound=-2;
    return c.states;
}
static void check(AttackClip clip,unsigned end,unsigned a,unsigned b){
    assert(attack_end(clip)==end);
    assert(attack_notify(clip,clip.first)==a && attack_notify(clip,clip.second)==b);
    assert(!attack_sample(clip,0,8) && attack_sample(clip,end,8)==7);
    for(unsigned t=1;t<=end;t++)assert(attack_sample(clip,t-1,8)<=attack_sample(clip,t,8));
}
int main(void){
    check(ny_attack(ACTOR_BRUTE,NY_LEFT),38,20,0);
    check(ny_attack(ACTOR_BRUTE,NY_GUT_SECOND),66,21,41);
    check(ny_attack(ACTOR_BRUTE,NY_PUNCH),48,29,0);
    check(ny_attack(ACTOR_BRUTE,NY_MELEE),36,20,0);
    check(ny_attack(ACTOR_BRUTE,NY_WALK_FIRE),67,13,47);
    check(ny_attack(ACTOR_TENTACLE,NY_ATTACK),56,0,0);
    check(ny_attack(ACTOR_TENTACLE,NY_MELEE),58,36,0);
    check(ny_attack(ACTOR_MANTA,NY_REBOUND),58,0,0);
    check(sk_attack(SK_CLAW),40,11,34);
    check(sk_attack(SK_SPIN),38,20,27);
    check(sk_attack(SK_LUNGE),48,0,0);
    check(sk_attack(SK_FIRE),27,8,0);
    check(sk_attack(SK_STRAFE_L),52,28,0);
    check(sk_attack(SK_DODGE_R),48,0,0);
    for(int i=SK_CLAW;i<=SK_DODGE_R;i++)assert(sk_clips[i-SK_CLAW].count==sk_attack(i).frames);
    puts("PASS PC non-looping clip lengths, pose progression and 60 Hz notifications");

    ActorState *s=start(ACTOR_BRUTE,NY_ADVANCE,1100);
    step(3);assert(s->phase==NY_WALK_FIRE);
    step(12);assert(!c.projectiles[6].life && s->position[2]<0);
    step(1);assert(c.projectiles[6].life==419 && s->phase==NY_WALK_LEFT);
    step(33);assert(!c.projectiles[7].life);
    step(1);assert(s->timer==3 && c.projectiles[7].life==419 && s->phase==NY_WALK_END);
    step(19);assert(s->phase==NY_WALK_END);
    step(1);assert(s->phase!=NY_WALK_END);
    s=start(ACTOR_BRUTE,NY_MOVE,1100);
    actor.data[15]=NY_ORDER;actor.data[10]=60;actor.data[11]=100;
    step(40);assert(s->phase==NY_ATTACK && s->timer==3 && !c.projectiles[8].life);
    step(1);assert(s->touched==86 && !c.projectiles[8].life);
    step(44);assert(!c.projectiles[8].life);
    step(18);assert(c.projectiles[8].life);
    s=start(ACTOR_BRUTE,NY_MOVE,1100);
    actor.data[15]=NY_ORDER;actor.data[10]=12;actor.data[11]=80;
    step(41);assert(s->touched>=86 && s->touched<=161);
    step(44);assert(!c.projectiles[8].life);
    s=start(ACTOR_BRUTE,NY_MOVE,1100);
    step(3);
    ScenePlane wall={.normal={0,0,16384},.distance=-700,.front=-1,.back=-1,.csg=1};
    map.scene.planes=&wall;
    step(20);assert(!c.projectiles[7].life && s->phase==NY_ATTACK && s->timer==3);
    step(18);assert(s->phase==NY_HUNT && !c.projectiles[7].life);
    s=start(ACTOR_BRUTE,NY_PUNCH,90);
    step(28);assert(p.health==100);
    step(1);assert(p.health==86 && s->phase==NY_PUNCH_END);
    step(18);assert(p.health==86 && s->timer==0 && s->phase==NY_PUNCH_END);
    puts("PASS moving volley, bounded refire, covered second muzzle, punch and recovery");

    s=start(ACTOR_TENTACLE,NY_MOVE,80);c.water_zones=1;
    step(3);assert(s->phase==NY_MELEE);
    step(35);assert(p.health==100 && !c.projectiles[6].life);
    step(1);assert(p.health==70 && s->phase==NY_RECOVER);
    step(21);assert(p.health==70 && s->phase==NY_RECOVER);
    s=start(ACTOR_TENTACLE,NY_MOVE,80);c.water_zones=1;
    step(38);c.water_zones=0;step(1);
    assert(p.health==100 && s->phase==NY_RECOVER);
    s=start(ACTOR_TENTACLE,NY_MOVE,450);step(3);
    assert(s->phase==NY_ATTACK && c.projectiles[6].life==419);
    step(55);assert(s->phase==NY_ATTACK && s->timer==3);
    puts("PASS dry immediate spit, submerged smack, cancelled hit and full recovery");

    for(int phase=NY_STING_RUN;phase<=NY_WHIP_RUN;phase++){
        s=start(ACTOR_MANTA,phase,90);
        step(15);
        assert(p.health==80 && s->phase==(phase==NY_STING_RUN?NY_REBOUND:NY_WHIP_REBOUND));
        assert(ny_extra_pose(ACTOR_MANTA,phase,135)==ny_extra_pose(ACTOR_MANTA,s->phase,135));
        int z=s->position[2];
        assert(save_game(0,1,&c,&p,&gun,&view));
        Snapshot *snap=save_read(0);
        assert(snap && save_restore(snap,&c,&p,&gun,&view));free(snap);
        step(42);
        assert(s->position[2]>z && p.health==80 && s->timer==0);
        step(1);assert(s->touched==118 && (s->phase==NY_STEP_LEFT || s->phase==NY_STEP_RIGHT));
    }
    puts("PASS both Manta contact clips, saved rebound, no repeated hit and timed breakaway");

    s=start(ACTOR_SKAARJ,SK_FIRE,600);
    step(7);p.position[2]=-2400*65536;step(20);
    assert(!c.projectiles[6].life && s->phase==SK_HUNT && c.memory[0].goal[2]==-600);
    p.position[2]=-300*65536;step(1);assert(s->phase==SK_FIRE);
    step(7);s->phase=SK_HIT;s->timer=c.ticks;
    step(11);assert(!c.projectiles[6].life && s->phase==SK_HIT);
    campaign_release(&c);
    puts("PASS Skaarj sight loss before fire, reacquisition and interrupted fire");

    int16_t from[][3]={{-60,0,60}},to[][3]={{60,0,-60}};
    assert(pose_transition(1,10,1,1,0,from,1)==from);
    const int16_t (*blend)[3]=pose_transition(1,10,3,2,1,to,1);
    assert(blend[0][0]<0 && blend[0][0]>-60 && blend[0][2]>0);
    assert(pose_transition(1,11,3,2,1,to,1)==to);
    assert(pose_transition(1,10,7,2,1,to,1)==to);
    assert(pose_transition(2,10,8,3,2,from,1)==from);
    assert(ny_extra_pose(ACTOR_BRUTE,NY_PUNCH,233)==8*233);
    assert(ny_extra_pose(ACTOR_BRUTE,NY_PUNCH,135)==-1);
    assert(ny_extra_pose(ACTOR_MANTA,NY_WHIP_RUN,135)+8*135==BRUTE_T8);
    assert(ny_extra_pose(ACTOR_BRUTE,NY_WINDUP,233)==BRUTE_T8);
    assert(ny_extra_pose(ACTOR_BRUTE,NY_RUSH,233)+8*233==BRUTE_FIGHTER);
    assert(ny_extra_pose(ACTOR_BRUTE,NY_READY,233)+233==RABBIT_BASE);
    puts("PASS pose tween, actor and map isolation, auxiliary bank boundaries");
}

#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static Player player;
static SceneCamera view;
static Combat gun;
static ActorDef actor;
static ScenePlane ground={.normal={0,16384,0},.distance=-180,.front=-1,.back=-1,.csg=1};
static MapFile map={.actors=&actor,.actor_count=1,.unit_scale_q16=65536,
    .scene={.root_outside=1,.planes=&ground,.plane_count=1}};

static void start(unsigned skill,int distance){
    if(c.map)campaign_release(&c);
    actor=(ActorDef){.type=ACTOR_TENTACLE,.flags=2,.radius=28,.height=36,.data={50,0,0,1000}};
    player=(Player){.position={0,0,-distance*65536},.scale=65536,.health=200};
    view=(SceneCamera){0};gun=(Combat){0};
    assert(campaign_init(&c,&map,0));
    c.skill=skill;
}
static void step(unsigned n){while(n--)campaign_tick(&c,&player,&gun,&view);}
static unsigned sounds(unsigned sample){
    unsigned count=0;
    for(unsigned j=0;j<c.cue_count;j++)
        count+=c.cues[j].kind==CUE_NY && c.cues[j].sample==sample;
    return count;
}
static void playback(void){
    static uint8_t frames[TENT_FRAMES][TENT_STRIDE][3];
    FILE *f=fopen("prebuilt/tentacle136.bin","rb");
    assert(f && fread(frames,1,sizeof(frames),f)==sizeof(frames) && fgetc(f)==EOF);
    fclose(f);
    const int phases[]={NY_UNCURL,NY_CURL,NY_ATTACK,NY_MELEE,NY_DEAD,NY_DROP};
    const unsigned starts[]={123,0,78,93,18,43};
    for(unsigned n=0;n<6;n++){
        AttackClip clip=ny_attack(ACTOR_TENTACLE,phases[n]);
        unsigned end=attack_end(clip),changes=0;
        int16_t prev[TENT_STRIDE][3]={0},out[TENT_STRIDE][3];
        for(unsigned t=0;t<=end;t++){
            TentPose p=tent_pose(phases[n],t,t);
            assert(p.first>=starts[n] && p.next<=starts[n]+clip.frames-1 && p.next>=p.first);
            tent_unpack(out,frames,p);
            if(t && memcmp(prev,out,sizeof(out)))changes++;
            memcpy(prev,out,sizeof(out));
        }
        assert(tent_pose(phases[n],end,end).first==starts[n]+clip.frames-1);
        printf("Tentacle sequence %u changes on %u of %u tick transitions\n",starts[n],changes,end);
        if(n<4)assert(changes>end/2);
    }
    assert(tent_pose(NY_MELEE,36,36).first==tent_pose(NY_RECOVER,36,36).first);
    assert(tent_pose(NY_SWIM,19,19).next==68 && tent_pose(NY_READY,0,59).next==141);
}
int main(void){
    playback();
    start(2,100);
    step(12);
    assert(c.states->phase==NY_UNCURL && sounds(4)==1 && sounds(TN_CURL)==1);
    step(113);assert(!c.projectiles[6].life);
    assert(save_game(0,1,&c,&player,&gun,&view));
    Snapshot *snap=save_read(0);
    step(1);
    CampaignProjectile *spike=c.projectiles+6;
    assert(spike->life==419 && spike->damage==12 && spike->charged==NY_STING);
    assert(spike->position[1]<-30*65536 && sounds(7)==1 && !sounds(TN_WHIP));
    int vx=spike->velocity[0];
    assert(snap && save_restore(snap,&c,&player,&gun,&view));free(snap);
    step(1);assert(spike->velocity[0]==vx && sounds(7)==1 && !sounds(TN_CURL));
    step(12);assert(player.health==188 && !sounds(17));
    step(43);assert(c.states->timer==126 && !spike->life);
    step(10);assert(sounds(7)==2 && !c.states->position[2]);
    puts("PASS Uncurl, saved aim, immediate launch, direct damage and refire");
    player.position[2]=-1400*65536;
    step(60);assert(c.states->phase==NY_WATCH);
    c.memory[0].expires=c.ticks;
    step(3);assert(c.states->phase==NY_CURL && sounds(TN_CURL)==1);
    step(114);assert(c.states->phase==NY_IDLE);
    puts("PASS loss of sight, stakeout and return to hiding");

    for(int evade=0;evade<2;evade++){
        start(2,100);c.water_zones=1;
        c.states->phase=NY_MOVE;c.states->last_sound=-2;
        step(3);assert(sounds(TN_WHIP)==1 && !sounds(7));
        step(35);assert(player.health==200);
        player.position[2]=-(evade?180:130)*65536;
        step(1);assert(c.states->phase==NY_RECOVER && sounds(TN_HIT)==(unsigned)!evade);
        assert(player.health==(evade?200:170) && (player.velocity[2]<0)==!evade);
        step(21);assert(sounds(TN_HIT)==(unsigned)!evade);
    }
    start(2,300);c.water_zones=1;c.states->phase=NY_MOVE;c.states->last_sound=-2;
    step(90);assert(c.states->phase==NY_SWIM && c.states->position[2]<-70);
    puts("PASS swim pursuit, extended melee contact, knockback and evasion");

    start(2,200);
    c.states->phase=NY_MOVE;c.states->last_sound=-2;
    gun=(Combat){.weapon=1,.owned=2,.origin={0,0,-200},.end={0,0,120}};
    campaign_shot(&c,&gun,10);
    assert(c.states->phase==NY_TENT_HIT && sounds(5)+sounds(TN_PAIN)==1);
    step(11);assert(!spike->life);
    gun.end[2]=120; /* The first trace shortened the previous shot. */
    campaign_shot(&c,&gun,60);
    assert(c.states->phase==NY_DEAD && sounds(6)==1);
    puts("PASS interrupted attack, pain variation and death cue");
    step(138);assert(!c.states->position[1]);
    step(12);assert(c.states->position[1]==-19);
    step(32);assert(c.states->phase==NY_DROP && abs(c.states->position[1]+176)<=1);
    int floor=c.states->position[1];
    step(60);assert(c.states->position[1]==floor);
    assert(tent_pose(NY_DROP,0,0).first==43);
    assert(tent_pose(NY_IDLE,0,0).first==57);
    puts("PASS Dead1 drop notify, accelerating fall, floor contact and landing pose");
    start(2,300);
    c.states->enabled=0;
    *spike=(CampaignProjectile){.life=100,.damage=12,.charged=NY_STING,
        .position={0,-175*65536,0},.velocity={0,-12*65536,0}};
    step(1);assert(!spike->life && sounds(17)==1 && player.health==200);
    int sparks=0;
    for(int i=0;i<32;i++)sparks+=c.effects[i].kind==FX_STING_SPARK;
    assert(sparks==1);
    puts("PASS world contact sound and single small spark without splash damage");
    campaign_release(&c);
}

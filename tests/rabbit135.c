#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static ActorDef rabbits[3];
static ScenePlane floor_plane={.normal={0,16384,0},.distance=-13,.front=-1,.back=-1,.csg=1};
static MapFile map={.actors=rabbits,.actor_count=3,.unit_scale_q16=65536,
    .scene={.root_outside=1,.plane_count=1,.planes=&floor_plane}};
static void step(unsigned n){while(n--)campaign_tick(&c,&p,&b,&view);}
static ActorState *start(int distance){
    if(c.map)campaign_release(&c);
    for(int i=0;i<3;i++)
        rabbits[i]=(ActorDef){.type=ACTOR_RABBIT,.flags=i?0:2,.radius=18,.height=13,
            .position={i*350,0,0},.data={[8]=350,[9]=400,[11]=8192,[12]=1,[15]=NY_RABBIT}};
    p=(Player){.position={0,0,-distance*65536},.scale=65536,.health=100};
    view=(SceneCamera){0};b=(Combat){0};
    assert(campaign_init(&c,&map,0));
    return c.states;
}
static unsigned cues(unsigned kind,unsigned sample){
    unsigned count=0;
    for(unsigned i=0;i<c.cue_count;i++)
        count+=c.cues[i].kind==kind && c.cues[i].sample==sample;
    return count;
}
static void shoot(int damage){
    b=(Combat){.weapon=1,.origin={0,0,-100},.end={0,0,100}};
    campaign_shot(&c,&b,damage);
}
int main(void){
    ActorState *s=start(1100);
    step(60);assert(s->phase==NY_IDLE && s->yaw==8192);
    p.position[2]=-600*65536;
    step(3);assert(s->phase==NY_MOVE && !s->position[0] && !s->position[2]);
    step(12);assert(s->phase==NY_MOVE && (s->position[0] || s->position[2]));
    s->last_sound=1;
    step(3);assert(s->phase>=RB_EAT && s->phase<=RB_LOOK);
    assert(s->touched>=c.ticks+360 && s->touched<=c.ticks+720);
    unsigned mask=0;
    for(int i=0;i<100;i++){
        s->timer=0;s->last_sound=1;s->touched=c.ticks+700;
        step(3);
        assert(s->phase>=RB_EAT && s->phase<=RB_LOOK);
        mask|=1u<<(s->phase-RB_EAT);
        unsigned frame=rabbit_frame(s,c.ticks);
        assert(frame==(s->phase==RB_EAT?16:s->phase==RB_CALL?0:70));
        assert(rabbit_frame(s,c.ticks+s->last_sound)==(s->phase==RB_EAT?55:s->phase==RB_CALL?15:97));
    }
    assert(mask==7 && cues(CUE_NY,RABBIT_CALL));
    puts("PASS sight initiates walking, timed grazing, all three choices, calls and frame ranges");

    s=start(25);step(3);
    assert(s->phase==NY_FLEE && s->position[1]>0 && s->position[2]>=0);
    step(18);assert(s->position[1]>=65 && rabbit_frame(s,c.ticks)==64);
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);
    step(27);assert(s->phase==RB_LAND && abs(s->position[1])<=1);
    ActorState landed=*s;
    assert(snap && save_restore(snap,&c,&p,&b,&view));free(snap);
    step(27);assert(!memcmp(s,&landed,sizeof(landed)));
    p.position[2]=-2000*65536;
    step(12);assert(s->phase==NY_IDLE);
    puts("PASS physical jump, apex, save restoration, landing and enemy loss");

    s=start(300);s[1].enabled=s[2].enabled=1;
    shoot(4);assert(!s->used && cues(CUE_NY,RABBIT_CALL)==1 && !c.spawned_gibs);
    shoot(5);
    assert(s->used && s[1].phase==NY_FLEE && s[2].phase==NY_IDLE);
    assert(cues(CUE_ACTOR,93)==1 && c.spawned_gibs==1);
    assert(c.debris[0].kind==3 && c.debris[0].size==166);
    s=start(0);p.position[1]=39*65536;p.landing_speed=290;
    step(1);assert(s->used && c.spawned_gibs==1);
    puts("PASS harmless hit, fatal threshold, one chunk, local alarm and player landing");

    campaign_release(&c);
    MapFile ny={0};assert(map_file_load(&ny,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&ny);assert(campaign_init(&c,&ny,0));
    unsigned count=0;
    for(unsigned i=0;i<ny.actor_count;i++){
        const ActorDef *a=ny.actors+i;
        if(a->type!=ACTOR_RABBIT)continue;
        count++;
        assert(a->data[8]==(i==865?300:439) && a->data[12]);
        assert(c.states[i].yaw==(i==779?15096:i==865?32312:8192));
        for(int contact=0;contact<=1;contact++){
            campaign_release(&c);assert(campaign_init(&c,&ny,0));
            for(unsigned j=0;j<ny.actor_count;j++)c.states[j].enabled=(j==i);
            s=c.states+i;
            p=(Player){.scale=ny.unit_scale_q16,.health=100};
            for(int k=0;k<3;k++)p.position[k]=a->position[k]*65536;
            p.position[1]+=22*65536;
            p.position[2]-=(contact?8:80)*65536;
            view=(SceneCamera){0};b=(Combat){0};
            int rise=0,landed=0,moved=0;
            for(int j=0;j<60;j++){
                step(1);
                if(j==3 && !contact)p.position[2]-=250*65536;
                int y=s->position[1]-a->position[1];
                if(y>rise)rise=y;
                if(s->phase==RB_LAND)landed=1;
                if(s->position[0]!=a->position[0] || s->position[2]!=a->position[2])moved=1;
            }
            assert(moved && !s->used);
            if(contact)assert(landed && rise>=55 && s->position[2]>a->position[2]);
            else assert(!landed && rise<10 && s->phase==NY_MOVE);
            printf("Rabbit %u contact=%d phase=%d offset=(%d,%d,%d) moved=%d rise=%d landed=%d\n",
                i,contact,s->phase,s->position[0]-a->position[0],s->position[1]-a->position[1],
                s->position[2]-a->position[2],moved,rise,landed);
        }
    }
    assert(count==5);
    campaign_release(&c);map_file_unload(&ny);
    puts("PASS all NyLeve radii, headings, grounded movement, takeoffs and landings");
}

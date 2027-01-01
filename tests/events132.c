#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static MapFile m;

static void start(ActorDef *actors,unsigned count){
    m=(MapFile){.actors=actors,.actor_count=count,.unit_scale_q16=65536,
        .strings="",.string_bytes=1,.scene={.root_outside=1}};
    assert(campaign_init(&c,&m,0));
    p=(Player){.scale=65536,.health=200};
    b=(Combat){0};view=(SceneCamera){0};
}
static void step(unsigned n){while(n--)campaign_tick(&c,&p,&b,&view);}

static void dispatch_test(void){
    ActorDef a[]={
        {.type=ACTOR_DISPATCHER,.flags=2,.tag=10,.data={11,0,10,12,[8]=3,99,2,1}},
        {.type=ACTOR_TRIGGER_LIGHT,.tag=11,.data={0,0,1}},
        {.type=ACTOR_TRIGGER_LIGHT,.tag=12,.data={0,0,1}}
    };
    start(a,3);
    campaign_event(&c,10,0);campaign_event(&c,10,0);step(1);
    assert(c.pending_count==1 && c.pending[0].due==4 && c.states[0].phase==1);
    step(3);
    assert(c.states[1].enabled && c.pending_count==1 && c.pending[0].due==6);
    assert(save_game(0,0,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);
    step(3);
    assert(c.states[2].enabled && !c.pending_count && !c.states[0].phase);
    assert(snap && save_restore(snap,&c,&p,&b,&view));free(snap);
    assert(c.ticks==4 && c.states[0].phase==3 && !c.states[2].enabled);
    step(2);
    assert(c.pending_count==1 && c.pending[0].event==12 && c.pending[0].due==7);
    step(1);
    assert(c.states[2].enabled && !c.pending_count && !c.states[0].phase);
    campaign_event(&c,10,0);step(1);
    assert(c.pending_count==1 && !c.unhandled_events);
    campaign_release(&c);
    puts("PASS dispatcher relative delays, sparse slots, reentry suppression and saved continuation");
}

static void trigger_test(void){
    ActorDef a[]={
        {.type=ACTOR_TRIGGER,.tag=10,.event=11,.radius=40,.height=40,.data={0,3,2,1}},
        {.type=ACTOR_TRIGGER,.flags=2,.event=12,.radius=40,.height=40,.data={4}}
    };
    start(a,2);
    step(1);assert(!c.pending_count);
    campaign_event(&c,10,0);step(1);
    assert(c.pending_count==1 && c.pending[0].event==11 && !c.pending[0].untrigger);
    step(2);assert(!c.pending_count);
    step(1);assert(c.pending_count==1 && c.pending[0].event==11);
    campaign_event(&c,10,0);step(1);
    assert(c.pending_count==1 && c.pending[0].untrigger && !c.states[0].enabled);
    step(1);
    campaign_event(&c,10,0);step(1);assert(c.pending_count==1);
    p.position[0]=200*65536;step(1);
    assert(c.pending_count==1 && c.pending[0].untrigger);
    campaign_release(&c);
    a[0]=(ActorDef){.type=ACTOR_TRIGGER,.flags=2,.event=13,.radius=40,.height=40,.data={1}};
    a[1]=(ActorDef){.type=ACTOR_TENTACLE,.flags=2,.radius=10,.height=10,.data={50}};
    start(a,2);
    step(1);
    assert(c.pending_count==2 && c.pending[0].other==-1 && c.pending[1].other==1);
    c.states[1].enabled=0;step(1);
    assert(c.pending_count==1 && c.pending[0].other==1 && c.pending[0].untrigger);
    p.position[0]=200*65536;step(1);
    assert(c.pending_count==1 && c.pending[0].other==-1 && c.pending[0].untrigger);
    campaign_release(&c);
    puts("PASS active overlap checks, repeat, disable, shoot exclusion and separate pawn releases");
}

static void factory_test(void){
    ActorDef a[]={
        {.type=ACTOR_FACTORY,.flags=2,.tag=20,.event=21,.data={1,1,1,3}},
        {.type=ACTOR_SPAWNPOINT,.tag=20,.event=22,.position={300,0,0}},
        {.type=ACTOR_TRIGGER_LIGHT,.tag=21,.data={0,0,1}},
        {.type=ACTOR_TRIGGER_LIGHT,.tag=22,.data={0,0,1}}
    };
    start(a,4);
    campaign_event(&c,20,0);step(2);
    assert(c.states[2].enabled && !c.states[3].enabled && c.states[0].health==1);
    c.states[1].enabled=1;step(3);
    assert(c.states[3].enabled && c.spawned_gibs==1 && !c.states[0].health);
    c.debris[0].life=0;campaign_event(&c,20,0);step(5);
    assert(c.spawned_gibs==1 && c.states[0].phase==2);
    campaign_release(&c);
    a[0]=(ActorDef){.type=ACTOR_MANTA,.flags=2,.radius=20,.height=12,
        .data={78,40,40,1000,[11]=1,[14]=21,[15]=NY_FACTORY}};
    a[1].flags=2;
    start(a,4);
    c.states[1].position[0]=5;step(1);
    assert(c.states[2].enabled && c.states[0].phase==NY_SPAWNING && !c.states[3].enabled);
    c.states[1].position[0]=300;step(59);
    assert(c.states[0].used && !c.states[3].enabled);
    step(1);
    assert(!c.states[0].used && c.states[3].enabled && c.states[0].position[0]==300);
    campaign_release(&c);
    puts("PASS capacity, player touch, unavailable and blocked points, delayed retry and spawn events");
}

static void mover_test(void){
    MoverTriangle triangle={.points={-100,-100,0,100,-100,0,100,100,0}};
    MoverDef d={.count=1,.key_count=3,.mode=MOVER_CONTROL,.move_ticks=10,.flags=6};
    d.keys[1].position[1]=100;d.keys[2].position[1]=200;
    ActorDef a[]={
        {.type=ACTOR_MOVER,.flags=2,.data={[12]=30}},
        {.type=ACTOR_TRIGGER_LIGHT,.tag=30,.data={0,0,1}}
    };
    m=(MapFile){.actors=a,.actor_count=2,.unit_scale_q16=65536,.scene={.root_outside=1},
        .movers=&d,.mover_triangles=&triangle,.mover_count=1,.mover_triangle_count=1};
    assert(campaign_init(&c,&m,0));
    p=(Player){.position={500*65536,0,0},.health=200,.scale=65536};
    Movers *mv=&c.movers;
    MoverState *s=mv->states;
    int32_t at[3]={0,0,0},extent[3]={17,39,17};
    assert(!movers_clear(mv,at,extent) && !s->bumped);
    step(1);assert(!c.states[1].enabled);
    assert(!movers_open(mv,at,extent) && s->bumped);
    step(1);assert(c.states[1].enabled);
    movers_trigger(mv,0,1);assert(!s->active);
    movers_trigger(mv,0,0);step(13);
    assert(s->key==1 && s->target==2 && s->elapsed==3);
    movers_trigger(mv,0,0);movers_trigger(mv,0,1);
    assert(s->contacts==1 && s->elapsed==3);
    movers_trigger(mv,0,1);step(1);
    assert(s->target==1 && abs(s->position[1]-120)<=1);
    movers_trigger(mv,0,0);step(8);
    assert(s->key==2 && !s->active);
    movers_trigger(mv,0,1);step(20);
    assert(!s->key && !s->active);
    campaign_release(&c);
    puts("PASS bump forwarding, silent probes, balanced contacts and multi-key reversal");
}
static void map_test(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    unsigned lifts=0,factories=0;
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=m.actors+i;
        if(a->type==ACTOR_MOVER && (a->export_index==4097 || a->export_index==4524)){
            assert(a->tag && a->data[12]==a->tag);
            lifts++;
        }
        if((a->type==ACTOR_MANTA || a->type==ACTOR_BRUTE) && a->data[15]==NY_FACTORY){
            assert(a->data[1]>0 && a->data[2]>0 && a->data[11]>0);
            for(unsigned k=11;k<=13 && a->data[k];k++)
                assert((unsigned)a->data[k]<m.actor_count && m.actors[a->data[k]].type==ACTOR_SPAWNPOINT);
            factories++;
        }
    }
    assert(lifts==2 && factories==3);
    map_file_unload(&m);
    puts("PASS NyLeve CaveLift, WaLift, factory contact volumes and spawn point bindings");
}
int main(void){
    dispatch_test();trigger_test();factory_test();mover_test();map_test();
    return 0;
}

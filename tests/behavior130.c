#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static ActorDef a[4];
static MapFile m;

static ActorState *start(void){
    m=(MapFile){.actors=a,.actor_count=4,.unit_scale_q16=65536,.scene={.root_outside=1}};
    p=(Player){.position={0,0,-800*65536},.scale=65536,.health=2000};
    b=(Combat){0};view=(SceneCamera){0};
    assert(campaign_init(&c,&m,0));
    return c.states;
}
static void advance(int ticks){
    while(ticks--)campaign_tick(&c,&p,&b,&view);
}
static void alarm(void){
    a[0]=(ActorDef){.type=ACTOR_BRUTE,.flags=2,.radius=36,.height=36,
        .data={[0]=180,[3]=1000,[8]=42,[9]=1,[15]=NY_ORDER}};
    a[1]=(ActorDef){.data={[7]=2,[8]=60,[9]=3,[10]=1,[11]=1,[15]=NY_NODE}};
    a[2]=(ActorDef){.data={[8]=60,[10]=1,[11]=1,[15]=NY_NODE}};
    a[3]=(ActorDef){.position={800,0,0}};
    ActorState *s=start();
    int32_t source[3]={0,0,-100};
    campaign_noise(&c,source,1000);
    assert(c.pending_count==1);
    c.pending_count=0;s->last_sound=-1;s->phase=NY_IDLE;
    campaign_noise(&c,source,1000);
    assert(!c.pending_count);
    s->phase=NY_ALARM;s->last_sound=1;s->timer=240;
    advance(9);
    assert(s->phase==NY_ALARM_WAIT && !c.projectiles[6].life);
    advance(3);
    assert(c.projectiles[6].life && c.projectiles[6].velocity[0]>0);
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);
    advance(24);
    assert(snap && save_restore(snap,&c,&p,&b,&view));
    free(snap);
    advance(21);
    assert(c.projectiles[7].life && c.projectiles[7].velocity[0]>0 && !c.projectiles[8].life);
    advance(42);
    assert(c.states->phase==NY_ALARM_WAIT && c.states->last_sound==2);
    assert(c.projectiles[8].life && c.projectiles[8].velocity[2]<0);
    campaign_release(&c);
}
static void nali(void){
    memset(a,0,sizeof(a));
    a[0]=(ActorDef){.type=ACTOR_NALI,.flags=2,.data={[0]=40,[3]=1200}};
    a[1]=(ActorDef){.type=ACTOR_TENTACLE,.flags=2,.data={50},.position={400,0,0}};
    a[2]=a[1];a[2].position[0]=120;
    ActorState *s=start();
    advance(15);
    assert(s->phase==NY_CRINGE && s->last_sound==2);
    s[2].used=1;advance(3);
    assert(s->phase==NY_CRINGE && s->last_sound==1);
    s[1].enabled=0;advance(3);
    assert(s->phase==NY_IDLE && s->last_sound==-1);
    campaign_release(&c);
}
static void wildlife(void){
    memset(a,0,sizeof(a));
    a[0]=(ActorDef){.type=ACTOR_RABBIT,.flags=2,.radius=16,.height=11,
        .data={[8]=300,[9]=343,[12]=1,[15]=NY_RABBIT}};
    a[1]=(ActorDef){.type=ACTOR_NALI,.flags=2,.radius=21,.height=32,.data={40},.position={20,0,0}};
    ActorState *s=start();
    ScenePlane floor={.normal={0,16384,0},.distance=-11,.front=-1,.back=-1,.csg=1};
    m.scene.plane_count=1;m.scene.planes=&floor;
    advance(6);
    assert(s->phase==NY_FLEE && s->touched==3 && s->position[0]<0 && s->position[1]>0);
    s[1].used=1;
    p.position[2]=-1200*65536;
    advance(60);
    assert(s->phase==NY_IDLE);
    /* Returning to Grazing establishes a fresh centre. Start a new sight
     * acquisition beyond that radius, then finish the Jump tween. */
    s->position[0]=400;s->position[2]=0;s->health=0;s->yaw=8192;
    p.position[2]=-500*65536;
    advance(18);
    assert(s->position[0]<400);
    campaign_release(&c);
    memset(a,0,sizeof(a));
    a[0]=(ActorDef){.type=ACTOR_BIRD,.flags=2,.data={[0]=17,[8]=106,[9]=257,[15]=NY_BIRD}};
    s=start();
    int far=0;
    for(int k=0;k<100;k++){
        advance(6);
        int d=0;
        for(int j=0;j<3;j++)d+=s->position[j]*s->position[j];
        assert(d<=107*107);
        if(d>far)far=d;
    }
    assert(far>60*60);
    campaign_release(&c);
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    assert(m.actors[778].data[9]==426 && m.actors[426].data[7]==323);
    assert(m.actors[426].data[9]==709 && !m.actors[323].data[9]);
    for(int slot=426;slot>=323;slot-=103){
        const ActorDef *node=m.actors+slot;
        assert(node->data[8]==60 && node->data[10] && node->data[11]);
    }
    map_file_unload(&m);
    alarm();nali();wildlife();
    puts("R130 alarm, save continuity, Nali threats and wildlife passed");
}

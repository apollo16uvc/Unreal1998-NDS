#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Campaign c;
static MapFile m;
static Player p;
static Combat b;
static SceneCamera cam;
static void reset(unsigned d,int ny){
    if(c.map)campaign_release(&c);
    assert(campaign_init(&c,&m,1));
    campaign_start_skill(&c,d,5);
    p=(Player){.scale=m.unit_scale_q16,.health=2000};
    b=(Combat){0};cam=(SceneCamera){0};
    if(ny)for(int k=0;k<3;k++){
        cam.position[k]=m.actors[618].position[k];
        p.position[k]=cam.position[k]*65536;
    }
}
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&cam);}
static int count(int type){
    int n=0;
    for(unsigned i=0;i<m.actor_count;i++)
        if(m.actors[i].type==type && m.actors[i].data[15]!=NY_FACTORY && c.states[i].enabled)n++;
    return n;
}
static void roundtrip(unsigned d,int ny){
    unsigned char enabled[946];
    for(unsigned i=0;i<m.actor_count;i++)enabled[i]=c.states[i].enabled;
    assert(save_game(0,ny,&c,&p,&b,&cam));
    Snapshot *s=save_read(0);
    assert(s && save_map(s)==(unsigned)ny);
    reset(3-d,ny);
    assert(save_restore(s,&c,&p,&b,&cam) && c.skill==d);
    free(s);
    for(unsigned i=0;i<m.actor_count;i++)assert(enabled[i]==c.states[i].enabled);
}
static void nyleve(unsigned d){
    const int brutes[]={3,5,7,9},tentacles[]={5,10,14,19},guns[]={4,3,2,2};
    reset(d,1);
    roundtrip(d,1);
    nyleve_skill(&c);
    assert(count(ACTOR_BRUTE)==brutes[d] && count(ACTOR_TENTACLE)==tentacles[d]);
    assert(count(ACTOR_MANTA)==2*(d>=2) && count(ACTOR_NALI)==(d<2));
    assert(count(ACTOR_CLIP)==16-2*(int)d && count(ACTOR_AUTOMAG)==guns[d]);
    int hits[946]={0};
    for(unsigned seed=0;seed<1024;seed++){
        campaign_start_skill(&c,d,seed);
        for(unsigned i=0;i<m.actor_count;i++)hits[i]+=c.states[i].enabled;
    }
    const int optional[]={8,13,15,21};
    int checked=0;
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=m.actors+i;
        int target=i==719?60:i==791?80:i==625 || i==644 || i==846?50:
            a->type==ACTOR_TENTACLE?80:100;
        if(!hits[i] || target==100)continue;
        if(a->type==ACTOR_TENTACLE && hits[i]==1024)continue;
        int pct=(hits[i]*100+512)/1024;
        assert(abs(pct-target)<6);
        checked++;
    }
    assert(checked==optional[d]);
    reset(d,1);
    step(70);
    assert(c.states[709].position[2]>m.actors[709].position[2]);
    assert(c.states[778].last_sound==426 && c.states[657].used);
    step(292);
    assert(!c.states[657].used && c.states[657].health==180);
    reset(d,1);
    if(c.states[699].enabled)campaign_event(&c,m.actors[699].event,0);
    campaign_event(&c,m.actors[785].event,0);
    step(150);
    assert(!!c.states[658].used==(d>=2));
    assert(!!c.states[660].used==(d==0));
    if(d)assert(c.states[660].health==(d<2?46:78));
    reset(d,1);
    campaign_event(&c,m.actors[746].tag,0);
    step(1);
    int queued=0;
    for(unsigned i=0;i<c.pending_count;i++)
        queued|=c.pending[i].event==(unsigned)m.actors[746].data[1];
    assert(queued==(d>0));
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/vortex.uds"));
    for(unsigned d=0;d<4;d++){
        reset(d,0);
        assert(count(ACTOR_HEALTH)==(d<2?7:5) && count(ACTOR_SKAARJ)==2);
        roundtrip(d,0);
        printf("PASS Vortex difficulty %u population and restore\n",d);
    }
    campaign_release(&c);map_file_unload(&m);
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    for(unsigned d=0;d<4;d++){
        nyleve(d);
        printf("PASS NyLeve difficulty %u population, restore, dispatcher and factories\n",d);
    }
    campaign_release(&c);map_file_unload(&m);
}

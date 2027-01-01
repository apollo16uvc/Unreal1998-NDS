#include "save_game.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MapFile m;
static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static void reload(unsigned i){
    ActorState old=c.states[i];
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);
    memset(&c.states[i],0,sizeof(old));
    assert(snap && save_restore(snap,&c,&p,&b,&view));
    assert(!memcmp(&old,&c.states[i],sizeof(old)));
    free(snap);
}
static void shoot(unsigned i,int damage){
    for(int k=0;k<3;k++)b.origin[k]=b.end[k]=m.actors[i].position[k];
    b.end[2]+=60;
    campaign_shot(&c,&b,damage);
}
int main(void){
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&m);
    int broken=0,drops=0,ammo=0;
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=m.actors+i;
        if(a->type!=ACTOR_BREAKABLE && a->type!=ACTOR_LOOT_BODY && a->type!=ACTOR_RESERVE_AMMO)continue;
        assert(campaign_init(&c,&m,1));
        for(unsigned j=0;j<m.actor_count;j++)c.states[j].enabled=j==i;
        p=(Player){.scale=56129,.health=50};
        b=(Combat){.weapon=1};
        ActorState *s=c.states+i;
        int kind=a->data[13];
        fprintf(stderr,"testing %u\n",i);
        if(a->type!=ACTOR_RESERVE_AMMO){
            if(a->data[12])shoot(i,a->data[12]);
            assert(s->phase!=LOOT_RELEASED && !s->used);
            reload(i);
            shoot(i,1);
            if(a->type==ACTOR_BREAKABLE){
                int threshold=a->data[12],pieces=0;
                unsigned base=threshold==5?154:threshold==15?256:448;
                for(int j=0;j<32;j++){
                    const CampaignDebris *d=c.debris+j;
                    if(!d->life || d->kind!=CONTAINER_FRAGMENT)continue;
                    assert(d->owner==i && d->mesh>=1);
                    if(threshold){
                        assert(d->mesh<=WOOD_VARIANTS);
                        assert(d->size>=base/2 && d->size<=base*6/5);
                    }else assert(d->mesh<=11 && d->size>=179/2 && d->size<=179*6/5);
                    pieces++;
                }
                assert(pieces==(threshold==5?6:threshold==15?8:threshold?12:7));
            }
            broken++;
            if(!kind){assert(s->used);campaign_release(&c);continue;}
            assert(s->phase==LOOT_RELEASED && !s->used);
            drops++;
            shoot(i,100);
            assert(!s->used);
        }else ammo++;
        reload(i);
        for(int k=0;k<3;k++)p.position[k]=s->position[k]*65536;
        if(kind==LOOT_HEALTH || kind==LOOT_BANDAGES || kind==LOOT_CLIP || kind==LOOT_SHELLBOX){
            p.health=100;b.ammo[1]=200;
            campaign_tick(&c,&p,&b,&view);
            assert(!s->used);
            p.health=50;b.ammo[1]=kind==LOOT_SHELLBOX?20:0;
        }
        campaign_tick(&c,&p,&b,&view);
        assert(s->used);
        reload(i);
        campaign_tick(&c,&p,&b,&view);
        if(kind==LOOT_HEALTH)assert(p.health==70);
        if(kind==LOOT_BANDAGES)assert(p.health==55);
        if(kind==LOOT_CLIP)assert(b.ammo[1]==20);
        if(kind==LOOT_FLARE)assert(c.items.amount[ITEM_FLARE]==1);
        if(kind==LOOT_FLASHLIGHT)assert(c.items.amount[ITEM_FLASHLIGHT]==800);
        if(kind==LOOT_STINGERAMMO)assert(b.stinger_ammo==40);
        if(kind==LOOT_SHELLBOX)assert(b.ammo[1]==70);
        campaign_release(&c);
    }
    assert(broken==35 && drops==25 && ammo==2);
    map_file_unload(&m);
    puts("PASS 34 containers, one body, 25 drops, two ammo pickups, save and reload");
}

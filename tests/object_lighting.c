/* Vortex mover keys and debris regression. Include the two implementations
 * to drive the real private movement, damage and bounce routines. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int sinLerp(int angle){return lround(sin(angle*(6.28318530718/32768))*4096);}
#include "object_lighting.h"
#include "movers.c"
#include "campaign.c"

static MapFile map;
static WorldLighting light;
static FlashLighting flashes;
static Campaign game;
static GibProbe pool[32];
static void blast(const int32_t *p) {
    game.effects[0]=(CampaignEffect){.kind=ACTOR_EXPLOSION,.life=37,.size=256};
    memcpy(game.effects[0].position,p,12);
    flash_tick(&flashes,&game,UINT64_C(1)<<campaign_zone(&map.scene,p),NULL,NULL);
    assert(flashes.count);
}

static void movers(void){
    const Scene *s=&map.scene;
    unsigned keys=0,lit=0,direct=0,recovered=0,models=0;
    for(unsigned i=0;i<map.mover_count;i++){
        MoverState *state=&game.movers.states[i];
        const MoverDef *d=map.movers+i;
        unsigned opaque=0;
        for(unsigned j=0;j<d->count;j++){
            const MoverTriangle *t=map.mover_triangles+d->first+j;
            opaque+=mover_lit_face(t);
            if(t->material==98 || (t->flags&8))assert(!mover_lit_face(t));
        }
        keys+=d->key_count;
        if(!opaque)continue;
        models++;
        MoverProbe cache={0};
        for(unsigned key=0;key<d->key_count;key++){
            lit++;
            state->key=key;
            for(int j=0;j<3;j++){
                state->position[j]=d->keys[key].position[j];
                state->rotation[j]=d->keys[key].rotation[j];
            }
            transform(&game.movers,i);
            int32_t p[3];
            for(int j=0;j<3;j++)p[j]=(state->bounds.low[j]+state->bounds.high[j])/2;
            ModelProbe old={0};
            int hit=probe_gather(&old,s,&light,p);
            unsigned tick=16*key;
            flashes.count=0;
            mover_light(&cache,s,&light,&flashes,state,p,tick);
            unsigned tint=mover_light(&cache,s,&light,&flashes,state,p,tick+8);
            assert(cache.key==key && cache.valid && !probe_stale(&cache.probe,p));
            if(hit){
                assert(model_light(&old,s,&light,p,tick+8,6)==tint);
                direct++;
            }else{
                int32_t at[3];
                for(int j=0;j<3;j++)at[j]=cache.sample[j];
                assert(campaign_zone(s,at) && scene_open(s,at,1));
                assert(model_light(&old,s,&light,at,tick+8,6)==tint);
                blast(at);
                assert(mover_light(&cache,s,&light,&flashes,state,p,tick+9)!=tint);
                flashes.count=0;
                printf("mover index %u key %u at %d %d %d zone %u RGB555 %u %u %u\n",
                       i,key,at[0],at[1],at[2],campaign_zone(s,at),tint&31,tint>>5&31,tint>>10);
                recovered++;
                MoverProbe buried=cache;
                MoverState away={0};
                int32_t nowhere[]={22000,22000,22000};
                for(int j=0;j<3;j++)away.bounds.low[j]=away.bounds.high[j]=nowhere[j];
                assert(mover_light(&buried,s,&light,&flashes,&away,nowhere,tick+10)==tint);
            }
        }
    }
    printf("PASS %u keys total, %u lit movers, %u opaque keys (%u direct, %u fallback)\n",
           keys,models,lit,direct,recovered);
    assert(keys==73 && models==21 && direct==40 && recovered==5 && lit==45);
}
static void debris(void){
    const Scene *s=&map.scene;
    int32_t a[]={1436,-3990,6840},b[]={2064,-3899,9688};
    CampaignDebris d={.life=720,.kind=3};
    unsigned tint=debris_light(pool,31,&d,s,&light,&flashes,a,100);
    assert(tint!=32767 && tint==pool[31].probe.last);
    blast(a);
    unsigned warm=debris_light(pool,31,&d,s,&light,&flashes,a,100);
    assert(warm>tint && pool[31].probe.last==tint);
    flashes.lights[0].zone=1;
    assert(debris_light(pool,31,&d,s,&light,&flashes,a,100)==tint);
    flashes.count=0;
    d.life-=2;
    unsigned blend=debris_light(pool,31,&d,s,&light,&flashes,b,102);
    d.life-=8;
    unsigned green=debris_light(pool,31,&d,s,&light,&flashes,b,110);
    assert(green!=tint && blend!=green && (green>>5&31)>(green&31));
    d.life=1200;d.kind=1;
    assert(debris_light(pool,31,&d,s,&light,&flashes,a,900)==tint);
    for(d.kind=2;d.kind<=6;d.kind++)if(d.kind!=3)
        assert(debris_light(pool,d.kind==6?32:1,&d,s,&light,&flashes,a,900)==32767);
    d.kind=3;
    assert(debris_light(pool,0,&d,s,&(WorldLighting){0},&flashes,a,900)==32767);
    printf("PASS gib RGB555 %u %u %u, blast %u %u %u, green room %u %u %u, reuse, exclusions, blend and zones\n",
           tint&31,tint>>5&31,tint>>10,warm&31,warm>>5&31,warm>>10,green&31,green>>5&31,green>>10);
}
static void trajectory(const char *file){
    FILE *f=fopen(file,"wb");assert(f);
    Player player={0};
    damage_actor(&game,526,500,game.states[526].position);
    assert(game.debris[1].mesh==15 && game.debris[4].mesh==12);
    for(int tick=0;tick<=120;tick++){
        assert(fwrite(game.debris,sizeof(game.debris),1,f)==1);
        for(int i=1;i<=4;i++){
            const CampaignDebris *d=game.debris+i;
            int32_t p[3];
            for(int j=0;j<3;j++)p[j]=d->position[j]/65536;
            unsigned tint=debris_light(pool,i,d,&map.scene,&light,&flashes,p,tick);
            assert(tint!=32767 && pool[i].expiry==720);
        }
        debris_tick(&game,&player);
    }
    fclose(f);
    puts("PASS 121 physics samples for each of four MaleBodyTwo10 fragments");
}
int main(int argc,char **argv){
    assert(map_file_load_resident(&map,"build/nitrofs/maps/vortex.uds"));
    assert(light_load(&light,&map,"build/nitrofs/maps/vortex.lit"));
    assert(campaign_init(&game,&map,0));
    light_tick(&light,&game);
    flash_reset(&flashes,&map);
    debris();
    if(argc==2)trajectory(argv[1]);
    movers();
    flash_reset(&flashes,NULL);
    campaign_release(&game);
    light_close(&light);map_file_unload(&map);
    return 0;
}

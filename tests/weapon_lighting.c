/* Generate matching, deterministic weapon and effect states for the two
 * emulator ROMs using the actual campaign simulation on the host. */
#include "flash_lighting.h"
#include <assert.h>
#include <stdio.h>
static MapFile m;
static Campaign c;
static Combat b;
static SceneCamera view;
static Player p;
static FlashLighting l;
static FILE *stream;
static void capture(void){
    if(!stream)return;
    _Static_assert(sizeof(Combat)==176 && sizeof(CampaignEffect)==24 &&
                   sizeof(CampaignProjectile)==36 && sizeof(CampaignDebris)==60 &&
                   sizeof(ImpactLight)==24,"Unexpected state layout");
    fwrite(&c.ticks,4,1,stream);
    fwrite(&view.position,4,3,stream);
    fwrite(&view.yaw,4,1,stream);
    fwrite(&view.pitch,4,1,stream);
    fwrite(&b,sizeof b,1,stream);
    fwrite(c.effects,sizeof c.effects,1,stream);
    fwrite(c.projectiles,sizeof c.projectiles,1,stream);
    fwrite(c.debris,sizeof c.debris,1,stream);
    fwrite(c.impacts,sizeof c.impacts,1,stream);
    fwrite(&c.impact_cursor,4,1,stream);
}
static void setup(int x,int y,int z,int yaw,int pitch){
    assert(campaign_init(&c,&m,1));
    assert(player_reset(&p,&m.scene,m.unit_scale_q16));
    p.health=10000;
    view=(SceneCamera){.position={x,y,z},.yaw=yaw,.pitch=pitch};
    for(int j=0;j<3;j++)p.position[j]=view.position[j]*65536-(j==1?p.eye:0);
    combat_campaign_reset(&b);
    b.weapon=0;b.owned=1;b.ammo[0]=50;
    dispersion_select(&b);
    for(int i=0;i<80;i++)dispersion_tick(&b,0,0,0);
    assert(b.disp_state==DISP_IDLE);
    c.ticks=1200;
    c.items.amount[ITEM_FLARE]=1;
}
static void simulate(int mode,int frames){
    int last=-1,lit=0,flight=0,hit=0;
    uint64_t visible=UINT64_C(1)<<campaign_zone(&m.scene,view.position);
    for(int i=0;i<frames;i++){
        c.sound_count=c.cue_count=0;
        campaign_tick(&c,&p,&b,&view);
        if(mode==2 && i==12)campaign_throw_flare(&c,&p,&view);
        int event=campaign_weapon_tick(&c,&b,&m.scene,&view,mode==0 && i==12,
                                       mode==1 && i>=12 && i<120,0);
        if(event==1)campaign_shot(&c,&b,15);
        flash_tick(&l,&c,visible,&b,&view);
        assert(flash_model(&l,&m.scene,view.position,0)<=32767);
        if(mode==1 && i>=13 && i<120)
            assert(b.charge_ticks && l.count && l.lights[0].radius==MUZZLE_RADIUS);
        if(mode!=2 && view.position[0]!=-2860 && c.impact_cursor){
            unsigned age=c.ticks-c.impacts[0].born;
            if(age<42)assert(l.count==1 && l.lights[0].radius==HIT_RADIUS);
            else assert(!l.count);
        }
        capture();
        if((int)l.count!=last){
            printf(" %d:%u",i,l.count);last=l.count;
        }
        flight+=!!c.projectiles[0].life;
        if(c.impact_cursor && !hit){
            hit=i;const int32_t *h=c.impacts[0].position;
            printf(" hit@%d(%d,%d,%d)",i,h[0],h[1],h[2]);
        }
        if(mode==2 && c.debris[0].kind==5 && c.debris[0].life){
            if(i<27)assert(!l.count);
            else if(l.count)lit++;
        }
    }
    printf(" travel %d lit %d\n",flight,lit);
    if(mode==2)assert(lit==585 && !l.count && !c.debris[0].life);
    else {
        assert(c.impact_cursor==1 && flight>0 && hit>12);
        if(view.position[0]!=-2860)assert(!l.count);
    }
    campaign_release(&c);
}
/* Test higher tiers without placing upgrades in Vortex. */
static void check_stages(void){
    setup(5440,-2686,965,8347,-740);
    uint64_t visible=UINT64_C(1)<<campaign_zone(&m.scene,view.position);
    CampaignProjectile *bolt=c.projectiles;
    ImpactLight *hit=c.impacts;
    for(int k=0;k<3;k++){
        bolt->position[k]=view.position[k]*65536;
        hit->position[k]=view.position[k];
    }
    for(unsigned tier=0;tier<5;tier++){
        bolt->life=1;bolt->charged=tier<<1;hit->active=0;
        flash_tick(&l,&c,visible,&b,&view);
        assert(l.count==1 && l.lights[0].radius==BOLT_RADIUS);
        assert(!memcmp(l.lights[0].rgb,bolt_rgb[tier],3));
        bolt->life=0;hit->active=1;hit->stage=tier;hit->born=c.ticks;c.impact_cursor=1;
        for(int age=0;age<42;age++,c.ticks++){
            flash_tick(&l,&c,visible,&b,&view);
            assert(l.count==1 && l.lights[0].radius==HIT_RADIUS);
            assert(!memcmp(l.lights[0].rgb,impact_rgb[tier<3?tier:3][age],3));
        }
        flash_tick(&l,&c,visible,&b,&view);
        assert(!l.count);
    }
    for(unsigned j=0;j<7;j++){
        c.effects[j].kind=ACTOR_EXPLOSION;c.effects[j].life=35;
        memcpy(c.effects[j].position,view.position,sizeof(view.position));
    }
    bolt->life=1;c.debris[0].kind=5;c.debris[0].life=260;
    memcpy(c.debris[0].position,bolt->position,sizeof(bolt->position));
    flash_tick(&l,&c,visible,&b,&view);
    assert(l.count==8 && l.lights[7].radius==FLARE_RADIUS);
    for(unsigned j=0;j<7;j++)assert(l.lights[j].radius==FLASH_RADIUS);
    c.debris[0].life=0;
    flash_tick(&l,&c,visible,&b,&view);
    assert(l.count==8 && l.lights[7].radius==BOLT_RADIUS);
    campaign_release(&c);
}
int main(int argc,char **argv){
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    flash_reset(&l,&m);
    assert(l.mask);
    if(argc>1){stream=fopen(argv[1],"wb");assert(stream);}
    setup(5440,-2686,965,8347,-740);simulate(0,100);
    setup(4370,-3863,3340,16384,-660);simulate(1,210);
    setup(5440,-2686,965,8347,-640);simulate(2,670);
    setup(-2860,-3626,735,16384,-940);simulate(0,100);
    setup(4370,-3863,3340,16384,-660);simulate(2,670);
    setup(-3316,-5550,2790,16384,-260);simulate(2,670);
    if(stream)fclose(stream);
    check_stages();
    flash_reset(&l,NULL);map_file_unload(&m);
}

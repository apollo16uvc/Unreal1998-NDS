#include <assert.h>
#include <math.h>
static int sinLerp(int angle) {
    return (int)lround(sin(angle*(6.28318530718/32768))*4096);
}
#include "vortex_lighting.h"

int main(void) {
    MapFile m={0};
    WorldLighting l={0};
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    assert(!light_load(&l,&m,"build/nitrofs/maps/vortex.pvs"));
    assert(light_load(&l,&m,"build/nitrofs/maps/vortex.lit"));
    assert(l.count==52);
    unsigned used[LIGHT_LEVELS]={0},faces=0,gradients=0;
    for(unsigned i=0;i<m.scene.triangle_count;i++){
        unsigned tag=m.scene.colors[i];
        if(!(tag&32768))continue;
        faces++;
        const uint16_t *group=l.corners+(tag&32767);
        unsigned animated=0;
        for(unsigned v=0;v<((m.scene.flags[i]&16)?4u:3u);v++){
            unsigned entry=group[v];
            const unsigned base=light_color(&l,entry);
            if(!(entry&32768)){
                assert(entry==base);
                continue;
            }
            animated++;
            unsigned off=(entry&32767)+1,slot;
            do{
                slot=l.records[off];
                unsigned id=slot&32767;
                l.level[id]=64;
                unsigned color=light_color(&l,entry);
                assert(color<32768 && color>base);
                used[id]++;
                l.level[id]=0;
                off+=2;
            }while(!(slot&32768));
        }
        if(!animated){
            unsigned different=0;
            for(unsigned v=1;v<((m.scene.flags[i]&16)?4u:3u);v++)
                different|=group[v]!=group[0];
            assert(different);
            gradients++;
        }
    }
    const uint16_t *panel=l.corners+(m.scene.colors[l.panel]&32767);
    assert(l.records[-9]==panel[3] && l.records[-1]==panel[2]);
    unsigned rotor=0;
    for(unsigned j=ROTOR_FIRST;j<WAVE_FIRST;j++)rotor+=!!used[j];
    printf("Rotors cover %u bins\n",rotor);
    assert(rotor>24);
    for(unsigned tick=0;tick<800;tick++){
        uint8_t levels[64];
        rotor_levels(levels,tick);
        double tau=6.283185307179586;
        for(unsigned j=0;j<64;j++)
            assert(fabs(levels[j]-32*(1+cos(tau*j/64+tick*3.5/60)))<.52);
        unsigned level=tick%65;
        wave_levels(levels,tick,level);
        for(unsigned j=0;j<32;j++){
            double expected=level*(.7+.3*sin(tau*(j-tick*35./60)/32));
            assert(fabs(levels[j]-expected)<.52 && levels[j]<=level);
        }
    }
    Campaign c;
    assert(campaign_init(&c,&m,0));
    unsigned seed=c.random;
    unsigned low[64],high[64]={0};
    for(unsigned j=0;j<l.count;j++)low[j]=64;
    for(c.ticks=0;c.ticks<600;c.ticks++){
        light_tick(&l,&c);
        for(unsigned j=0;j<l.count;j++){
            unsigned a=l.level[j];
            if(a>high[j])high[j]=a;
            if(a<low[j])low[j]=a;
        }
    }
    assert(seed==c.random);
    campaign_release(&c);

    unsigned tests[5]={0};
    for(unsigned j=0;j<l.count;j++){
        const BakedLight *b=l.lights+j;
        if(b->kind==3 && b->phase){
            unsigned bins=0;
            for(unsigned k=0;k<32;k++)bins+=!!used[b->phase+k];
            printf("Wave export %u covers %u bins\n",b->export_id,bins);
            assert(bins>8 && !used[j]);
        }else assert(used[j]);
        tests[b->kind]++;
        if(b->kind!=3){
            assert(high[j]>=60 && low[j]<=15);
            continue;
        }
        assert(campaign_init(&c,&m,0));
        Player player;
        assert(player_reset(&player,&m.scene,m.unit_scale_q16));
        SceneCamera camera;
        scene_reset(&m.scene,&camera);
        Combat combat;
        combat_campaign_reset(&combat);
        const ActorDef *a=m.actors+b->actor;
        light_tick(&l,&c);
        unsigned initial=l.level[j];
        assert(initial==(a->data[0]?64:0));
        campaign_event(&c,a->tag,0);
        for(int tick=0;tick<=a->data[1];tick++){
            campaign_tick(&c,&player,&combat,&camera);
            light_tick(&l,&c);
            if(a->data[1] && tick==a->data[1]/2)
                assert(l.level[j]>=29 && l.level[j]<=35);
        }
        assert(l.level[j]==64-initial);
        if(b->phase){
            for(unsigned k=0;k<32;k++)
                assert((l.level[b->phase+k]>0)==(initial==0));
        }
        if(!a->data[2]){
            campaign_event(&c,a->tag,0);
            for(int k=0;k<=a->data[1];k++){
                campaign_tick(&c,&player,&combat,&camera);
                light_tick(&l,&c);
            }
            assert(l.level[j]==initial);
        }
        campaign_release(&c);
    }
    /* The walkthrough skips four optional medical panel break events.
     * Exercise their upstream glass and mover tags as well as direct events. */
    unsigned panels=0;
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=m.actors+i;
        if(!((a->export_index>=4068 && a->export_index<=4070) || a->export_index==4609))continue;
        assert(campaign_init(&c,&m,0));
        Player player;
        assert(player_reset(&player,&m.scene,m.unit_scale_q16));
        SceneCamera camera;
        scene_reset(&m.scene,&camera);
        Combat combat;
        combat_campaign_reset(&combat);
        campaign_event(&c,a->tag,0);
        for(unsigned tick=0;tick<90;tick++)campaign_tick(&c,&player,&combat,&camera);
        l.last_tick=UINT32_MAX;
        light_tick(&l,&c);
        for(unsigned j=0;j<l.count;j++){
            const BakedLight *b=l.lights+j;
            if(b->kind!=3 || m.actors[b->actor].tag!=a->event)continue;
            assert(!l.level[j]);
            panels++;
        }
        campaign_release(&c);
    }
    assert(panels==4);
    assert(tests[2]==31 && tests[3]==7 && tests[4]==14);
    assert(gradients>0);
    printf("%u static gradients, %u animated faces, %u pulsing, %u triggered, %u flickering lights passed\n",
           gradients,faces-gradients,tests[2],tests[3],tests[4]);
    light_close(&l);
    assert(map_file_reload_resident(&m,"build/nitrofs/maps/nyleve.uds"));
    for(unsigned i=0;i<m.scene.triangle_count;i++)assert(!(m.scene.colors[i]&32768));
    map_file_unload(&m);
    return 0;
}

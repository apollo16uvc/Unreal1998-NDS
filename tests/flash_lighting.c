#include "flash_lighting.h"
#include <assert.h>
#include <stdio.h>
#define Z(n) (UINT64_C(1)<<(n))

static unsigned illuminated(const FlashLighting *l,const Scene *s,unsigned zone){
    unsigned lit=0;
    for(unsigned i=0;i<s->triangle_count;i++){
        unsigned mask=l->mask[i];
        if(!mask)continue;
        assert(s->triangle_zones[i][0]==zone || s->triangle_zones[i][1]==zone);
        assert(!(s->flags[i]&(2|8)));
        for(int j=0;j<3;j++){
            const int16_t *p=s->triangles[i]+3*j;
            if(flash_color(l,mask,p[0],p[1],p[2],0))lit++;
        }
    }
    return lit;
}
int main(int argc,char **argv){
    FILE *sequence=argc>1?fopen(argv[1],"w"):NULL;
    assert(argc==1 || sequence);
    MapFile m={0};Campaign c;FlashLighting l={0};
    assert(map_file_load_resident(&m,"build/nitrofs/maps/vortex.uds"));
    assert(campaign_init(&c,&m,0));
    flash_reset(&l,&m);
    assert(l.mask && l.arcs==2 && !l.count);
    assert(arc_power(4)==14 && arc_power(5)==16 && arc_power(40)==14);
    flash_tick(&l,&c,Z(9),NULL,NULL);
    assert(l.count==1 && illuminated(&l,&m.scene,9)>0);
    flash_tick(&l,&c,Z(7),NULL,NULL);assert(!l.count);
    Player p={.health=10000,.scale=m.unit_scale_q16};
    for(unsigned i=0;i<l.arcs;i++)
        movers_trigger(&c.movers,m.movers[l.arc[i]].actor,0);
    unsigned live=0;
    for(unsigned i=1;i<=600;i++){
        c.ticks=i;
        movers_tick(&c.movers,&p);
        flash_tick(&l,&c,Z(7),NULL,NULL);
        if(l.count==2){
            if(!live)assert(illuminated(&l,&m.scene,7)>0);
            live++;
        }
    }
    assert(live && !l.count);
    CampaignEffect *e=c.effects;
    *e=(CampaignEffect){.position={-2887,-3715,1721},.life=37,.kind=ACTOR_EXPLOSION};
    flash_tick(&l,&c,Z(7),NULL,NULL);assert(!l.count);
    flash_tick(&l,&c,Z(13),NULL,NULL);
    assert(l.count==1 && illuminated(&l,&m.scene,13)>0);
    assert(flash_model(&l,&m.scene,e->position,0)==(22|(22<<5)|(21<<10)));
    assert(flash_color(&l,1,-2887,-3715,1721+920,10)==10);
    assert(flash_color(&l,1,-2887,-3715,1721,32767)==32767);
    assert(flash_color(&l,1,-2887,-3715,1721,0)>flash_color(&l,1,-2887,-3715,1921,0));
    for(unsigned age=0;age<42;age++){
        e->life=42-age;e->kind=FX_BLAST_ALT;
        flash_tick(&l,&c,Z(13),NULL,NULL);
        assert(l.count==1 && !memcmp(l.lights[0].rgb,flash_palette[age],3));
    }
    e->life=0;flash_tick(&l,&c,Z(13),NULL,NULL);assert(!l.count);
    e->life=20;
    unsigned dark[]={FX_BLAST_CHILD,ACTOR_SMOKE,FX_BLACK_SMOKE,FX_SMOKE_ALT,FX_RING,0x10000};
    for(unsigned i=0;i<sizeof(dark)/sizeof(*dark);i++){
        e->kind=dark[i];flash_tick(&l,&c,Z(13),NULL,NULL);assert(!l.count);
    }
    e->kind=ACTOR_EXPLOSION;e->life=37;
    for(unsigned i=1;i<32;i++)e[i]=*e;
    flash_tick(&l,&c,Z(13),NULL,NULL);assert(l.count==FLASH_LIMIT);
    assert(flash_model(&l,&m.scene,e->position,0)==32767);
    campaign_release(&c);

    /* Run the real seven-charge shaft event and check early/late frames. */
    assert(campaign_init(&c,&m,1));
    Combat combat;combat_campaign_reset(&combat);
    SceneCamera view={0};c.random=0;
    for(unsigned i=0;i<m.actor_count;i++)if(m.actors[i].export_index==2594)
        for(int k=0;k<3;k++)p.position[k]=m.actors[i].position[k]*65536;
    p.position[2]=-2200*65536;
    unsigned peak=0,blasts=0;
    for(unsigned i=0;i<300;i++){
        if(i==90)p.position[2]=-1130*65536;
        player_camera(&p,&view);c.sound_count=c.cue_count=0;
        campaign_tick(&c,&p,&combat,&view);
        flash_tick(&l,&c,Z(13),NULL,NULL);
        if(sequence && i>=72 && i<216 && !(i%4)){
            fprintf(sequence,"[%u,[",c.ticks);
            unsigned n=0;
            for(unsigned k=0;k<32;k++){
                const CampaignEffect *fx=c.effects+k;
                if(!fx->life)continue;
                fprintf(sequence,"%s[%d,%d,%d,%u,%u,%u]",n++?",":"",
                        fx->position[0],fx->position[1],fx->position[2],fx->life,fx->size,fx->kind);
            }
            fprintf(sequence,"]]\n");
        }
        unsigned parents=0;
        for(unsigned j=0;j<32;j++){
            CampaignEffect *fx=&c.effects[j];
            if(fx->life && (fx->kind==ACTOR_EXPLOSION || fx->kind==FX_BLAST_ALT)){
                parents++;blasts+=fx->life==42;
            }
        }
        assert(l.count==parents);
        if(peak<l.count)peak=l.count;
    }
    if(sequence)fclose(sequence);
    assert(blasts==7 && peak>1 && !l.count);
    printf("PASS %u ticks of paired arc light, %u shaft blasts, peak %u concurrent lights\n",live,blasts,peak);
    flash_reset(&l,NULL);assert(!l.mask && !l.count);
    campaign_release(&c);map_file_unload(&m);
}

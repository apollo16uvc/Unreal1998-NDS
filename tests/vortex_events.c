/* Host tests on the shipped NitroFS actor stream. Each trial starts with
 * fresh actor states, so optional triggers cannot mask each other. */
#include "campaign.h"
#include "vortex_fog.h"
#include "visibility_grid.h"
#include <assert.h>
#include <string.h>
static MapFile m;
static Campaign c;
static unsigned difficulty;
static Combat combat;
static SceneCamera view;
static Player player;
static unsigned find(unsigned id){
    for(unsigned i=0;i<m.actor_count;i++)if(m.actors[i].export_index==id)return i;
    abort();
}
static void start(unsigned i,int translator){
    assert(campaign_init(&c,&m,translator));
    campaign_start_skill(&c,difficulty,0);
    combat_campaign_reset(&combat);
    player=(Player){.scale=m.unit_scale_q16,.health=10000};
    for(int k=0;k<3;k++)player.position[k]=m.actors[i].position[k]*65536;
    player_camera(&player,&view);
    c.sound_count=0;
}
static void step(void){
    campaign_tick(&c,&player,&combat,&view);
    assert(!c.unhandled_events && !c.dropped_sounds);
}
static void fog_test(const Scene *s){
    VortexFog fog=vortex_fog_index(s);
    assert(fog.fans.present && fog.deck.present);
    assert(fog.fans.bounds.low[2]==-942 && fog.fans.bounds.high[2]==-942);
    assert(fog.deck.bounds.low[2]==5517 && fog.deck.bounds.high[2]==5517);
    unsigned shaft_count=0;
    for(unsigned i=0;i<s->triangle_count;i++){
        if(s->flags[i]&2)continue;
        int shaft=shaft_face(s->triangle_zones[i]);
        assert(shaft==(s->triangle_zones[i][1]==VORTEX_SHAFT));
        shaft_count+=shaft;
    }
    assert(shaft_count && shaft_count<s->triangle_count);
    assert(shaft_in_view(&fog,13,0));
    assert(shaft_in_view(&fog,15,1u<<13));
    assert(!shaft_in_view(&fog,15,1u<<15));
    assert(!shaft_in_view(&fog,3,UINT64_MAX));
    assert(!shaft_face((const uint8_t[]){13,15}));
    for(int door=0;door<2;door++){
        const FogOpening *o=door?&fog.deck:&fog.fans;
        unsigned outside=door?VORTEX_DECK:VORTEX_FANS;
        int32_t p[3];
        for(int k=0;k<3;k++)p[k]=(o->bounds.low[k]+o->bounds.high[k])/2;
        unsigned previous=0;
        for(int i=-FADE_RADIUS;i<=FADE_RADIUS;i++){
            p[2]=o->bounds.low[2]+(door?i:-i);
            unsigned value=corridor_density(&fog,i<0?outside:VORTEX_CORRIDOR,p);
            assert(value>=previous && value<=previous+1);
            if(i==-FADE_RADIUS)assert(!value);
            if(!i)assert(value==CORRIDOR_DENSITY/2 && value==corridor_density(&fog,outside,p));
            previous=value;
        }
        assert(previous==CORRIDOR_DENSITY);
        assert(!corridor_density(&fog,VORTEX_SHAFT,p));
    }
    printf("PASS Vortex shaft isolation (%u faces), corridor and fan doorway fades\n",shaft_count);
}
static void run(void){
    assert(map_file_load(&m,"build/nitrofs/maps/vortex.uds"));
    fog_test(&m.scene);
    unsigned messages=0,triggers=0,music=0,dispatchers=0;
    unsigned seen[2048]={0};
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=&m.actors[i];
        if(a->type==ACTOR_TRANSLATOR_EVENT){
            start(i,0);step();assert(!c.show_message);campaign_release(&c);
            start(i,1);step();
            assert(!c.show_message && c.message==a->data[0] && c.hint==a->data[1]);
            assert(*campaign_string(&c,c.message) && strlen(campaign_string(&c,c.message))<=320);
            assert(strlen(campaign_string(&c,c.hint))<=224);
            printf("Translator %u  %.34s\n",a->export_index,campaign_string(&c,c.message));
            campaign_release(&c);messages++;
        }
        if(a->type==ACTOR_MUSIC){
            start(i,1);campaign_event(&c,a->tag,0);step();
            assert(c.music_request && c.music_section==(a->data[2]?255:a->data[0]));
            assert(c.music_transition==a->data[1]);music++;campaign_release(&c);
        }
        if(a->type==ACTOR_DISPATCHER){
            start(i,1);campaign_event(&c,a->tag,0);step();
            assert(c.event_count+c.pending_count>1);
            campaign_release(&c);dispatchers++;
        }
        if(a->type!=ACTOR_TRIGGER)continue;
        start(i,1);step();
        int queued=0;
        for(unsigned j=0;j<c.pending_count;j++)queued|=c.pending[j].event==a->event;
        assert(queued && c.states[i].touched);
        unsigned pieces=0;memset(seen,0,sizeof(seen));
        for(unsigned k=0;k<c.sound_count;k++)seen[c.sounds[k].actor]=1;
        for(unsigned tick=0;tick<1800;tick++){
            c.sound_count=c.cue_count=0;step();
            for(unsigned k=0;k<c.sound_count;k++)seen[c.sounds[k].actor]=1;
            if(a->export_index==2746){
                unsigned n=0;
                for(int j=0;j<32;j++)n+=c.debris[j].life && c.debris[j].kind==3 && c.debris[j].owner==find(6326);
                if(n>pieces)pieces=n;
            }
        }
        assert(c.event_count);
        if(a->export_index==2746)assert(pieces==4 && c.states[find(6326)].used && !c.states[find(5295)].used);
        if(a->export_index==1379)assert(player.health<10000);
        if(a->export_index==2125)assert(c.states[find(7418)].phase && seen[find(7418)]);
        printf("Trigger %u  %u dispatches\n",a->export_index,c.event_count);
        campaign_release(&c);triggers++;
    }
    assert(messages==12 && triggers==33 && dispatchers==8 && music==6);
    unsigned duct=find(7407),runner=find(7548),pistol=find(1165);
    /* The actor is already at the far end on the approach. Vary the
     * ExplosionChain fuse, pause during cover, and retreat on odd runs. */
    start(find(2594),1);
    const int32_t duct_path[][3]={
        {-3828,-3626,-1320},{-2860,-3626,-2200},{-2860,-3626,1232},
        {-3652,-3095,4312},{-4708,-2734,4312},{-5676,-2293,2904}};
    for(unsigned j=0;j<sizeof(duct_path)/sizeof(*duct_path);j++)
        assert(campaign_zone(&m.scene,duct_path[j])==VORTEX_SHAFT);
    /* Phase and frequency from the retail volume lights, independent
     * of the randomly delayed blast. Seven cycles take 12*period ticks. */
    for(unsigned i=0;i<sizeof(duct_lights)/sizeof(*duct_lights);i++){
        const DuctLight *l=duct_lights+i;
        unsigned rises=0;
        for(unsigned t=0;t<12u*l->period;t++)
            rises+=duct_pulse(t,l)<154 && duct_pulse(t+1,l)>=154;
        assert(rises==7 && duct_pulse(0,l)==duct_pulse(12*l->period,l));
    }
    const int32_t along[]={0,0,4096},across[]={4096,0,0};
    DuctColor peak=duct_volume(1920,duct_path[1],along);
    DuctColor low=duct_volume(1948,duct_path[1],along);
    DuctColor mouth=duct_volume(1920,(int32_t[]){-7461,-3686,-464},across);
    assert(peak.g>low.g && peak.g>mouth.g && peak.g>peak.r);
    assert(duct_volume(1920,duct_path[1],(int32_t[]){0,0,-4096}).g==0);
    const int32_t end_eye[]={-5757,-2046,2182},end_dir[]={127,1460,-3824};
    assert(campaign_zone(&m.scene,end_eye)==VORTEX_SHAFT);
    unsigned green_min=31,green_max=0;
    for(unsigned t=0;t<384;t++){
        DuctColor raw=duct_volume(t,end_eye,end_dir);
        DuctColor near=duct_near(raw,t,end_eye,16);
        DuctColor outside=duct_near(raw,t,end_eye,0);
        assert(outside.g==raw.g && outside.r==raw.r && outside.b==raw.b);
        assert(near.g>=raw.g && near.g>near.r && near.g>near.b);
        if(near.g<green_min)green_min=near.g;
        if(near.g>green_max)green_max=near.g;
    }
    assert(green_min>=5 && green_max>green_min);
    printf("PASS exit light floor and pulse range %u..%u\n",green_min,green_max);
    campaign_release(&c);
    unsigned earliest=1000,latest=0;
    for(unsigned seed=0;seed<16;seed++){
        start(find(2594),1);
        c.random=seed;
        player.position[2]=-2200*65536;
        for(int tick=0;tick<90;tick++)step();
        assert(!c.duct_blast->used && !c.states[duct].used &&
               c.states[duct].phase==SKAARJ_DUCT_WAIT);
        player.position[2]=-1130*65536;
        step();
        assert(c.duct_blast->used && c.duct_blast->timer==c.ticks);
        unsigned alerts=0,large=0;
        if(seed&1)player.position[2]=-2200*65536;
        for(int tick=0;tick<150;tick++){
            c.sound_count=c.cue_count=0;step();
            for(unsigned j=0;j<c.cue_count;j++)alerts+=c.cues[j].kind==CUE_ALERT;
            for(unsigned j=0;j<32;j++){
                CampaignEffect *e=c.effects+j;
                if(e->life==42 && (e->kind==ACTOR_EXPLOSION || e->kind==FX_BLAST_ALT)
                   && e->size>=1074)large++;
            }
            assert(!!large==!!c.duct_flash);
            unsigned light=duct_pulse(c.ticks,duct_lights);
            if(large && c.ticks==c.duct_flash){
                unsigned delay=c.ticks-c.duct_blast->timer;
                if(delay<earliest)earliest=delay;
                if(delay>latest)latest=delay;
                view.paused=1;
                for(int j=0;j<90;j++)step();
                view.paused=0;
                assert(c.ticks==c.duct_flash && light==duct_pulse(c.ticks,duct_lights));
            }
            if(!large || c.ticks-c.duct_flash<6){
                assert(!c.states[duct].used && c.states[duct].phase==SKAARJ_DUCT_GLIMPSE);
            }else assert(c.states[duct].used);
        }
        assert(alerts==1 && large==7 && c.states[duct].used && !c.duct_exit->used);
        player.position[2]=-1130*65536;
        step();
        assert(c.states[duct].used && !c.cue_count);
        for(int j=0;j<3;j++)player.position[j]=c.duct_exit->position[j]*65536;
        step();step();
        assert(c.duct_exit->used && c.states[duct].used);
        campaign_release(&c);
    }
    assert(earliest<latest);
    printf("PASS duct alarm across 16 seeds, first detonation %u to %u ticks after trigger\n",earliest,latest);
    start(find(1978),1);
    /* Let Dispatcher8 raise the door completely. Waiting outside must
     * never spend the encounter, even with clear line of sight. */
    for(int t=0;t<1650;t++){
        c.sound_count=c.cue_count=0;step();
        assert(!c.states[runner].used && !c.states[runner].phase);
    }
    int inside[]={4268,-3947,5314};
    for(int j=0;j<3;j++)player.position[j]=inside[j]*65536;
    c.cue_count=0;step();
    assert(c.states[runner].phase==1 && c.states[runner].position[0]>m.actors[runner].position[0]);
    assert(c.cue_count==1 && c.cues[0].kind==CUE_ALERT);
    int second=0;
    for(int t=0;t<160;t++){
        c.sound_count=c.cue_count=0;step();
        second|=c.states[runner].last_sound==(int)find(342);
        assert(!c.states[pistol].used && !combat.owned && !c.cue_count);
    }
    assert(second && c.states[runner].used);
    campaign_release(&c);
    const int ids[]={117,140,178},zones[]={4,8,13};
    for(int i=0;i<3;i++){
        int32_t p[3];for(int j=0;j<3;j++)p[j]=m.actors[find(ids[i])].position[j];
        assert(campaign_zone(&m.scene,p)==(unsigned)zones[i]);
    }
    VisibilityGrid grid={0};
    assert(!grid_load(&grid,"build/nitrofs/maps/vortex.uds",&m.scene));
    assert(grid_load(&grid,"build/nitrofs/maps/vortex.pvs",&m.scene));
    const int32_t invalid[]={-32000,0,0};
    assert(!grid_mask(&grid,invalid));
    uint16_t order[SCENE_DRAW_LIMIT];
    scene_set_view_height(160);
    for(int y=-3774;y<=-2715;y+=40){
        view=(SceneCamera){.position={1736,y,954},.yaw=8192};
        m.scene.node_mask=grid_mask(&grid,view.position);
        assert(m.scene.node_mask);
        SceneStats s=scene_visible(&m.scene,&view,order);
        assert(s.drawn && !s.omitted);
    }
    grid_close(&grid);map_file_unload(&m);
    puts("PASS retail translator, trigger chains, dispatchers, music events, chair, escape, zones and lift");
}
int main(void){
    for(difficulty=0;difficulty<4;difficulty++)run();
}

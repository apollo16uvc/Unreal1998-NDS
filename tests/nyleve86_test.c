#include "save_game.h"
#include "visibility_grid.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void check_level(void){
    MapFile m={0};
    assert(map_file_load(&m,"build/nitrofs/maps/nyleve.uds"));
    assert(m.actor_count==946 && m.mover_count==23);
    VisibilityGrid grid={0};
    assert(grid_load(&grid,"build/nitrofs/maps/nyleve.pvs",&m.scene));
    assert(grid.shift==11 && grid_mask(&grid,m.scene.spawn));
    grid_close(&grid);
    nyleve_prepare(&m);
    unsigned count[4]={0};
    for(unsigned i=0;i<m.actor_count;i++){
        const ActorDef *a=m.actors+i;
        if(!ny_pawn(a->type))continue;
        count[a->type-ACTOR_BRUTE]++;
        if(a->type==ACTOR_TENTACLE)assert(a->radius==24 && a->height==31 && a->data[0]==50);
        if(a->type==ACTOR_MANTA)assert(a->radius==23 && a->height==10 && a->data[0]==78);
    }
    assert(count[0]==10 && count[1]==19 && count[2]==4 && count[3]==1);
    Campaign c;
    assert(campaign_init(&c,&m,1));
    c.skill=3;
    nyleve_skill(&c);
    assert(c.states[691].enabled && !c.states[699].enabled && !c.states[520].enabled);
    c.skill=0;
    nyleve_skill(&c);
    assert(c.states[520].enabled && c.states[699].enabled && !c.states[691].enabled && !c.states[629].enabled);
    Player p={.health=90,.scale=56129};
    Combat b={0};
    SceneCamera cam={0};
    c.states[520].used=1;
    c.ticks=237;
    assert(save_game(0,1,&c,&p,&b,&cam));
    Snapshot *snap=save_read(0);
    assert(snap && save_map(snap)==1);
    c.states[520].used=0;
    p.health=1;
    c.ticks=0;
    assert(save_restore(snap,&c,&p,&b,&cam));
    assert(c.states[520].used && p.health==90 && c.ticks==237);
    free(snap);
    campaign_release(&c);
    map_file_unload(&m);
    puts("PASS NyLeve grid, pawn sizes, skill masks, 946-actor save/restore");
}

static void check_combat(void){
    ActorDef a={.type=ACTOR_TENTACLE,.flags=2,.radius=24,.height=31,
                .position={300,0,0},.data={50,0,0,2141}};
    MapFile m={.unit_scale_q16=56129,.actor_count=1,.actors=&a,.scene={.root_outside=1}};
    Campaign c;
    assert(campaign_init(&c,&m,0));
    Player p={.scale=56129,.health=100};
    Combat b={.weapon=1,.owned=2,.end={600,0,0}};
    SceneCamera cam={0};
    for(int i=0;i<100;i++)campaign_tick(&c,&p,&b,&cam);
    assert(p.health==93);
    campaign_shot(&c,&b,125);
    assert(c.states[0].phase==NY_DEAD && !c.states[0].health);
    for(int i=0;i<240;i++)campaign_tick(&c,&p,&b,&cam);
    assert(p.health==93);
    campaign_release(&c);
    puts("PASS Tentacle windup, projectile damage and death");
}

int main(void){
    check_level();
    check_combat();
    return 0;
}

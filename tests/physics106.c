#include "menu_state.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static ActorDef a;
static ScenePlane floor_plane={.normal={0,16384,0},.front=-1,.back=-1,.csg=1};
static MapFile m={.unit_scale_q16=65536,.actors=&a,.actor_count=1,
    .scene={.planes=&floor_plane,.plane_count=1,.root_outside=1}};
static Campaign c;
static Player p;
static Combat b;
static SceneCamera view;
static void init(int type,int height,int health){
    campaign_release(&c);
    a=(ActorDef){.type=type,.flags=2,.radius=12,.height=12,.position={0,height,0},.data={health,100}};
    p=(Player){.position={0,40*65536,-200*65536},.scale=65536,.health=50};
    b=(Combat){.weapon=1};
    assert(campaign_init(&c,&m,0));
}
static void step(int n){while(n--)campaign_tick(&c,&p,&b,&view);}
static void hit(int damage){
    for(int j=0;j<3;j++)b.end[j]=b.origin[j]=c.states->position[j];
    b.origin[2]-=70;
    campaign_shot(&c,&b,damage);
}
static unsigned count(unsigned kind){
    unsigned n=0;
    for(int i=0;i<32;i++)n+=c.debris[i].life && c.debris[i].kind==kind;
    return n;
}
int main(void){
    MenuState menu;MenuSettings v=MENU_DEFAULTS;
    menu_open(&menu,1);
    menu_touch(&menu,&v,100,50);
    assert(menu.page==OPTIONS);
    menu_touch(&menu,&v,100,115);
    assert(menu.page==MAP_LIST);
    menu_touch(&menu,&v,100,75);
    assert(menu.page==TEST_CONFIRM && menu.selected[TEST_CONFIRM]==1);
    assert(!menu_act(&menu,&v,0) && menu.page==MAP_LIST);
    menu_act(&menu,&v,0);menu_move(&menu,-1);
    assert(menu_act(&menu,&v,0)==MENU_NYLEVE);
    puts("PASS touch map selection, default cancel and explicit confirmation");
    init(ACTOR_STEEL,12,0);
    p.position[2]=-30*65536;p.velocity[2]=6*65536;
    step(2);assert(c.states->position[2]>0);
    p.velocity[2]=0;hit(500);step(40);
    assert(!c.states->used && c.states->position[2]>4 && c.states->position[1]==12);
    puts("PASS steel push, impact, landing and damage immunity");
    init(ACTOR_BREAKABLE,120,0);a.data[12]=10;
    hit(1);step(36);
    assert(c.states->used && count(7)==12);
    puts("PASS falling barrel shatters on hard landing");
    init(ACTOR_FRUIT,40,29);p.position[2]=0;
    c.ticks=c.states->timer;step(29);assert(!c.states->used);
    step(1);assert(c.states->used && p.health==52);
    puts("PASS unripe and two-point fruit");
    init(ACTOR_BRUTE,50,180);
    hit(181);assert(!c.states->used && c.states->phase==NY_DEAD);
    step(6);
    assert(c.states->position[2]>0 && count(ACTOR_MOTION)==1);
    assert(save_game(0,1,&c,&p,&b,&view));
    Snapshot *snap=save_read(0);assert(snap);
    step(64);ActorState landed=*c.states;
    assert(landed.position[1]>=5 && landed.position[1]<20);
    assert(save_restore(snap,&c,&p,&b,&view));free(snap);
    step(64);assert(!memcmp(&landed,c.states,sizeof(landed)));
    hit(100);assert(c.states->health==-40 && !c.states->used);
    hit(260);assert(c.states->used && count(3)==8);
    puts("PASS death impulse, mid-flight restore, shot reduction and eight chunks");
    init(ACTOR_MANTA,35,78);hit(500);
    assert(c.states->used && count(3)==6);
    hit(500);assert(count(3)==6);
    puts("PASS immediate overkill without duplicate gibs");
    init(ACTOR_BREAKABLE,20,0);a.data[12]=10;
    uint8_t zones[][2]={{0,1}};
    m.scene.plane_zones=zones;c.water_zones=2;
    hit(1);step(24);
    assert(c.states->position[1]>20);
    puts("PASS buoyant wood rises in water");
    campaign_release(&c);
    MapFile falls;
    assert(map_file_load(&falls,"build/nitrofs/maps/nyleve.uds"));
    nyleve_prepare(&falls);
    int steel=0,wood=0,moved=0;
    for(unsigned i=0;i<falls.actor_count;i++){
        const ActorDef *prop=falls.actors+i;
        if(!pushable(prop))continue;
        if(prop->type==ACTOR_STEEL)steel++;else wood++;
        for(int dir=0;dir<4;dir++){
            assert(campaign_init(&c,&falls,0));
            for(unsigned j=0;j<falls.actor_count;j++)c.states[j].enabled=j==i;
            p=(Player){.scale=56129,.health=100};
            b=(Combat){.weapon=1};
            int axis=dir&2;
            for(int j=0;j<3;j++)b.end[j]=b.origin[j]=prop->position[j];
            b.origin[axis]+=(dir&1?1:-1)*(prop->radius+2);
            campaign_shot(&c,&b,5);
            step(20);
            int changed=c.states[i].position[axis]!=prop->position[axis];
            campaign_release(&c);
            if(changed){moved++;break;}
        }
    }
    printf("PASS NyLeve movable props %d wood %d steel %d displaced in isolation\n",wood,steel,moved);
    assert(wood==26 && steel==6 && moved==32);
    map_file_unload(&falls);
}

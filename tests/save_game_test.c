#include "menu_state.h"
#include "sights.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv){
    assert(argc==2);
    int ram=!strcmp(argv[1],"ram"),write=!strcmp(argv[1],"write") || ram;
    int damaged=!strcmp(argv[1],"recover");
    MenuSettings v=MENU_DEFAULTS;
    assert(storage_init(&v)==!ram);
    MoverDef def={.count=1,.key_count=2,.mode=MOVER_TIMED,.move_ticks=10,.flags=6};
    MoverTriangle triangle={.points={0,0,0,100,0,0,0,100,0}};
    MapFile map={.actors=NULL,.actor_count=2,.mover_count=1,.movers=&def,.mover_triangles=&triangle,.mover_triangle_count=1};
    ActorState states[2]={0};
    Campaign c={.map=&map,.states=states};
    assert(movers_init(&c.movers,&map));
    Combat b={0}; SceneCamera cam={0}; Player p={0};
    if(write){
        v=(MenuSettings){3,1,0,1,5,7,3,0,1,0,3,4,0,1};
        assert(settings_write(&v)==!ram);
        v.crosshair=2;
        assert(settings_write(&v)==!ram);
        p.health=38;p.armor=57;p.position[2]=583921;p.hop_axis=3;
        cam.yaw=413;b.weapon=1;b.owned=3;b.ammo[1]=19;
        c.ticks=241;c.pending_count=1;c.pending[0].event=174;c.skill=3;c.has_translator=1;
        c.movers.states[0].position[0]=42;
        states[1].used=1;c.projectiles[1].life=43;c.ambient_override[8]=22;
        for(unsigned slot=0;slot<3;slot++)assert(save_game(slot,slot%2,&c,&p,&b,&cam));
        p.health=85;
        assert(save_game(0,0,&c,&p,&b,&cam));
        c.dead=1;assert(!save_game(0,0,&c,&p,&b,&cam));
        if(!ram){movers_release(&c.movers);puts("Saved both generations");return 0;}
    }
    MenuSettings expected={3,1,0,1,5,7,3,0,1,0,3,damaged?4:2,0,1};
    if(!strcmp(argv[1],"legacy")){
        expected.flyby_stats=0;expected.muted=0;
        assert(!memcmp(&expected,&v,sizeof(v)));
        v.flyby_stats=0;v.muted=1;
        assert(settings_write(&v));
    }else assert(!memcmp(&expected,&v,sizeof(v)));
    for(unsigned slot=0;slot<3;slot++){
        SlotInfo info;assert(save_info(slot,&info));
        assert(info.skill==3 && info.ticks==241 && info.map==slot%2);
        assert(info.health==((slot || damaged)?38:85));
        Snapshot *s=save_read(slot);assert(s && save_map(s)==slot%2);
        p=(Player){.dynamic_context=&c}; b=(Combat){0}; cam=(SceneCamera){0};
        c.movers.states[0].position[0]=0;c.pending_count=0;states[1].used=0;
        map.actor_count=1;assert(!save_restore(s,&c,&p,&b,&cam));
        map.actor_count=2;assert(save_restore(s,&c,&p,&b,&cam));
        assert((unsigned)p.health==info.health && p.armor==57 && p.position[2]==583921 && p.hop_axis==3 && p.dynamic_context==&c);
        assert(cam.yaw==413 && b.weapon==1 && b.ammo[1]==19 && b.owned==3);
        assert(c.ticks==241 && c.pending_count==1 && c.pending[0].event==174 && c.skill==3 && c.has_translator);
        assert(c.movers.states[0].position[0]==42 && c.movers.triangles[0][0]==42);
        assert(states[1].used && c.projectiles[1].life==43 && c.ambient_override[8]==22 && !c.dead);
        free(s);
    }
    movers_release(&c.movers);
    MenuState menu;menu_open(&menu,0);
    assert(menu_count(&menu)==5);
    menu_touch(&menu,&v,100,13);assert(menu.page==SKILL);
    for(int i=0;i<4;i++)assert(menu_touch(&menu,&v,110,38+i*26)==MENU_NEW && v.skill==i);
    for(int i=0;i<5;i++){
        int pixels=0;
        for(int x=-8;x<8;x++)for(int y=-8;y<8;y++)pixels+=sight_pixel(i,x,y);
        assert((i==4)==(pixels==0));
    }
    printf("PASS %s\n",argv[1]);
}

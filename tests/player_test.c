#include "player.h"
#include <assert.h>
#include <stdio.h>
static int low_step(void *context,const int32_t p[3],const int32_t e[3]) {
    (void)context;
    int floor=p[0]+e[0]>50 ? 10 : 0;
    return p[1]-e[1]>=floor && p[1]+e[1]<=95;
}
int main(void) {
    ScenePlane planes[]={
        {.normal={0,16384,0},.distance=0,.back=-1,.front=1,.csg=1},
        {.normal={-16384,0,0},.distance=-100,.back=-1,.front=-1,.csg=1}
    };
    Scene scene={.planes=planes,.plane_count=2,.spawn={0,224,0},.step=3,.radius=12};
    Player p;assert(player_reset(&p,&scene,65536));
    SceneCamera camera={.yaw=8192};
    for (int i=0;i<300;i++) player_tick(&p,&scene,&camera,0,0,0,0,0);
    assert(p.grounded && camera.position[1]>=62 && camera.position[1]<=64);
    int ground=camera.position[1],top=ground;
    player_tick(&p,&scene,&camera,0,0,1,0,0);
    for (int i=0;i<180;i++) { player_tick(&p,&scene,&camera,0,0,0,0,0);if(camera.position[1]>top)top=camera.position[1]; }
    assert(top-ground>40 && p.grounded && p.jumps==1);
    for (int i=0;i<300;i++) player_tick(&p,&scene,&camera,1,0,0,0,0);
    assert(p.jumps==1 && camera.position[0]>=80 && camera.position[0]<84);
    int old=camera.position[0];camera.paused=1;
    player_tick(&p,&scene,&camera,1,0,1,200,200);
    assert(camera.position[0]==old && camera.yaw==8192);
    Scene room={.root_outside=1,.spawn={0,64,0}};
    assert(player_reset(&p,&room,65536));p.dynamic_open=low_step;
    camera=(SceneCamera){.yaw=8192};
    for(int i=0;i<60;i++)player_tick(&p,&room,&camera,1,0,0,0,0);
    assert(!p.jumps && p.steps && camera.position[0]>100 && p.position[1]/65536>=48);
    puts("PASS: gravity, Human collision height/radius, jump/landing, wall stop and pause");
}

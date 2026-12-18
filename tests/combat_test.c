#include "combat.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    const ScenePlane plane={.normal={0,0,16384},.distance=-100,.back=-1,.front=-1,.csg=1};
    Scene scene={.planes=&plane,.plane_count=1,.root_outside=0,.far_clip=1000};
    SceneCamera camera={0};
    Combat combat;
    combat_reset(&combat);
    assert(combat_tick(&combat,&scene,&camera,1,0)==1);
    assert(combat.shots==1 && combat.ammo[0]==998 && combat.impact_life==18);
    assert(combat.impact.position[2]==-100 && combat.animation==1 && combat.flash==3);
    for (int i=0;i<17;i++) assert(!combat_tick(&combat,&scene,&camera,1,0));
    assert(combat_tick(&combat,&scene,&camera,1,0)==1);
    camera.paused=1;
    int cooldown=combat.cooldown;
    assert(!combat_tick(&combat,&scene,&camera,1,1) && combat.cooldown==cooldown && !combat.weapon);
    camera.paused=0;
    assert(combat_tick(&combat,&scene,&camera,0,1)==2 && combat.weapon==1);
    combat.ammo[1]=0;
    assert(!combat_tick(&combat,&scene,&camera,1,0));
    combat.ammo[1]=1;
    assert(combat_tick(&combat,&scene,&camera,1,0)==1 && !combat.ammo[1]);
    assert(combat_tick(&combat,&scene,&camera,0,1)==2 && combat.weapon==0);
    puts("PASS: original-BSP ray hit, weapon cooldown, ammo, animation, switch and pause");
}

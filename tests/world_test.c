#include "world.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    World w;
    world_reset(&w);
    assert(!world_solid((int)w.x,(int)w.z));
    assert(world_solid(-1,2) && world_solid(2,12));
    w.yaw=0;
    for (int i=0;i<1000;i++) world_tick(&w,1,0,0,0);
    assert(w.z >= 1.2f && w.z < 1.3f); /* Wall stops player radius. */
    world_reset(&w);
    world_tick(&w,1,1,0,0);
    assert(fabsf(hypotf(w.x-1.5f,w.z-1.5f)-.045f)<.00001f);
    w.paused=1;
    float oldx=w.x, oldyaw=w.yaw;
    world_tick(&w,0,1,1,1);
    assert(w.x==oldx && w.yaw==oldyaw);
    world_reset(&w);
    for (int i=0;i<3;i++) {
        w.x=beacons[i].x; w.z=beacons[i].z;
        assert(!world_solid((int)w.x,(int)w.z));
        world_tick(&w,0,0,0,0);
    }
    assert(w.collected==7 && !w.won);
    w.x=w.z=1.5f;
    world_tick(&w,0,0,0,0);
    assert(w.won);
    world_reset(&w);
    assert(!w.collected && !w.won && !w.paused);
    /* Long deterministic input sweep exercises boundaries and wall sliding. */
    for (int i=0;i<50000;i++) {
        world_tick(&w,1,(i%3)-1,.017f,.001f);
        assert(!world_solid((int)w.x,(int)w.z));
        assert(isfinite(w.x) && isfinite(w.z));
        assert(fabsf(w.pitch)<=.65f);
    }
    puts("PASS: movement, walls, diagonal speed, pause, pickups, completion, reset, sweep");
}

#include "world.h"
#include <math.h>

/* Original test geometry; no Unreal data or engine code. */
const char level[MAP_SIZE][MAP_SIZE + 1] = {
    "############",
    "#..........#",
    "#..##..##..#",
    "#..#....#..#",
    "#..#....#..#",
    "#..........#",
    "###..##..###",
    "#..........#",
    "#..#....#..#",
    "#..##..##..#",
    "#..........#",
    "############"
};
const Point beacons[BEACONS] = {{9.5f,1.5f},{1.5f,9.5f},{9.5f,9.5f}};

void world_reset(World *w) { *w = (World){.x=1.5f,.z=1.5f,.yaw=1.570796327f}; }
int world_solid(int x, int z) {
    return x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE || level[z][x] == '#';
}
static int blocked(float x, float z) {
    const float r = .20f;
    return world_solid((int)floorf(x-r),(int)floorf(z-r)) ||
           world_solid((int)floorf(x+r),(int)floorf(z-r)) ||
           world_solid((int)floorf(x-r),(int)floorf(z+r)) ||
           world_solid((int)floorf(x+r),(int)floorf(z+r));
}
void world_tick(World *w, float forward, float strafe, float turn, float look) {
    if (w->paused || w->won) return;
    w->yaw = fmodf(w->yaw + turn, 6.283185307f);
    w->pitch += look;
    if (w->pitch > .65f) w->pitch = .65f;
    if (w->pitch < -.65f) w->pitch = -.65f;
    float length = sqrtf(forward*forward + strafe*strafe);
    if (length > 1) { forward /= length; strafe /= length; }
    const float speed = .045f;
    float s = sinf(w->yaw), c = cosf(w->yaw);
    float dx = (s*forward + c*strafe)*speed;
    float dz = (-c*forward + s*strafe)*speed;
    if (!blocked(w->x+dx,w->z)) w->x += dx;
    if (!blocked(w->x,w->z+dz)) w->z += dz;
    for (int i=0;i<BEACONS;i++) {
        float x=w->x-beacons[i].x, z=w->z-beacons[i].z;
        if (x*x+z*z < .25f) w->collected |= 1u<<i;
    }
    if (w->collected == 7 && w->x < 2 && w->z < 2) w->won=1;
}
